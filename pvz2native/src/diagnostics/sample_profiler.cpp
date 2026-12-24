// SPDX-License-Identifier: MIT
/* M0.8.45: a sampling profiler for the window thread (PVZ2_SAMPLE_PROFILE=1).
 *
 * Counting import calls says how OFTEN the guest leaves the JIT, not where the
 * time goes. This samples the thread that runs onDrawFrame ~1000 times a
 * second and classifies each instruction pointer:
 *   - JIT code: inside a dynarmic code cache (an anonymous 128 MiB reservation),
 *     i.e. translated ARM code running;
 *   - pvz2native.exe: the translator, dynarmic's compiler, our import handlers;
 *     the top RVAs are printed so pvz2native.map can name them;
 *   - any other module by name (the GL driver, ntdll, ucrtbase...).
 * Every 10 s it prints the split. Windows only.
 *
 * The sampled thread is resumed BEFORE anything that can take a lock
 * (VirtualQuery, GetModuleHandleEx -> loader lock, heap, stdio): suspending a
 * thread that holds such a lock and then waiting on it is the classic sampling
 * profiler deadlock.
 */

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <timeapi.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "winmm.lib")

namespace {

struct RegionInfo {
    std::string name;
    bool is_exe = false;
    uintptr_t base = 0;
};

HANDLE g_target = nullptr;

/* PVZ2_SAMPLE_PERIOD_MS: a shorter period than the usual 10 s, to look at the start-up alone. */
const DWORD kReportMs = std::getenv("PVZ2_SAMPLE_PERIOD_MS") != nullptr ? (DWORD)std::max(500, std::atoi(std::getenv("PVZ2_SAMPLE_PERIOD_MS"))) : 10000;

} // namespace

/* runtime/dynarmic_config.cpp (M0.8.46): the window thread's current guest
 * register file, and a guest address -> "module!function+off" formatter. */
extern "C" const uint32_t *pvz2_window_guest_regs(void);
extern "C" void pvz2_guest_symbolize(uint32_t pc, char *out, size_t n);

