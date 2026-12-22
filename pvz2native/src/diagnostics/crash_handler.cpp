// SPDX-License-Identifier: MIT
/* M0.8.45: a "black box" for host crashes.
 *
 * A crash inside dynarmic's generated code leaves Windows unable to walk the
 * stack (WER reports "StackHash_xxxx" in module "unknown") and the session log
 * simply stops. The first such crash (M0845/maxi, entering Ancient Egypt after
 * ~13 min of play) was an EXECUTE access violation at a page-aligned address in
 * no module, and nothing else could be learnt about it.
 *
 * This filter records, before the process dies:
 *   - the exception code, the address, and for an access violation whether it
 *     was a read, a write or an execute, and of what address;
 *   - what Windows says about the memory there: free, reserved-but-not-
 *     committed, or committed (and its protection), plus the size of the whole
 *     reservation it belongs to -- a 128 MiB reservation is a dynarmic code
 *     cache, so "reserved" there means code ran past what the cache committed,
 *     and "free" means a Jit was destroyed while its code was still in use;
 *   - a small minidump (crash_<time>.dmp next to the log) for a debugger.
 * It never changes behaviour: the crash still happens and still reaches WER.
 */

#include <stddef.h>

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>

#include <atomic>
#include <cstdint>
#include <cstring>

#include <pvz2native/diagnostics/crash_handler.h>

namespace {

using MiniDumpWriteDumpFn = BOOL(WINAPI *)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
                                           PMINIDUMP_EXCEPTION_INFORMATION,
                                           PMINIDUMP_USER_STREAM_INFORMATION,
                                           PMINIDUMP_CALLBACK_INFORMATION);

HMODULE g_dbghelp = nullptr;
MiniDumpWriteDumpFn g_write_dump = nullptr;
char g_event_log_path[MAX_PATH]{};
std::uint32_t g_session_id = 0;

void append_char(char *out, std::size_t cap, std::size_t &length, char value) {
    if (length + 1 >= cap) return;
    out[length++] = value;
}

void append_text(char *out, std::size_t cap, std::size_t &length, const char *text) {
    while (*text != '\0') append_char(out, cap, length, *text++);
}

void append_decimal(char *out, std::size_t cap, std::size_t &length, unsigned value,
                    unsigned width) {
    char digits[10];
    for (unsigned i = 0; i < width; ++i) {
        digits[width - i - 1] = static_cast<char>('0' + value % 10);
        value /= 10;
    }
    for (unsigned i = 0; i < width; ++i) append_char(out, cap, length, digits[i]);
}

void append_hex(char *out, std::size_t cap, std::size_t &length, std::uint32_t value) {
    static const char digits[] = "0123456789abcdef";
    for (int shift = 28; shift >= 0; shift -= 4)
        append_char(out, cap, length, digits[(value >> shift) & 0xFu]);
}

bool make_dump_path(char *out, std::size_t cap, unsigned attempt) {
    SYSTEMTIME time{};
    GetLocalTime(&time);
    char name[80]{};
    std::size_t name_length = 0;
    append_text(name, sizeof(name), name_length, "crash_");
    append_hex(name, sizeof(name), name_length, g_session_id);
    append_char(name, sizeof(name), name_length, '_');
    append_decimal(name, sizeof(name), name_length, time.wYear, 4);
    append_decimal(name, sizeof(name), name_length, time.wMonth, 2);
    append_decimal(name, sizeof(name), name_length, time.wDay, 2);
    append_char(name, sizeof(name), name_length, '_');
    append_decimal(name, sizeof(name), name_length, time.wHour, 2);
    append_decimal(name, sizeof(name), name_length, time.wMinute, 2);
    append_decimal(name, sizeof(name), name_length, time.wSecond, 2);
    append_char(name, sizeof(name), name_length, '_');
    append_decimal(name, sizeof(name), name_length, time.wMilliseconds, 3);
    append_char(name, sizeof(name), name_length, '_');
    append_decimal(name, sizeof(name), name_length, GetCurrentProcessId(), 10);
    append_char(name, sizeof(name), name_length, '_');
    append_decimal(name, sizeof(name), name_length, attempt, 2);
    append_text(name, sizeof(name), name_length, ".dmp");
    append_char(name, sizeof(name), name_length, '\0');
    const char *separator = nullptr;
    for (const char *p = g_event_log_path; *p != '\0'; ++p)
        if (*p == '\\' || *p == '/') separator = p;
    const std::size_t directory_length =
        separator != nullptr ? static_cast<std::size_t>(separator - g_event_log_path + 1) : 0;
    if (directory_length + name_length > cap) return false;
    if (directory_length != 0) std::memcpy(out, g_event_log_path, directory_length);
    std::memcpy(out + directory_length, name, name_length);
    return true;
}

