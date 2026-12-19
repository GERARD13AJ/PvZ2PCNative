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

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>

#include <atomic>
#include <cstdio>

#include <pvz2native/diagnostics/event_log.h>

namespace {

const char *state_name(DWORD s) {
    switch (s) {
        case MEM_COMMIT: return "committed";
        case MEM_RESERVE: return "reserved, NOT committed";
        case MEM_FREE: return "free (never allocated or already released)";
        default: return "?";
    }
}

void describe_memory(const char *what, const void *addr) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) {
        std::printf("pvz2: [CRASH]   %s %p: VirtualQuery failed\n", what, addr);
        return;
    }
    /* Size of the whole reservation this address belongs to. */
    SIZE_T reservation = 0;
    if (mbi.State != MEM_FREE && mbi.AllocationBase != nullptr) {
        const char *p = static_cast<const char *>(mbi.AllocationBase);
        MEMORY_BASIC_INFORMATION r{};
        while (VirtualQuery(p, &r, sizeof(r)) != 0 && r.AllocationBase == mbi.AllocationBase) {
            reservation += r.RegionSize;
            p += r.RegionSize;
        }
    }
    std::printf("pvz2: [CRASH]   %s %p: %s, protect=0x%lx, region %p+0x%zx, reservation base %p "
                "size %zu MiB%s\n",
                what, addr, state_name(mbi.State), (unsigned long)mbi.Protect, mbi.BaseAddress,
                (size_t)mbi.RegionSize, mbi.AllocationBase, (size_t)(reservation >> 20),
                reservation == (SIZE_T)128 * 1024 * 1024 ? " (= a dynarmic code cache)" : "");
}

void write_minidump(EXCEPTION_POINTERS *ep) {
    typedef BOOL(WINAPI * MiniDumpWriteDumpFn)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
                                               PMINIDUMP_EXCEPTION_INFORMATION,
                                               PMINIDUMP_USER_STREAM_INFORMATION,
                                               PMINIDUMP_CALLBACK_INFORMATION);
    HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
    if (dbghelp == nullptr) return;
    auto write_dump =
        reinterpret_cast<MiniDumpWriteDumpFn>(GetProcAddress(dbghelp, "MiniDumpWriteDump"));
    if (write_dump == nullptr) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char name[64];
    std::snprintf(name, sizeof(name), "crash_%04u%02u%02u_%02u%02u%02u.dmp", t.wYear, t.wMonth,
                  t.wDay, t.wHour, t.wMinute, t.wSecond);
    HANDLE f = CreateFileA(name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    MINIDUMP_EXCEPTION_INFORMATION info{};
    info.ThreadId = GetCurrentThreadId();
    info.ExceptionPointers = ep;
    info.ClientPointers = FALSE;
    const BOOL ok = write_dump(GetCurrentProcess(), GetCurrentProcessId(), f,
                               (MINIDUMP_TYPE)(MiniDumpNormal | MiniDumpWithThreadInfo |
                                               MiniDumpWithUnloadedModules),
                               &info, nullptr, nullptr);
    CloseHandle(f);
    std::printf("pvz2: [CRASH]   minidump %s %s\n", name, ok ? "written" : "FAILED");
}

LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep) {
    static volatile LONG entered = 0;
    if (InterlockedExchange(&entered, 1) != 0) return EXCEPTION_CONTINUE_SEARCH;
    const EXCEPTION_RECORD *er = ep->ExceptionRecord;
    std::printf("pvz2: [CRASH] host exception 0x%08lx at %p on thread %lu\n",
                (unsigned long)er->ExceptionCode, er->ExceptionAddress,
                (unsigned long)GetCurrentThreadId());
    pvz2_event_log_printf("CRASH", "host_exception", "code=0x%08lx address=%p thread=%lu",
                          (unsigned long)er->ExceptionCode, er->ExceptionAddress,
                          (unsigned long)GetCurrentThreadId());
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
        const ULONG_PTR kind = er->ExceptionInformation[0];
        const void *target = reinterpret_cast<const void *>(er->ExceptionInformation[1]);
        std::printf("pvz2: [CRASH]   access violation: %s of %p\n",
                    kind == 0 ? "read" : kind == 1 ? "write" : kind == 8 ? "EXECUTE" : "?", target);
        describe_memory("target", target);
    }
    describe_memory("instruction", er->ExceptionAddress);
#if defined(_M_X64)
    const CONTEXT *cx = ep->ContextRecord;
    std::printf("pvz2: [CRASH]   rip=%p rsp=%p rbp=%p rax=%p rcx=%p rdx=%p r15=%p\n",
                (void *)cx->Rip, (void *)cx->Rsp, (void *)cx->Rbp, (void *)cx->Rax,
                (void *)cx->Rcx, (void *)cx->Rdx, (void *)cx->R15);
    /* The return address on top of the stack: for a jump/call into a bad
     * page this is usually the JIT code (or host code) that made it. */
    if (cx->Rsp != 0) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery((const void *)cx->Rsp, &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT) {
            const void *ret = *reinterpret_cast<void *const *>(cx->Rsp);
            std::printf("pvz2: [CRASH]   [rsp] = %p\n", ret);
            describe_memory("[rsp]", ret);
        }
    }
#endif
    std::fflush(stdout);
    pvz2_event_log_footer("crash");
    pvz2_event_log_flush();
    write_minidump(ep);
    std::fflush(stdout);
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
    AddVectoredExceptionHandler(1, crash_vectored);
    SetUnhandledExceptionFilter(crash_filter);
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

#else

extern "C" void pvz2_install_crash_handler(void) {}
extern "C" void pvz2_crash_set_fastmem_window(const void *, size_t) {}

#endif