namespace {

/* Group guest PCs by function (or by the stretch after the last exported
 * symbol, for the many unexported engine functions) and print the top n. */
void print_guest_functions(const char *prefix, const std::unordered_map<uint32_t, uint64_t> &by_pc,
                           uint64_t total) {
    if (by_pc.empty() || total == 0) return;
    std::unordered_map<std::string, uint64_t> by_fn;
    std::vector<std::pair<uint32_t, uint64_t>> pcs(by_pc.begin(), by_pc.end());
    for (const auto &kv : pcs) {
        char buf[256];
        pvz2_guest_symbolize(kv.first, buf, sizeof(buf));
        std::string key = buf;
        /* "mod!Name+0x1c" -> "mod!Name"; "mod+0x1234 (after Name)" -> "mod (after Name)" */
        const size_t plus = key.find("+0x");
        if (plus != std::string::npos) {
            const size_t end = key.find(' ', plus);
            key.erase(plus, end == std::string::npos ? std::string::npos : end - plus);
        }
        by_fn[key] += kv.second;
    }
    std::vector<std::pair<std::string, uint64_t>> fns(by_fn.begin(), by_fn.end());
    std::sort(fns.begin(), fns.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    std::printf("%s guest functions:", prefix);
    for (size_t i = 0; i < fns.size() && i < 14; ++i) {
        std::printf(" %s=%.1f%%;", fns[i].first.c_str(), 100.0 * (double)fns[i].second / (double)total);
    }
    std::sort(pcs.begin(), pcs.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    std::printf("\n%s guest hot PCs:", prefix);
    for (size_t i = 0; i < pcs.size() && i < 10; ++i) {
        char buf[256];
        pvz2_guest_symbolize(pcs[i].first, buf, sizeof(buf));
        std::printf(" 0x%08x %s=%.1f%%;", pcs[i].first, buf, 100.0 * (double)pcs[i].second / (double)total);
    }
    std::printf("\n");
}

/* M0.8.46: frame boundaries from the window thread, so a single long frame
 * (a loading hitch) can be reported on its own instead of being averaged into
 * a 10 s window. Written by pvz2_sample_frame_boundary(). */
std::atomic<uint64_t> g_frame_seq{0};
std::atomic<int64_t> g_frame_start_qpc{0};
constexpr double kHitchMs = 200.0;

/* Name of the exported function at or below `ip` in the module loaded at
 * `base`, e.g. "RtlAllocateHeap+0x2c". Internal (unexported) code is attributed
 * to the nearest export below it, so treat it as a neighbourhood, not proof. */
std::string nearest_export_pinned(uintptr_t base, uintptr_t ip);

/* The module may have been unloaded since it was sampled (an IME or overlay
 * DLL): take a reference while its headers are read, and give up if the
 * address no longer belongs to the same module (M0.8.46 review). */
std::string nearest_export(uintptr_t base, uintptr_t ip) {
    HMODULE h = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCSTR>(ip), &h)) {
        return "?(unloaded)";
    }
    std::string s = reinterpret_cast<uintptr_t>(h) == base ? nearest_export_pinned(base, ip) : "?(unloaded)";
    FreeLibrary(h);
    return s;
}

std::string nearest_export_pinned(uintptr_t base, uintptr_t ip) {
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return "?";
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (dir.VirtualAddress == 0) return "?";
    const auto *exp = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY *>(base + dir.VirtualAddress);
    const auto *names = reinterpret_cast<const DWORD *>(base + exp->AddressOfNames);
    const auto *ords = reinterpret_cast<const WORD *>(base + exp->AddressOfNameOrdinals);
    const auto *funcs = reinterpret_cast<const DWORD *>(base + exp->AddressOfFunctions);
    const uintptr_t rva = ip - base;
    DWORD best = 0;
    const char *best_name = nullptr;
    for (DWORD i = 0; i < exp->NumberOfNames; ++i) {
        const DWORD f = funcs[ords[i]];
        if (f <= rva && f >= best) {
            best = f;
            best_name = reinterpret_cast<const char *>(base + names[i]);
        }
    }
    if (best_name == nullptr) return "?";
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%s+0x%llx", best_name, (unsigned long long)(rva - best));
    return buf;
}

std::string classify(uintptr_t ip, uintptr_t exe_base, uintptr_t *alloc_base_out) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<void *>(ip), &mbi, sizeof(mbi)) == 0) return "?";
    const uintptr_t alloc = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
    *alloc_base_out = alloc;
    if (alloc == exe_base) return "pvz2native.exe";
    HMODULE mod = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(ip), &mod) && mod != nullptr) {
        char path[MAX_PATH] = {};
        GetModuleFileNameA(mod, path, MAX_PATH);
        const char *slash = std::strrchr(path, '\\');
        return slash ? slash + 1 : path;
    }
    /* Not a module: size the whole reservation (a dynarmic code cache is 128 MiB). */
    SIZE_T total = 0;
    const char *p = reinterpret_cast<const char *>(alloc);
    MEMORY_BASIC_INFORMATION r{};
    while (VirtualQuery(p, &r, sizeof(r)) != 0 && reinterpret_cast<uintptr_t>(r.AllocationBase) == alloc) {
        total += r.RegionSize;
        p += r.RegionSize;
    }
    return total == (SIZE_T)128 * 1024 * 1024 ? "JIT code (translated ARM)"
                                              : "anon " + std::to_string(total >> 20) + " MiB";
}

