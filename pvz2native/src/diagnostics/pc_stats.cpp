// SPDX-License-Identifier: MIT
/* M0.8.58: PC state for log.log (see include/pvz2native/diagnostics/pc_stats.h). */
#include <pvz2native/diagnostics/pc_stats.h>

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#pragma comment(lib, "psapi.lib")

namespace {

unsigned long long ft100(const FILETIME &ft) {
    return (static_cast<unsigned long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

/* --- NVML (NVIDIA driver library), loaded at run time -----------------------
 * Only the handful of entry points below, with the C ABI documented in
 * nvml.h. No header or import library is needed; when nvml.dll is missing
 * (no NVIDIA driver) the GPU fields say so. */
typedef int nvmlReturn_t;
typedef void *nvmlDevice_t;
struct nvmlUtilization_t {
    unsigned int gpu;
    unsigned int memory;
};
struct nvmlMemory_t {
    unsigned long long total;
    unsigned long long free;
    unsigned long long used;
};
enum { NVML_SUCCESS = 0, NVML_TEMPERATURE_GPU = 0, NVML_CLOCK_GRAPHICS = 0, NVML_CLOCK_MEM = 2 };

struct Nvml {
    bool tried = false;
    bool ok = false;
    const char *why = "not tried";
    nvmlDevice_t dev = nullptr;
    nvmlReturn_t (*get_util)(nvmlDevice_t, nvmlUtilization_t *) = nullptr;
    nvmlReturn_t (*get_temp)(nvmlDevice_t, int, unsigned int *) = nullptr;
    nvmlReturn_t (*get_mem)(nvmlDevice_t, nvmlMemory_t *) = nullptr;
    nvmlReturn_t (*get_clock)(nvmlDevice_t, int, unsigned int *) = nullptr;
    nvmlReturn_t (*get_power)(nvmlDevice_t, unsigned int *) = nullptr;
    nvmlReturn_t (*get_fan)(nvmlDevice_t, unsigned int *) = nullptr;
};
Nvml g_nvml;

template <typename T>
bool load_fn(HMODULE lib, const char *name, T &out) {
    out = reinterpret_cast<T>(reinterpret_cast<void *>(GetProcAddress(lib, name)));
    return out != nullptr;
}

void nvml_init() {
    if (g_nvml.tried) return;
    g_nvml.tried = true;
    HMODULE lib = LoadLibraryA("nvml.dll"); /* System32 since driver R418 */
    if (lib == nullptr) {
        char path[MAX_PATH];
        const DWORD n = ExpandEnvironmentStringsA(
            "%ProgramFiles%\\NVIDIA Corporation\\NVSMI\\nvml.dll", path, MAX_PATH);
        if (n > 0 && n < MAX_PATH) lib = LoadLibraryA(path);
    }
    if (lib == nullptr) {
        g_nvml.why = "no nvml.dll";
        return;
    }
    nvmlReturn_t (*init)() = nullptr;
    nvmlReturn_t (*by_index)(unsigned int, nvmlDevice_t *) = nullptr;
    if (!load_fn(lib, "nvmlInit_v2", init) ||
        !load_fn(lib, "nvmlDeviceGetHandleByIndex_v2", by_index)) {
        g_nvml.why = "nvml entry points missing";
        return;
    }
    if (init() != NVML_SUCCESS) {
        g_nvml.why = "nvmlInit failed";
        return;
    }
    if (by_index(0, &g_nvml.dev) != NVML_SUCCESS) {
        g_nvml.why = "no NVIDIA device 0";
        return;
    }
    load_fn(lib, "nvmlDeviceGetUtilizationRates", g_nvml.get_util);
    load_fn(lib, "nvmlDeviceGetTemperature", g_nvml.get_temp);
    load_fn(lib, "nvmlDeviceGetMemoryInfo", g_nvml.get_mem);
    load_fn(lib, "nvmlDeviceGetClockInfo", g_nvml.get_clock);
    load_fn(lib, "nvmlDeviceGetPowerUsage", g_nvml.get_power);
    load_fn(lib, "nvmlDeviceGetFanSpeed", g_nvml.get_fan);
    g_nvml.ok = true;
    g_nvml.why = "ok";
}

unsigned long long g_last_sys_busy = 0, g_last_sys_total = 0, g_last_proc = 0;

}  // namespace

extern "C" void pvz2_pc_stats_line(char *out, size_t cap) {
    if (out == nullptr || cap == 0) return;
    out[0] = '\0';
    int off = 0;
    auto add = [&](const char *fmt, auto... args) {
        if (off < 0 || static_cast<size_t>(off) >= cap) return;
        const int n = std::snprintf(out + off, cap - static_cast<size_t>(off), fmt, args...);
        if (n > 0) off += n;
    };

    /* CPU: whole PC and this process, over the span since the previous call. */
    FILETIME idle{}, kern{}, user{};
    FILETIME created{}, exited{}, pkern{}, puser{};
    if (GetSystemTimes(&idle, &kern, &user) &&
        GetProcessTimes(GetCurrentProcess(), &created, &exited, &pkern, &puser)) {
        const unsigned long long total = ft100(kern) + ft100(user); /* kernel includes idle */
        const unsigned long long busy = total - ft100(idle);
        const unsigned long long proc = ft100(pkern) + ft100(puser);
        if (g_last_sys_total != 0 && total > g_last_sys_total) {
            const double dt = static_cast<double>(total - g_last_sys_total);
            add("cpu_sys=%.1f%% cpu_proc=%.1f%%",
                static_cast<double>(busy - g_last_sys_busy) / dt * 100.0,
                static_cast<double>(proc - g_last_proc) / dt * 100.0);
        } else {
            add("cpu_sys=first_sample cpu_proc=first_sample");
        }
        g_last_sys_total = total;
        g_last_sys_busy = busy;
        g_last_proc = proc;
    } else {
        add("cpu=unavailable");
    }
    add(" cores=%lu", static_cast<unsigned long>(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)));

    /* Threads of this process. */
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        THREADENTRY32 e{};
        e.dwSize = sizeof(e);
        unsigned count = 0;
        const DWORD pid = GetCurrentProcessId();
        if (Thread32First(snap, &e)) {
            do {
                if (e.th32OwnerProcessID == pid) ++count;
            } while (Thread32Next(snap, &e));
        }
        CloseHandle(snap);
        add(" threads=%u", count);
    }