void write_minidump(EXCEPTION_POINTERS *ep) {
    if (g_write_dump == nullptr || ep == nullptr || ep->ExceptionRecord == nullptr) return;
    pvz2_crash_dump_metadata metadata{};
    metadata.version = 1;
    metadata.session_id = g_session_id;
    metadata.exception_code = ep->ExceptionRecord->ExceptionCode;
    metadata.thread_id = GetCurrentThreadId();
    metadata.exception_address =
        reinterpret_cast<std::uintptr_t>(ep->ExceptionRecord->ExceptionAddress);
    std::memcpy(metadata.event_log_path, g_event_log_path, sizeof(metadata.event_log_path));
    pvz2_guest_trace_crash_snapshot(&metadata.world_keys);

    MINIDUMP_EXCEPTION_INFORMATION exception_info{};
    exception_info.ThreadId = metadata.thread_id;
    exception_info.ExceptionPointers = ep;
    exception_info.ClientPointers = FALSE;
    MINIDUMP_USER_STREAM user_stream{};
    user_stream.Type = static_cast<MINIDUMP_STREAM_TYPE>(LastReservedStream + 1);
    user_stream.BufferSize = static_cast<ULONG>(sizeof(metadata));
    user_stream.Buffer = &metadata;
    MINIDUMP_USER_STREAM_INFORMATION user_stream_info{};
    user_stream_info.UserStreamCount = 1;
    user_stream_info.UserStreamArray = &user_stream;

    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        char path[MAX_PATH];
        if (!make_dump_path(path, sizeof(path), attempt)) return;
        HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS) continue;
            return;
        }
        g_write_dump(GetCurrentProcess(), GetCurrentProcessId(), file,
                     static_cast<MINIDUMP_TYPE>(MiniDumpNormal | MiniDumpWithThreadInfo |
                                                MiniDumpWithUnloadedModules),
                     &exception_info, &user_stream_info, nullptr);
        CloseHandle(file);
        return;
    }
}

LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep) {
    static volatile LONG entered = 0;
    if (InterlockedExchange(&entered, 1) != 0) return EXCEPTION_CONTINUE_SEARCH;
    write_minidump(ep);
    return EXCEPTION_CONTINUE_SEARCH;
}

/* Vectored handlers run BEFORE the stack-based search. That matters here:
 * when the fault is in generated code Windows cannot unwind it, and the
 * unhandled-exception filter may never be reached. Only exceptions that are
 * always fatal in this port are recorded (no host code relies on catching an
 * access violation: guest memory goes through dynarmic's page table and
 * callbacks, never through faults); the search then continues as normal. */
/* M0.8.46: with dynarmic fastmem on, translated code touching a guest address
 * outside committed guest memory faults ON PURPOSE: dynarmic's own handler
 * (registered for its code cache with RtlAddFunctionTable, so it runs after
 * this one) retranslates the block onto the slow path. Those faults are not
 * crashes and must not be logged, dumped, or burn the one-shot `entered`. */