void sampler_loop() {
    const uintptr_t exe_base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    uintptr_t exe_end = exe_base;
    {
        const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(exe_base);
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(exe_base + dos->e_lfanew);
        exe_end = exe_base + nt->OptionalHeader.SizeOfImage;
    }
    timeBeginPeriod(1);
    std::unordered_map<std::string, uint64_t> by_region;
    std::unordered_map<uint32_t, uint64_t> by_exe_rva;
    /* system-module samples, keyed by (allocation base, ip) */
    std::unordered_map<uintptr_t, uint64_t> by_module_ip;
    std::unordered_map<uintptr_t, uintptr_t> module_base_of_ip;
    /* M0.8.46: a thread sitting in a syscall stub (ntdll Zw*, win32u NtUser*)
     * has its return address at [rsp] -- the stubs push no frame. Keyed by
     * (stub ip, return address) so the report can say who made the call. */
    std::unordered_map<uintptr_t, std::unordered_map<uintptr_t, uint64_t>> callers_of_ip;
    /* ...and the first stack word that points into pvz2native.exe: the nearest
     * of OUR frames below a system call, whoever sits in between. */
    std::unordered_map<uintptr_t, std::unordered_map<uint32_t, uint64_t>> exe_frame_of_ip;
    std::unordered_map<uintptr_t, std::string> region_cache; /* allocation base -> name */
    uint64_t samples = 0;
    DWORD window_start = GetTickCount();
    /* Per-frame accumulators for the hitch report. */
    LARGE_INTEGER qpf{};
    QueryPerformanceFrequency(&qpf);
    uint64_t cur_frame = g_frame_seq.load(std::memory_order_acquire);
    int64_t cur_frame_start = g_frame_start_qpc.load(std::memory_order_acquire);
    uint64_t h_samples = 0;
    std::unordered_map<std::string, uint64_t> h_region;
    std::unordered_map<uint32_t, uint64_t> h_rva;
    std::unordered_map<uintptr_t, uint64_t> h_mod_ip;
    std::unordered_map<uintptr_t, uintptr_t> h_mod_base;
    std::unordered_map<uint32_t, uint64_t> h_gpc;  /* guest PC of JIT samples, this frame */
    std::unordered_map<uint32_t, uint64_t> by_gpc; /* ... and this 10 s window */
    for (;;) {
        Sleep(1);
        if (SuspendThread(g_target) == (DWORD)-1) break; /* thread gone */
        CONTEXT ctx{};
        ctx.ContextFlags = CONTEXT_CONTROL;
        const BOOL got = GetThreadContext(g_target, &ctx);
        /* Read [rsp] while the thread is still suspended: the stack is ours,
         * committed, and a plain load takes no lock. */
        /* Guest PC: read while the thread is suspended (plain loads). */
        uint32_t guest_pc = 0;
        if (got) {
            if (const uint32_t *gr = pvz2_window_guest_regs()) guest_pc = gr[15];
        }
        uintptr_t ret = 0;
        uintptr_t stack[96];
        size_t stack_words = 0;
        if (got && ctx.Rsp != 0) {
            /* Only a committed, readable, NON-guard region (M0.8.46 review):
             * touching another thread's PAGE_GUARD stack page would raise
             * STATUS_GUARD_PAGE_VIOLATION here and eat that thread's guard. */
            MEMORY_BASIC_INFORMATION smbi{};
            if (VirtualQuery(reinterpret_cast<void *>(ctx.Rsp), &smbi, sizeof(smbi)) != 0 &&
                smbi.State == MEM_COMMIT && (smbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0) {
                const uintptr_t end = reinterpret_cast<uintptr_t>(smbi.BaseAddress) + smbi.RegionSize;
                stack_words = std::min<size_t>(96, (end - ctx.Rsp) / sizeof(uintptr_t));
                std::memcpy(stack, reinterpret_cast<const void *>(ctx.Rsp), stack_words * sizeof(uintptr_t));
                if (stack_words > 0) ret = stack[0];
            }
        }
        ResumeThread(g_target);
        if (!got) continue;
        const uintptr_t ip = static_cast<uintptr_t>(ctx.Rip);

        uintptr_t alloc = 0;
        std::string name;
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<void *>(ip), &mbi, sizeof(mbi)) != 0) {
            alloc = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
            auto it = region_cache.find(alloc);
            if (it != region_cache.end()) {
                name = it->second;
            } else {
                uintptr_t ab = 0;
                name = classify(ip, exe_base, &ab);
                region_cache.emplace(alloc, name);
            }
        } else {
            name = "?";
        }
        /* Frame changed since the last sample: report the finished one if it
         * was a hitch, then start accumulating the new one. */
        const uint64_t frame_now = g_frame_seq.load(std::memory_order_acquire);
        if (frame_now != cur_frame) {
            const int64_t start_now = g_frame_start_qpc.load(std::memory_order_acquire);
            const double ms = qpf.QuadPart > 0 && cur_frame_start != 0
                                  ? 1000.0 * (double)(start_now - cur_frame_start) / (double)qpf.QuadPart
                                  : 0.0;
            if (ms >= kHitchMs && h_samples > 0) {
                auto top = [](const auto &m, size_t n) {
                    std::vector<std::pair<typename std::decay_t<decltype(m)>::key_type, uint64_t>> v(m.begin(), m.end());
                    std::sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
                    if (v.size() > n) v.resize(n);
                    return v;
                };
                std::printf("pvz2: [hitch] frame %llu took %.0f ms, %llu samples:", (unsigned long long)cur_frame, ms,
                            (unsigned long long)h_samples);
                for (const auto &kv : top(h_region, 6)) {
                    std::printf(" %s %.1f%%;", kv.first.c_str(), 100.0 * (double)kv.second / (double)h_samples);
                }
                std::printf("\npvz2: [hitch]   pvz2native.exe RVAs:");
                for (const auto &kv : top(h_rva, 16)) {
                    std::printf(" %x=%.1f%%", kv.first, 100.0 * (double)kv.second / (double)h_samples);
                }
                std::unordered_map<std::string, uint64_t> h_sym;
                for (const auto &kv : h_mod_ip) {
                    std::string sym = nearest_export(h_mod_base[kv.first], kv.first);
                    const size_t plus = sym.find('+');
                    if (plus != std::string::npos) sym.resize(plus);
                    auto rc = region_cache.find(h_mod_base[kv.first]);
                    h_sym[(rc != region_cache.end() ? rc->second : std::string("?")) + "!" + sym] += kv.second;
                }
                std::printf("\npvz2: [hitch]   system:");
                for (const auto &kv : top(h_sym, 8)) {
                    std::printf(" %s=%.1f%%", kv.first.c_str(), 100.0 * (double)kv.second / (double)h_samples);
                }
                std::printf("\n");
                print_guest_functions("pvz2: [hitch]  ", h_gpc, h_samples);
                std::fflush(stdout);
            }
            cur_frame = frame_now;
            cur_frame_start = start_now;
            h_samples = 0;
            h_region.clear();
            h_rva.clear();
            h_mod_ip.clear();
            h_mod_base.clear();
            h_gpc.clear();
        }
        ++h_samples;
        ++h_region[name];
        if (guest_pc != 0 && name.rfind("JIT", 0) == 0) {
            ++h_gpc[guest_pc];
            ++by_gpc[guest_pc];
        }
        if (alloc == exe_base) {
            ++h_rva[static_cast<uint32_t>(ip - exe_base)];
        } else if (name.rfind("JIT", 0) != 0 && name.rfind("anon", 0) != 0 && name != "?") {
            ++h_mod_ip[ip];
            h_mod_base[ip] = alloc;
        }

        ++by_region[name];
        if (alloc == exe_base) {
            ++by_exe_rva[static_cast<uint32_t>(ip - exe_base)];
        } else if (name.rfind("JIT", 0) != 0 && name.rfind("anon", 0) != 0 && name != "?") {
            ++by_module_ip[ip];
            module_base_of_ip[ip] = alloc;
            ++callers_of_ip[ip][ret];
            uint32_t exe_rva = 0;
            for (size_t w = 0; w < stack_words; ++w) {
                if (stack[w] > exe_base && stack[w] < exe_end) {
                    exe_rva = static_cast<uint32_t>(stack[w] - exe_base);
                    break;
                }
            }
            ++exe_frame_of_ip[ip][exe_rva];
        }
        ++samples;

        const DWORD now = GetTickCount();
        if (now - window_start >= kReportMs && samples > 0) {
            std::vector<std::pair<std::string, uint64_t>> regions(by_region.begin(), by_region.end());
            std::sort(regions.begin(), regions.end(),
                      [](const auto &a, const auto &b) { return a.second > b.second; });
            std::printf("pvz2: [sample] window thread, %llu samples in %.1f s:",
                        (unsigned long long)samples, (now - window_start) / 1000.0);
            for (size_t i = 0; i < regions.size() && i < 8; ++i) {
                std::printf(" %s %.1f%%;", regions[i].first.c_str(),
                            100.0 * (double)regions[i].second / (double)samples);
            }
            std::printf("\n");
            std::vector<std::pair<uint32_t, uint64_t>> rvas(by_exe_rva.begin(), by_exe_rva.end());
            std::sort(rvas.begin(), rvas.end(),
                      [](const auto &a, const auto &b) { return a.second > b.second; });
            std::printf("pvz2: [sample] pvz2native.exe top RVAs (name them with pvz2native.map):");
            for (size_t i = 0; i < rvas.size() && i < 4000; ++i) {
                std::printf(" %x=%.1f%%", rvas[i].first, 100.0 * (double)rvas[i].second / (double)samples);
            }
            std::printf("\n");
            /* system modules: nearest export of the hottest addresses, grouped */
            std::unordered_map<std::string, uint64_t> by_symbol;
            for (const auto &kv : by_module_ip) {
                const uintptr_t base = module_base_of_ip[kv.first];
                auto rc = region_cache.find(base);
                std::string sym = nearest_export(base, kv.first);
                const size_t plus = sym.find('+');
                if (plus != std::string::npos) sym.resize(plus); /* group by function */
                by_symbol[(rc != region_cache.end() ? rc->second : std::string("?")) + "!" + sym] += kv.second;
            }
            std::vector<std::pair<std::string, uint64_t>> syms(by_symbol.begin(), by_symbol.end());
            std::sort(syms.begin(), syms.end(),
                      [](const auto &a, const auto &b) { return a.second > b.second; });
            std::printf("pvz2: [sample] system modules by nearest export:");
            for (size_t i = 0; i < syms.size() && i < 14; ++i) {
                std::printf(" %s=%.1f%%", syms[i].first.c_str(), 100.0 * (double)syms[i].second / (double)samples);
            }
            std::printf("\n");
            /* Syscall stubs: who called them ([rsp] = return address). */
            std::unordered_map<std::string, uint64_t> by_call;
            for (const auto &kv : callers_of_ip) {
                const uintptr_t base = module_base_of_ip[kv.first];
                std::string stub = nearest_export(base, kv.first);
                const size_t plus = stub.find('+');
                if (plus != std::string::npos) stub.resize(plus);
                if (stub.rfind("Zw", 0) != 0 && stub.rfind("Nt", 0) != 0) continue;
                for (const auto &rc : kv.second) {
                    std::string who = "?";
                    MEMORY_BASIC_INFORMATION mbi{};
                    if (rc.first != 0 &&
                        VirtualQuery(reinterpret_cast<void *>(rc.first), &mbi, sizeof(mbi)) != 0) {
                        const uintptr_t cb = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
                        uintptr_t ab = 0;
                        auto it = region_cache.find(cb);
                        const std::string mod = it != region_cache.end() ? it->second
                                                                         : classify(rc.first, exe_base, &ab);
                        char buf[64];
                        if (cb == exe_base) {
                            std::snprintf(buf, sizeof(buf), "exe+%llx",
                                          (unsigned long long)(rc.first - exe_base));
                            who = buf;
                        } else if (mbi.Type == MEM_IMAGE) {
                            who = mod + "!" + nearest_export(cb, rc.first);
                        } else {
                            who = mod;
                        }
                    }
                    by_call[stub + " <- " + who] += rc.second;
                }
            }
            std::vector<std::pair<std::string, uint64_t>> calls(by_call.begin(), by_call.end());
            std::sort(calls.begin(), calls.end(),
                      [](const auto &a, const auto &b) { return a.second > b.second; });
            std::printf("pvz2: [sample] syscalls by caller:");
            for (size_t i = 0; i < calls.size() && i < 10; ++i) {
                std::printf(" %s=%.1f%%;", calls[i].first.c_str(),
                            100.0 * (double)calls[i].second / (double)samples);
            }
            std::printf("\n");
            /* The same syscalls by the nearest pvz2native.exe frame (resolve the
             * RVA with pvz2native.map). */
            std::unordered_map<std::string, uint64_t> by_exe_frame;
            for (const auto &kv : exe_frame_of_ip) {
                std::string stub = nearest_export(module_base_of_ip[kv.first], kv.first);
                const size_t plus = stub.find('+');
                if (plus != std::string::npos) stub.resize(plus);
                if (stub.rfind("Zw", 0) != 0 && stub.rfind("Nt", 0) != 0) continue;
                if (stub == "ZwDelayExecution") continue; /* the frame limiter's sleep */
                for (const auto &rf : kv.second) {
                    char buf[48];
                    std::snprintf(buf, sizeof(buf), " <- exe+%x", rf.first);
                    by_exe_frame[stub + buf] += rf.second;
                }
            }
            std::vector<std::pair<std::string, uint64_t>> frames(by_exe_frame.begin(), by_exe_frame.end());
            std::sort(frames.begin(), frames.end(),
                      [](const auto &a, const auto &b) { return a.second > b.second; });
            std::printf("pvz2: [sample] syscalls by nearest pvz2native.exe frame:");
            for (size_t i = 0; i < frames.size() && i < 10; ++i) {
                std::printf(" %s=%.1f%%;", frames[i].first.c_str(),
                            100.0 * (double)frames[i].second / (double)samples);
            }
            std::printf("\n");
            std::fflush(stdout);
            by_module_ip.clear();
            module_base_of_ip.clear();
            print_guest_functions("pvz2: [sample]", by_gpc, samples);
            by_gpc.clear();
            callers_of_ip.clear();
            exe_frame_of_ip.clear();
            by_region.clear();
            by_exe_rva.clear();
            samples = 0;
            window_start = now;
        }
    }
    timeEndPeriod(1);
}

}  // namespace

/* Called on the window thread: that is the thread sampled. */
extern "C" void pvz2_start_sample_profiler(void) {
    if (std::getenv("PVZ2_SAMPLE_PROFILE") == nullptr) return;
    HANDLE self = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &self,
                         THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION,
                         FALSE, 0)) {
        std::printf("pvz2: [sample] could not open the window thread -- profiler off\n");
        return;
    }
    g_target = self;
    std::thread(sampler_loop).detach();
    std::printf("pvz2: [sample] sampling the window thread ~1000x/s (PVZ2_SAMPLE_PROFILE)\n");
}

/* Called by the window thread once per frame (after the swap). Two atomic
 * stores when the profiler is on; nothing at all when it is off. */
extern "C" void pvz2_sample_frame_boundary(void) {
    if (g_target == nullptr) return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    g_frame_start_qpc.store(now.QuadPart, std::memory_order_release);
    g_frame_seq.fetch_add(1, std::memory_order_acq_rel);
}

#else

extern "C" void pvz2_start_sample_profiler(void) {}
extern "C" void pvz2_sample_frame_boundary(void) {}

#endif
