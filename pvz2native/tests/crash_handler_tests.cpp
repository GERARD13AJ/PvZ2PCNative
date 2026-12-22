// SPDX-License-Identifier: MIT
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>

#include <pvz2native/diagnostics/crash_handler.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr std::uint32_t kTestSessionId = 0xC0FFEE68u;

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

bool WINAPI read_dump_stream(PVOID base, ULONG stream_type, PMINIDUMP_DIRECTORY *directory,
                             PVOID *stream, ULONG *stream_size) {
    using ReadStreamFn = BOOL(WINAPI *)(PVOID, ULONG, PMINIDUMP_DIRECTORY *, PVOID *, ULONG *);
    static HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
    if (dbghelp == nullptr) return false;
    static auto read_stream =
        reinterpret_cast<ReadStreamFn>(GetProcAddress(dbghelp, "MiniDumpReadDumpStream"));
    return read_stream != nullptr &&
           read_stream(base, stream_type, directory, stream, stream_size) != FALSE;
}

void validate_dump(const fs::path &path, const std::string &expected_log_path) {
    HANDLE file = CreateFileA(path.string().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    require(file != INVALID_HANDLE_VALUE, "cannot open generated minidump");
    HANDLE mapping = CreateFileMappingA(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    require(mapping != nullptr, "cannot map generated minidump");
    void *base = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    require(base != nullptr, "cannot map minidump bytes");

    PMINIDUMP_DIRECTORY directory = nullptr;
    PVOID stream = nullptr;
    ULONG stream_size = 0;
    require(read_dump_stream(base, ExceptionStream, &directory, &stream, &stream_size),
            "minidump ExceptionStream is missing");
    require(stream_size >= sizeof(MINIDUMP_EXCEPTION_STREAM), "ExceptionStream is truncated");
    const auto *exception = static_cast<const MINIDUMP_EXCEPTION_STREAM *>(stream);
    require(exception->ExceptionRecord.ExceptionCode == EXCEPTION_ACCESS_VIOLATION,
            "minidump exception code is incorrect");
    require(exception->ThreadId != 0, "minidump exception thread id is missing");

    const ULONG custom_stream = static_cast<ULONG>(LastReservedStream) + 1;
    require(read_dump_stream(base, custom_stream, &directory, &stream, &stream_size),
            "session metadata user stream is missing");
    require(stream_size >= sizeof(pvz2_crash_dump_metadata), "user stream metadata is truncated");
    const auto *metadata = static_cast<const pvz2_crash_dump_metadata *>(stream);
    require(metadata->version == 1 && metadata->session_id == kTestSessionId,
            "session identity is incorrect in the user stream");
    require(metadata->exception_code == EXCEPTION_ACCESS_VIOLATION &&
                metadata->exception_address != 0 &&
                metadata->thread_id == exception->ThreadId,
            "exception details are incomplete in the user stream");
    require(std::string(metadata->event_log_path) == expected_log_path,
            "event-log path is not correlated with the dump");
    require(metadata->world_keys.version == 1,
            "World Keys crash snapshot is missing");
    require(metadata->world_keys.total_hooks == 4 &&
                metadata->world_keys.captured_hooks == 1 &&
                std::string(metadata->world_keys.names[0]) == "test_worldkeys" &&
                metadata->world_keys.total[0] == 12 &&
                metadata->world_keys.traced[0] == 10 &&
                metadata->world_keys.deduped[0] == 1 &&
                metadata->world_keys.limit_dropped[0] == 1,
            "World Keys counters were not retained in the user stream");

    require(read_dump_stream(base, ThreadListStream, &directory, &stream, &stream_size),
            "minidump thread list is missing");
    require(stream_size >= sizeof(ULONG) + sizeof(MINIDUMP_THREAD),
            "minidump thread list is empty");
    require(static_cast<const MINIDUMP_THREAD_LIST *>(stream)->NumberOfThreads > 0,
            "minidump has no captured threads");
    require(read_dump_stream(base, ModuleListStream, &directory, &stream, &stream_size),
            "minidump module list is missing");
    require(stream_size >= sizeof(ULONG) + sizeof(MINIDUMP_MODULE),
            "minidump module list is empty");
    require(static_cast<const MINIDUMP_MODULE_LIST *>(stream)->NumberOfModules > 0,
            "minidump has no loaded modules");

    UnmapViewOfFile(base);
    CloseHandle(mapping);
    CloseHandle(file);
}

}  // namespace

extern "C" void pvz2_guest_trace_crash_snapshot(pvz2_guest_trace_crash_state *out) {
    if (out != nullptr) {
        *out = {};
        out->version = 1;
        out->total_hooks = 4;
        out->captured_hooks = 1;
        std::memcpy(out->names[0], "test_worldkeys", sizeof("test_worldkeys"));
        out->total[0] = 12;
        out->traced[0] = 10;
        out->deduped[0] = 1;
        out->limit_dropped[0] = 1;
    }
}

int main(int argc, char **argv) {
    if (argc == 3 && std::string(argv[1]) == "--child") {
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        pvz2_install_crash_handler();
        pvz2_crash_set_event_log_path(argv[2], kTestSessionId);
        RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
        return 2;
    }

    try {
        char executable[MAX_PATH];
        const DWORD length = GetModuleFileNameA(nullptr, executable, MAX_PATH);
        require(length != 0 && length < MAX_PATH, "cannot resolve crash test executable");
        const fs::path directory = fs::temp_directory_path() /
            ("pvz2-crash-handler-" + std::to_string(GetCurrentProcessId()) + "-" +
             std::to_string(GetTickCount64()));
        fs::create_directories(directory);
        const fs::path event_log = directory / "log_c0ffee68.log";
        const std::string command = "\"" + std::string(executable) + "\" --child \"" +
                                    event_log.string() + "\"";
        std::vector<char> mutable_command(command.begin(), command.end());
        mutable_command.push_back('\0');

        STARTUPINFOA startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        require(CreateProcessA(nullptr, mutable_command.data(), nullptr, nullptr, FALSE,
                               CREATE_NO_WINDOW, nullptr, directory.string().c_str(), &startup,
                               &process) != FALSE,
                "cannot start isolated crash child");
        const DWORD wait = WaitForSingleObject(process.hProcess, 30000);
        DWORD exit_code = 0;
        const bool finished = wait == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &exit_code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        require(finished, "isolated crash child timed out");
        require(exit_code == EXCEPTION_ACCESS_VIOLATION, "child did not exit from the controlled exception");

        WIN32_FIND_DATAA found{};
        const std::string pattern =
            (directory / "crash_c0ffee68_*.dmp").string();
        HANDLE search = FindFirstFileA(pattern.c_str(), &found);
        require(search != INVALID_HANDLE_VALUE, "crash handler did not create a session dump");
        const fs::path dump = directory / found.cFileName;
        FindClose(search);
        validate_dump(dump, event_log.string());
        std::cout << "crash_handler_tests: PASS; dump=" << dump.string() << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "crash_handler_tests: FAIL: " << error.what() << '\n';
        return 1;
    }
}