    /* Memory: PC and process. */
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        add(" ram_used=%lluMiB ram_total=%lluMiB ram_load=%lu%%",
            (ms.ullTotalPhys - ms.ullAvailPhys) >> 20, ms.ullTotalPhys >> 20,
            static_cast<unsigned long>(ms.dwMemoryLoad));
    }
    PROCESS_MEMORY_COUNTERS_EX pm{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&pm),
                             sizeof(pm))) {
        add(" proc_ws=%lluMiB proc_private=%lluMiB",
            static_cast<unsigned long long>(pm.WorkingSetSize) >> 20,
            static_cast<unsigned long long>(pm.PrivateUsage) >> 20);
    }

    /* GPU (NVIDIA). */
    nvml_init();
    if (!g_nvml.ok) {
        add(" gpu=unavailable(%s)", g_nvml.why);
        return;
    }
    nvmlUtilization_t u{};
    if (g_nvml.get_util && g_nvml.get_util(g_nvml.dev, &u) == NVML_SUCCESS)
        add(" gpu=%u%% gpu_mem_ctrl=%u%%", u.gpu, u.memory);
    else
        add(" gpu=unavailable");
    unsigned int v = 0;
    if (g_nvml.get_temp && g_nvml.get_temp(g_nvml.dev, NVML_TEMPERATURE_GPU, &v) == NVML_SUCCESS)
        add(" gpu_temp=%uC", v);
    nvmlMemory_t m{};
    if (g_nvml.get_mem && g_nvml.get_mem(g_nvml.dev, &m) == NVML_SUCCESS)
        add(" vram_used=%lluMiB vram_total=%lluMiB", m.used >> 20, m.total >> 20);
    if (g_nvml.get_clock && g_nvml.get_clock(g_nvml.dev, NVML_CLOCK_GRAPHICS, &v) == NVML_SUCCESS)
        add(" gpu_clock=%uMHz", v);
    if (g_nvml.get_clock && g_nvml.get_clock(g_nvml.dev, NVML_CLOCK_MEM, &v) == NVML_SUCCESS)
        add(" vram_clock=%uMHz", v);
    if (g_nvml.get_power && g_nvml.get_power(g_nvml.dev, &v) == NVML_SUCCESS)
        add(" gpu_power=%.1fW", v / 1000.0);
    if (g_nvml.get_fan && g_nvml.get_fan(g_nvml.dev, &v) == NVML_SUCCESS) add(" gpu_fan=%u%%", v);
}

#else

extern "C" void pvz2_pc_stats_line(char *out, size_t cap) {
    if (out != nullptr && cap > 0) std::snprintf(out, cap, "pc=unsupported");
}

#endif