/* Atomic, and set hi-then-lo / cleared lo-first, so a fault on another thread
 * never sees half a window. Cleared before the window is released
 * (pvz2_elf32_free): a JIT fault on freed memory is a real crash again
 * (M0.8.46 review). */
std::atomic<const char *> g_fastmem_lo{nullptr};
std::atomic<const char *> g_fastmem_hi{nullptr};

bool is_expected_fastmem_fault(const EXCEPTION_RECORD *er) {
    const char *lo = g_fastmem_lo.load(std::memory_order_acquire);
    if (lo == nullptr || er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION ||
        er->NumberParameters < 2 || er->ExceptionInformation[0] == 8 /* execute */) {
        return false;
    }
    const char *hi = g_fastmem_hi.load(std::memory_order_acquire);
    const char *target = reinterpret_cast<const char *>(er->ExceptionInformation[1]);
    if (target < lo || target >= hi) return false;
    /* Only generated code (private memory, not an image) faults by design;
     * host code reading past guest memory is still a real bug. VirtualQuery
     * takes no loader lock, unlike GetModuleHandleEx. */
    MEMORY_BASIC_INFORMATION mbi{};
    return VirtualQuery(er->ExceptionAddress, &mbi, sizeof(mbi)) != 0 && mbi.Type == MEM_PRIVATE;
}

LONG WINAPI crash_vectored(EXCEPTION_POINTERS *ep) {
    if (is_expected_fastmem_fault(ep->ExceptionRecord)) return EXCEPTION_CONTINUE_SEARCH;
    switch (ep->ExceptionRecord->ExceptionCode) {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_STACK_OVERFLOW:
        case EXCEPTION_PRIV_INSTRUCTION:
            crash_filter(ep);
            break;
        default:
            break;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

extern "C" void pvz2_install_crash_handler(void) {
    g_dbghelp = LoadLibraryA("dbghelp.dll");
    if (g_dbghelp != nullptr)
        g_write_dump =
            reinterpret_cast<MiniDumpWriteDumpFn>(GetProcAddress(g_dbghelp, "MiniDumpWriteDump"));
    AddVectoredExceptionHandler(1, crash_vectored);
    SetUnhandledExceptionFilter(crash_filter);
}

extern "C" void pvz2_crash_set_event_log_path(const char *path, std::uint32_t session_id) {
    g_event_log_path[0] = '\0';
    if (path != nullptr) {
        std::size_t length = 0;
        while (length + 1 < sizeof(g_event_log_path) && path[length] != '\0') ++length;
        std::memcpy(g_event_log_path, path, length);
        g_event_log_path[length] = '\0';
    }
    g_session_id = session_id;
}

/* base = nullptr unregisters the window. */
extern "C" void pvz2_crash_set_fastmem_window(const void *base, size_t size) {
    if (base == nullptr) {
        g_fastmem_lo.store(nullptr, std::memory_order_release);
        g_fastmem_hi.store(nullptr, std::memory_order_release);
        return;
    }
    g_fastmem_hi.store(static_cast<const char *>(base) + size, std::memory_order_release);
    g_fastmem_lo.store(static_cast<const char *>(base), std::memory_order_release);
}

extern "C" int pvz2_crash_write_test_dump(const char *path) {
    if (path == nullptr || path[0] == '\0' || g_write_dump == nullptr) return 0;
    HANDLE f = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    const BOOL ok = g_write_dump(GetCurrentProcess(), GetCurrentProcessId(), f,
                                 (MINIDUMP_TYPE)(MiniDumpNormal | MiniDumpWithThreadInfo |
                                                 MiniDumpWithUnloadedModules),
                                 nullptr, nullptr, nullptr);
    CloseHandle(f);
    return ok ? 1 : 0;
}

#else

extern "C" void pvz2_install_crash_handler(void) {}
extern "C" void pvz2_crash_set_fastmem_window(const void *, size_t) {}

#endif
