// SPDX-License-Identifier: MIT
/* The emulator: dynarmic's configuration, one JIT per guest thread, and the
 * primitives that enter guest code. See runtime/dynarmic_config.h for why this
 * layer holds no address into libPVZ2.so.
 */

#include <pvz2native/runtime/dynarmic_config.h>
#include <pvz2native/runtime/dynarmic_config64.h>
#include "runtime_internal.h"

#include <algorithm>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <pvz2native/config.h>
#include <pvz2native/dex/dex.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/runtime/guest_trace.h>
#include <pvz2native/mods/extra_world.h>
#include <pvz2native/mods/first_mowers.h>
#include <pvz2native/mods/first_music.h>
#include <pvz2native/mods/first_names.h>
#include <pvz2native/mods/first_pool.h>
#include <pvz2native/mods/first_boss.h>
#include <pvz2native/mods/first_roof.h>
#include <pvz2native/mods/first_food.h>
#include <pvz2native/mods/infinite_world.h>
#include <pvz2native/mods/first_rules.h>
#include <pvz2native/mods/level_tools.h>
#include <pvz2native/mods/minigames.h>
#include <pvz2native/mods/mummy_cards.h>

#include <dynarmic/frontend/A32/a32_ir_emitter.h>
#include <dynarmic/frontend/A32/a32_types.h>

namespace pvz2native {
namespace runtime {

namespace dex = pvz2native::dex;
namespace guest_tls = pvz2native::guest_tls;

/* Ticks per Run() slice while non-zero -- see set_slice_override. */
std::atomic<std::uint32_t> g_slice_override{0};

/* Host callback run between JIT slices on the main thread. */
std::atomic<pvz2_host_pump_fn> g_host_pump{nullptr};

namespace {
std::mutex g_status_lock;
char g_status[160] = "starting";

/* Memory watchpoint state -- see watch_arm. */
std::uint32_t g_watch_lo = 0;
std::uint32_t g_watch_hi = 0;
std::uint32_t g_watch_budget = 0;
} // namespace

/* Imported-symbol handlers, cached by trampoline id.
 *
 * Every import arrives as "SVC #idx", and idx is stable for the life of the
 * process -- but the dispatcher used to re-resolve the NAME through a string
 * hash map on every single call. That is affordable at a few thousand calls and
 * absurd at the real volume: ResourceManager::Init issues millions of
 * __aeabi_memset calls (the compiler emits one per struct field), each of which
 * was re-hashing the same fourteen characters before doing four bytes of work.
 *
 * Sized once, before any guest code runs, and never resized: guest threads
 * index it concurrently, so growing it under them would be a data race on the
 * buffer itself. */
std::vector<ImportHandler> g_import_handlers;

pvz2_elf_image_t *g_image = nullptr;
GuestRuntime *g_runtime = nullptr;

CallStats g_last_call_stats;

/* --- M0.8.46: guest PC for the sampling profiler -----------------------------
 *
 * The register file of the Jit the WINDOW thread is running right now (the
 * main context or a nested-call Jit). dynarmic writes R15 at every block exit
 * and link, so while a block runs it holds that block's start: enough to say
 * which guest function a JIT sample belongs to. Only stored on the window
 * thread (guest_tls::self_id == 1), once per Run() -- not per instruction. */
std::atomic<const std::uint32_t *> g_window_guest_regs{nullptr};

/* M0.8.46: switches read on EVERY import call (up to ~130 000 per frame while a
 * level loads), fixed for the whole session: read once in
 * build_import_handler_cache() instead of through pvz2_config()/getenv-backed
 * helpers each time. */
struct HotFlags {
    bool pc_sample = false;
    bool gl_strict = false;
    bool import_profile = false;
};
HotFlags g_hot_flags;

struct WindowRegsScope {
    const std::uint32_t *prev = nullptr;
    bool active = false;
    explicit WindowRegsScope(Dynarmic::A32::Jit &jit) {
        if (guest_tls::self_id == 1) {
            active = true;
            prev = g_window_guest_regs.exchange(jit.Regs().data(), std::memory_order_acq_rel);
        }
    }
    ~WindowRegsScope() {
        if (active) g_window_guest_regs.store(prev, std::memory_order_release);
    }
};

/* Function symbols of every mapped module, sorted by address, built on first
 * use (by the profiler thread, from the immutable dynamic symbol tables). */
struct GuestSym {
    std::uint32_t addr, size;
    const char *name;
    const char *module;
};
std::vector<GuestSym> g_guest_syms;
std::once_flag g_guest_syms_once;

void build_guest_syms() {
    pvz2_elf_image_t *img = g_image;
    if (img == nullptr) return;
    for (std::uint32_t m = 0; m < img->module_count; ++m) {
        const pvz2_elf_module_t &mod = img->modules[m];
        if (mod.dynsym == nullptr || mod.dynstr == nullptr) continue;
        for (std::uint32_t i = 0; i < mod.dynsym_count; ++i) {
            const std::uint8_t *sym = mod.dynsym + (std::size_t)i * 16u; /* Elf32_Sym */
            std::uint32_t st_name, st_value, st_size;
            std::memcpy(&st_name, sym + 0, 4);
            std::memcpy(&st_value, sym + 4, 4);
            std::memcpy(&st_size, sym + 8, 4);
            const std::uint8_t st_info = sym[12];
            std::uint16_t st_shndx;
            std::memcpy(&st_shndx, sym + 14, 2);
            if ((st_info & 0xF) != 2 /* STT_FUNC */ || st_shndx == 0 || st_value == 0) continue;
            if (st_name >= mod.dynstr_size) continue;
            g_guest_syms.push_back({static_cast<std::uint32_t>(mod.base + (st_value & ~1u)), st_size,
                                    mod.dynstr + st_name, mod.name});
        }
    }
    std::sort(g_guest_syms.begin(), g_guest_syms.end(),
              [](const GuestSym &a, const GuestSym &b) { return a.addr < b.addr; });
}

extern "C" const std::uint32_t *pvz2_window_guest_regs(void) {
    return g_window_guest_regs.load(std::memory_order_acquire);
}

/* "libPVZ2.so!Name+0x1c" when pc lies inside an exported function, otherwise
 * "libPVZ2.so+0x123456 (after Name)" -- most engine functions are not
 * exported, so the second form is a neighbourhood, not an identification. */
extern "C" void pvz2_guest_symbolize(std::uint32_t pc, char *out, std::size_t n) {
    if (out == nullptr || n == 0) return;
    std::call_once(g_guest_syms_once, build_guest_syms);
    const pvz2_elf_image_t *img = g_image;
    const char *mod_name = "?";
    std::uint64_t mod_base = 0;
    if (img != nullptr) {
        for (std::uint32_t m = 0; m < img->module_count; ++m) {
            const pvz2_elf_module_t &mod = img->modules[m];
            if (pc >= mod.base && pc < mod.base + mod.span) {
                mod_name = mod.name;
                mod_base = mod.base;
                break;
            }
        }
    }
    auto it = std::upper_bound(g_guest_syms.begin(), g_guest_syms.end(), pc,
                               [](std::uint32_t v, const GuestSym &s) { return v < s.addr; });
    if (it != g_guest_syms.begin()) {
        const GuestSym &s = *(it - 1);
        if (pc < s.addr + (s.size != 0 ? s.size : 1u)) {
            std::snprintf(out, n, "%s!%s+0x%x", s.module, s.name, pc - s.addr);
            return;
        }
        if (std::strcmp(s.module, mod_name) == 0) {
            std::snprintf(out, n, "%s+0x%llx (after %s)", mod_name,
                          (unsigned long long)(pc - mod_base), s.name);
            return;
        }
    }
    std::snprintf(out, n, "%s+0x%llx", mod_name, (unsigned long long)(pc - mod_base));
}

ImportHandler resolve_import(std::uint32_t idx) {
    return idx < g_import_handlers.size() ? g_import_handlers[idx] : nullptr;
}

/* --- direct guest memory, without a host call per access -------------------
 *
 * Left unconfigured, dynarmic reaches guest memory only through the
 * UserCallbacks MemoryRead/MemoryWrite entry points -- a devirtualized host
 * call for every single LDR/STR the guest executes. Since img->mem is one flat
 * buffer covering the whole address space, an identity page table lets the JIT
 * inline those accesses as `page_table[vaddr >> 12][vaddr & 0xFFF]` instead,
 * and the callbacks then only serve what the table leaves unmapped (everything
 * at or above mem_size), which is exactly the range in_bounds() rejects.
 *
 * Entries are only installed for whole pages inside mem_size; the loader
 * allocates PVZ2_MEM_GUARD_SLACK past it so an unaligned wide access in the
 * final page stays inside the allocation. */
using Pvz2PageTable = std::array<std::uint8_t *, Dynarmic::A32::UserConfig::NUM_PAGE_TABLE_ENTRIES>;
std::unique_ptr<Pvz2PageTable> g_page_table;

/* M0.8.46: fastmem base (img->mem) or null. With it the JIT emits a guest
 * load/store as a single `mov reg, [r13 + vaddr]`; the page table above stays
 * as the fallback a block is retranslated onto after its first fault. Decided
 * once in build_page_table(), before the first Jit exists. */
std::uint8_t *g_fastmem_base = nullptr;

/* diagnostics/crash_handler.cpp: expected fastmem faults are not crashes. */
extern "C" void pvz2_crash_set_fastmem_window(const void *base, size_t size);

namespace {
std::unique_ptr<GuestThreadCtx> g_main_ctx;

Dynarmic::A32::UserConfig make_arm_user_config(GuestRuntime *rt, Pvz2Env *env,
                                               size_t processor_id, bool count_cycles) {
    Dynarmic::A32::UserConfig config;
    config.callbacks = env;
    config.global_monitor = &rt->monitor;
    config.processor_id = processor_id;
    /* Inline guest memory accesses -- see build_page_table(). Null (the config
     * opt-out) simply leaves every access on the callback path. */
    config.page_table = g_page_table.get();
    /* Every entry is img->mem, so the offset within the "page" is the whole
     * guest address. Saves a `mov`+`and` and, more usefully, the second scratch
     * register the JIT would otherwise reserve for the masked offset in every
     * load and store it emits. Set together with build_page_table(); see there. */
    config.absolute_offset_page_table = true;
    if (g_fastmem_base != nullptr) {
        config.fastmem_pointer = reinterpret_cast<std::uintptr_t>(g_fastmem_base);
        /* An access outside guest memory (the callbacks' in_bounds() territory)
         * faults once; dynarmic then retranslates that block onto the page-table
         * path above, so behaviour matches the non-fastmem build exactly.
         * Exclusive (LDREX/STREX) accesses stay on the page-table path. */
        config.recompile_on_fastmem_failure = true;
    }

    /* Tick accounting, and whether this context is worth its price -- see
     * GuestThreadCtx. Off means AddTicks/GetTicksRemaining are never called, so
     * Run() returns only when something halts it, which is exactly how
     * run_nested() drives worker threads and nested callbacks anyway. */
    config.enable_cycle_counting = count_cycles;

    /* All of dynarmic's SAFE optimizations: block linking, the return-stack
     * buffer, the fast dispatcher, and the IR passes. It is already the library
     * default, but stating it here makes it a decision rather than an accident,
     * and it is the biggest lever this build has for a weak host CPU -- every one
     * cuts either dispatcher lookups or emitted instructions. Unsafe opts (which
     * trade FP accuracy for speed) are deliberately NOT enabled: they are off by
     * default in dynarmic for a reason and a plants-vs-zombies frame is not worth
     * a wrong NaN. */
    config.optimizations = Dynarmic::all_safe_optimizations;
    /* M0.8.45: [cpu] accuracy = auto -- see config.h. */
    if (std::strcmp(pvz2_config()->cpu_accuracy, "auto") == 0) {
        config.unsafe_optimizations = true;
        config.optimizations |= Dynarmic::OptimizationFlag::Unsafe_UnfuseFMA |
                                Dynarmic::OptimizationFlag::Unsafe_IgnoreStandardFPCRValue |
                                Dynarmic::OptimizationFlag::Unsafe_InaccurateNaN;
        if (pvz2_config()->cpu_ignore_global_monitor) {
            config.optimizations |= Dynarmic::OptimizationFlag::Unsafe_IgnoreGlobalMonitor;
        }
    }

    /* The engine derives all its timing from the wall clock (gettimeofday), never
     * from the ARM generic timer, so tell the translator a wall clock backs
     * CNTPCT. That lets it skip the extra code it would otherwise emit around
     * cycle-timer reads -- a free reduction in generated code with no behavioural
     * change here. */
    config.wall_clock_cntpct = true;

    /* The render thread runs nearly all of the game. Booting 13.5.2 alone uses
     * about 126 of the default 128 MB of translated code, and a full cache is thrown away
     * whole: everything on screen is then translated again, mid-game. Only the
     * part in use is committed. PVZ2_JIT_CACHE_MB overrides it for measurements. */
    if (count_cycles) {
        const char *mb = std::getenv("PVZ2_JIT_CACHE_MB");
        const int value = mb != nullptr ? std::atoi(mb) : 0;
        config.code_cache_size = static_cast<size_t>(value >= 32 && value <= 1024 ? value : 256) << 20;
    }

    return config;
}
} // namespace

/* --- small shared services -------------------------------------------------- */

void set_slice_override(std::uint32_t ticks) {
    g_slice_override.store(ticks, std::memory_order_relaxed);
}

void set_host_pump(pvz2_host_pump_fn fn) { g_host_pump.store(fn, std::memory_order_relaxed); }

void set_status(const char *fmt, ...) {
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> lk(g_status_lock);
    std::memcpy(g_status, buf, sizeof(buf));
}

void copy_status(char *out, size_t n) {
    if (out == nullptr || n == 0) return;
    std::lock_guard<std::mutex> lk(g_status_lock);
    std::snprintf(out, n, "%s", g_status);
}

bool verbose_boot() { return pvz2_config()->verbose != 0; }

double ms_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

void watch_arm(std::uint32_t lo, std::uint32_t hi, std::uint32_t budget) {
    g_watch_lo = lo;
    g_watch_hi = hi;
    g_watch_budget = budget;
    /* The page table bypasses the write callbacks entirely, so the target's
     * pages have to go back on the slow path or nothing is ever reported. */
    for (std::uint32_t p = lo; p < hi; p += 1u << Dynarmic::A32::UserConfig::PAGE_BITS) {
        unmap_page_for_watch(p);
    }
    if (hi > lo) unmap_page_for_watch(hi - 1);
}

void watch_disarm() {
    g_watch_lo = g_watch_hi = 0;
    g_watch_budget = 0;
}

void build_page_table(pvz2_elf_image_t *img) {
    /* The memory watchpoint only works through the callbacks, so keep a way to
     * turn the table off wholesale. */
    if (pvz2_config()->no_page_table) {
        std::printf("pvz2: [runtime] no_page_table set -- guest memory goes through the slow "
                    "callback path\n");
        return;
    }
    constexpr std::uint32_t kPageSize = 1u << Dynarmic::A32::UserConfig::PAGE_BITS;
    g_page_table = std::make_unique<Pvz2PageTable>();
    g_page_table->fill(nullptr);
    std::uint32_t mapped = 0;
    for (std::uint64_t addr = 0; addr + kPageSize <= img->mem_size; addr += kPageSize) {
        /* img->mem, NOT img->mem + addr: absolute_offset_page_table is on, so
         * the JIT adds the full guest address to whatever it finds here. The
         * entry still doubles as the mapped/unmapped flag, which is what keeps
         * unmap_page_for_watch() and the out-of-bounds fallback working. */
        (*g_page_table)[addr >> Dynarmic::A32::UserConfig::PAGE_BITS] = img->mem;
        ++mapped;
    }
    std::printf("pvz2: guest memory mapped directly into the JIT (%u pages, %u MB)\n", mapped,
                (unsigned)(img->mem_size >> 20));

    /* M0.8.46: fastmem. Watches work by unmapping page-table entries, which a
     * fastmem access never consults -- so any requested watch turns it off. */
    const char *why_not = nullptr;
    if (!pvz2_config()->cpu_fastmem) {
        why_not = "[cpu] fastmem = 0";
    } else if (!img->mem_fastmem_window) {
        why_not = "guest memory is not inside a 4 GiB reservation";
    } else if (std::getenv("PVZ2_WATCH_RESOURCE_CONTEXT") != nullptr ||
               std::getenv("PVZ2_WATCH_JNI_ENV") != nullptr ||
               std::getenv("PVZ2_WATCH_FILE_DRIVER") != nullptr) {
        why_not = "a memory watch is requested (watches need the page-table path)";
    }
    if (why_not == nullptr) {
        g_fastmem_base = img->mem;
        pvz2_crash_set_fastmem_window(img->mem, ((size_t)1 << 32) + 0x10000u);
        std::printf("pvz2: [cpu] fastmem on: guest loads/stores are one host instruction\n");
    } else {
        std::printf("pvz2: [cpu] fastmem off: %s\n", why_not);
    }
}

void unmap_page_for_watch(std::uint32_t vaddr) {
    if (!g_page_table) return;
    (*g_page_table)[vaddr >> Dynarmic::A32::UserConfig::PAGE_BITS] = nullptr;
}

/* M0.8.45: the inverse. A watched page used to stay on the slow callback path
 * for the rest of the session even after its watch had spent its budget --
 * and the default resource-context watch covers a page of hot engine globals,
 * so every frame paid for it. Called when a watch ends. */
void remap_watched_pages(std::uint8_t *mem) {
    if (!g_page_table || mem == nullptr || g_watch_lo >= g_watch_hi) return;
    for (std::uint32_t p = g_watch_lo; p < g_watch_hi; p += 1u << Dynarmic::A32::UserConfig::PAGE_BITS) {
        (*g_page_table)[p >> Dynarmic::A32::UserConfig::PAGE_BITS] = mem;
    }
    (*g_page_table)[(g_watch_hi - 1) >> Dynarmic::A32::UserConfig::PAGE_BITS] = mem;
}

namespace {
bool import_profile_on(); /* defined below, with the import profiler */
}  // namespace

void build_import_handler_cache(pvz2_elf_image_t *img) {
    g_hot_flags.pc_sample = pvz2_config()->pc_sample != 0;
    g_hot_flags.gl_strict = gl_strict_enabled();
    g_hot_flags.import_profile = import_profile_on();
    const ImportTable &table = import_table();
    g_import_handlers.assign(img->trampoline_capacity, nullptr);
    std::uint32_t resolved = 0;
    for (std::uint32_t i = 0; i < img->trampoline_count; ++i) {
        g_import_handlers[i] = table.find(img->trampoline_names[i]);
        if (g_import_handlers[i] != nullptr) ++resolved;
    }
    std::printf("pvz2: %u/%u imported symbols bound to a dependency module\n", resolved,
                img->trampoline_count);
}

void set_session_image(pvz2_elf_image_t *img, GuestRuntime *rt) {
    g_image = img;
    g_runtime = rt;
}

HeapLayout heap_layout_for(const pvz2_elf_image_t *img) {
    /* Kept as a floor purely so 1.6 lands on exactly the address it always
     * has: its image ends at 0x00EF9700, which rounds up to below this. */
    constexpr std::uint32_t kFloor = 0x01000000;
    constexpr std::uint32_t kGranularity = 0x00100000; /* 1MB */

    /* Past the LAST module, not the main image: dependencies (libc++_shared,
     * libNimble) are mapped after libPVZ2, so so_base + so_span would put the
     * heap on top of them. images_end is 0 only for an image that was never
     * loaded, in which case the old expression is still the right answer. */
    const std::uint32_t image_end =
        img->images_end != 0 ? img->images_end : img->so_base + img->so_span;
    std::uint32_t base = (image_end + kGranularity - 1) & ~(kGranularity - 1);
    if (base < kFloor) base = kFloor;

    if (base >= kThreadStackBase) {
        std::printf("pvz2: [runtime] image ends at 0x%08x, past the thread stacks at 0x%08x -- "
                    "no room for a guest heap\n", image_end, kThreadStackBase);
        return {base, 0};
    }

    HeapLayout layout{base, kThreadStackBase - base};
    std::printf("pvz2: [runtime] image 0x%08x..0x%08x, guest heap 0x%08x..0x%08x (%u MB)\n",
                static_cast<unsigned>(img->so_base), static_cast<unsigned>(image_end),
                static_cast<unsigned>(layout.base), static_cast<unsigned>(kThreadStackBase),
                static_cast<unsigned>(layout.size >> 20));
    return layout;
}

/* M0.8.66: runtime memory scanner for dynamic reverse engineering.
 * Scans guest memory for a 32-bit value and prints matching addresses.
 * Triggered by creating a file named "scan.request" in the working directory,
 * with the target value in "scan_value.txt" (hex or decimal). */
extern "C" void pvz2_mem_watch(std::uint32_t lo, std::uint32_t hi, std::uint32_t budget) {
    if (hi <= lo) {
        std::printf("pvz2: [watch] invalid range 0x%08x..0x%08x\n", lo, hi);
        std::fflush(stdout);
        return;
    }
    watch_arm(lo, hi, budget > 0 ? budget : 128);
    std::printf("pvz2: [watch] armed on 0x%08x..0x%08x (budget=%u)\n", lo, hi, budget > 0 ? budget : 128);
    std::fflush(stdout);
}

extern "C" void pvz2_mem_scan(std::uint32_t value) {
    auto *img = g_image;
    if (img == nullptr || img->mem == nullptr || img->mem_size == 0) {
        std::printf("pvz2: [scan] no guest image loaded\n");
        std::fflush(stdout);
        return;
    }
    std::printf("pvz2: [scan] searching guest memory for value 0x%08x (%u)\n", value, value);
    std::fflush(stdout);
    unsigned count = 0;
    const unsigned limit = 1000;
    for (std::uint64_t addr = 0; addr + 4 <= img->mem_size && count < limit; addr += 4) {
        std::uint32_t v = 0;
        std::memcpy(&v, &img->mem[addr], 4);
        if (v == value) {
            std::printf("pvz2: [scan] match at guest 0x%08x\n", static_cast<unsigned>(addr));
            ++count;
        }
    }
    std::printf("pvz2: [scan] %u match(es) found%s\n", count,
                count >= limit ? " (limit reached)" : "");
    std::fflush(stdout);
}



namespace {

/* How often one main-thread call may outlive the budget before it is halted: at
 * ~2 minutes each this is half an hour. */
constexpr int kMaxBudgetExtensions = 15;

/* PVZ2_TEST_TICK_BUDGET: a small budget, to test the extension without a slow disk. */
std::uint64_t tick_budget() {
    static const std::uint64_t budget = [] {
        const char *env = std::getenv("PVZ2_TEST_TICK_BUDGET");
        const std::uint64_t wanted = env != nullptr ? std::strtoull(env, nullptr, 10) : 0;
        return wanted != 0 ? wanted : kTickBudget;
    }();
    return budget;
}

}  // namespace

void Pvz2Env::begin_call() {
    ticks_used = 0;
    budget_end = tick_budget();
    budget_extensions = 0;
    import_calls = 0;
    jni_calls = 0;
    diagnostic_ctor_index = 0xFFFFFFFFu;
    halted_by_guest_return = false;
    exited_early = false;
    exit_retval = 0;
    should_halt = false;
    hot_lo = hot_hi = 0;
    hot_hits = 0;
    hot_seen_lrs.clear();
}

void Pvz2Env::note_watch(std::uint32_t vaddr, std::uint32_t size, std::uint64_t value) {
    if (g_watch_lo == g_watch_hi || g_watch_budget == 0) return;
    if (static_cast<std::uint64_t>(vaddr) + size <= g_watch_lo || vaddr >= g_watch_hi) return;
    --g_watch_budget;
    auto &regs = jit->Regs();
    std::lock_guard<std::mutex> lg(rt->log_lock);
    std::printf("pvz2: [watch] write%u 0x%08x = 0x%016llx  pc=0x%08x lr=0x%08x "
                "r0=0x%08x r1=0x%08x r4=0x%08x\n",
                size * 8, vaddr, static_cast<unsigned long long>(value),
                regs[15], regs[14], regs[0], regs[1], regs[4]);
    if (g_watch_budget == 0) {
        /* M0.8.45: budget spent -- give the pages back to the fast path. */
        std::printf("pvz2: [watch] budget spent -- pages returned to the direct page table\n");
        remap_watched_pages(img->mem);
    }
}

std::uint8_t Pvz2Env::MemoryRead8(std::uint32_t vaddr) {
    return in_bounds(vaddr, 1) ? img->mem[vaddr] : 0;
}
std::uint16_t Pvz2Env::MemoryRead16(std::uint32_t vaddr) {
    std::uint16_t v = 0;
    if (in_bounds(vaddr, 2)) std::memcpy(&v, &img->mem[vaddr], 2);
    return v;
}
std::uint32_t Pvz2Env::MemoryRead32(std::uint32_t vaddr) {
    std::uint32_t v = 0;
    if (in_bounds(vaddr, 4)) std::memcpy(&v, &img->mem[vaddr], 4);
    return v;
}
std::uint64_t Pvz2Env::MemoryRead64(std::uint32_t vaddr) {
    std::uint64_t v = 0;
    if (in_bounds(vaddr, 8)) std::memcpy(&v, &img->mem[vaddr], 8);
    return v;
}
void Pvz2Env::MemoryWrite8(std::uint32_t vaddr, std::uint8_t value) {
    note_watch(vaddr, 1, value);
    if (in_bounds(vaddr, 1)) img->mem[vaddr] = value;
}
void Pvz2Env::MemoryWrite16(std::uint32_t vaddr, std::uint16_t value) {
    note_watch(vaddr, 2, value);
    if (in_bounds(vaddr, 2)) std::memcpy(&img->mem[vaddr], &value, 2);
}
void Pvz2Env::MemoryWrite32(std::uint32_t vaddr, std::uint32_t value) {
    note_watch(vaddr, 4, value);
    if (in_bounds(vaddr, 4)) std::memcpy(&img->mem[vaddr], &value, 4);
}
void Pvz2Env::MemoryWrite64(std::uint32_t vaddr, std::uint64_t value) {
    note_watch(vaddr, 8, value);
    if (in_bounds(vaddr, 8)) std::memcpy(&img->mem[vaddr], &value, 8);
}

bool Pvz2Env::MemoryWriteExclusive8(std::uint32_t vaddr, std::uint8_t value, std::uint8_t) {
    MemoryWrite8(vaddr, value);
    return true;
}
bool Pvz2Env::MemoryWriteExclusive16(std::uint32_t vaddr, std::uint16_t value, std::uint16_t) {
    MemoryWrite16(vaddr, value);
    return true;
}
bool Pvz2Env::MemoryWriteExclusive32(std::uint32_t vaddr, std::uint32_t value, std::uint32_t) {
    MemoryWrite32(vaddr, value);
    return true;
}
bool Pvz2Env::MemoryWriteExclusive64(std::uint32_t vaddr, std::uint64_t value, std::uint64_t) {
    MemoryWrite64(vaddr, value);
    return true;
}

/* See the declaration for why this is worth answering. Translation-time only,
 * so the cost of computing it per call does not matter; correctness does, and
 * the range comes from the ELF program headers rather than a guessed constant. */
bool Pvz2Env::IsReadOnlyMemory(std::uint32_t vaddr) {
    if (img == nullptr) return false;
    /* One range per mapped module. A union across modules would be wrong -- the
     * gap between two modules is unmapped, and folding a load from it would turn
     * a wild read into a silent constant instead of a zero. */
    for (std::uint32_t i = 0; i < img->module_count; ++i) {
        const pvz2_elf_module_t &m = img->modules[i];
        if (m.text_size == 0) continue;
        const std::uint32_t lo = m.base + m.text_vaddr;
        if (vaddr >= lo && vaddr < lo + m.text_size) return true;
    }
    return false;
}

/* See the header for why this exists: without it, a call through a null
 * function pointer NOP-slides from address 0 into the "$halt" sentinel and is
 * reported as a clean return. */
std::optional<std::uint32_t> Pvz2Env::MemoryReadCode(std::uint32_t vaddr) {
    if (img != nullptr && vaddr < img->trampoline_base) return std::nullopt;
    return MemoryRead32(vaddr);
}

/* M0.8.56: host calls injected at a traced guest PC (see runtime/guest_trace.cpp).
 * The guest registers are read as IR values and packed two per U64 argument, so
 * the values are the ones live at that exact instruction (jit->Regs() is only
 * guaranteed to hold the block-entry state while a translated block runs).
 * Three calls per hook fill thread-local slots; the third one reads a bounded
 * window of guest memory and writes one event. */
namespace {
thread_local std::uint32_t t_trace_regs[8];

/* M0.8.57: text an argument register points to, if any. Tries, in order, a
 * C string, a libc++ std::string (short: byte0 = size<<1, data at +1; long:
 * size at +4, data pointer at +8) and an EASTL-style {begin, end} pair. Only
 * printable ASCII of 2..120 bytes is accepted, so a random pointer rarely
 * decodes. Reads are bounds-checked guest memory reads. */
bool read_printable(Pvz2Env *env, std::uint32_t addr, std::uint32_t len, char *out) {
    if (len < 2 || len > 120 || !env->in_bounds(addr, len)) return false;
    for (std::uint32_t i = 0; i < len; ++i) {
        const std::uint8_t c = env->MemoryRead8(addr + i);
        if (c < 0x20 || c > 0x7e || c == '"') return false;
        out[i] = static_cast<char>(c);
    }
    out[len] = '\0';
    return true;
}

bool guest_text(Pvz2Env *env, std::uint32_t addr, char *out) {
    if (addr < 0x1000 || !env->in_bounds(addr, 12)) return false;
    /* C string */
    std::uint32_t n = 0;
    while (n < 121 && env->in_bounds(addr + n, 1)) {
        const std::uint8_t c = env->MemoryRead8(addr + n);
        if (c == 0) break;
        if (c < 0x20 || c > 0x7e) {
            n = 0;
            break;
        }
        ++n;
    }
    if (n >= 3 && n <= 120 && read_printable(env, addr, n, out)) return true;
    /* libc++ std::string */
    const std::uint8_t b0 = env->MemoryRead8(addr);
    if ((b0 & 1u) == 0) {
        if (read_printable(env, addr + 1, b0 >> 1, out)) return true;
    } else {
        const std::uint32_t size = env->MemoryRead32(addr + 4);
        const std::uint32_t data = env->MemoryRead32(addr + 8);
        if (read_printable(env, data, size, out)) return true;
    }
    /* {begin, end} */
    const std::uint32_t begin = env->MemoryRead32(addr), end = env->MemoryRead32(addr + 4);
    if (end > begin && read_printable(env, begin, end - begin, out)) return true;
    return false;
}

/* M0.8.57: class name of a C++ object from the game's own RTTI (Itanium ABI):
 * object -> vtable; vtable[-1] -> type_info; type_info+4 -> mangled name such as
 * "12ZombieCamel". Leading length digits are dropped. Bounds-checked reads. */
bool guest_class_name(Pvz2Env *env, std::uint32_t obj, char *out) {
    if (obj < 0x1000 || !env->in_bounds(obj, 4)) return false;
    const std::uint32_t vt = env->MemoryRead32(obj);
    if (vt < 0x1004 || !env->in_bounds(vt - 4, 4)) return false;
    const std::uint32_t ti = env->MemoryRead32(vt - 4);
    if (ti < 0x1000 || !env->in_bounds(ti + 4, 4)) return false;
    std::uint32_t name = env->MemoryRead32(ti + 4);
    if (name < 0x1000 || !env->in_bounds(name, 2)) return false;
    while (env->in_bounds(name, 1)) {
        const std::uint8_t c = env->MemoryRead8(name);
        if (c < '0' || c > '9') break;
        ++name;
    }
    std::uint32_t n = 0;
    while (n < 100 && env->in_bounds(name + n, 1)) {
        const std::uint8_t c = env->MemoryRead8(name + n);
        if (c == 0) break;
        if (c < 0x20 || c > 0x7e || c == '"') return false;
        out[n++] = static_cast<char>(c);
    }
    out[n] = '\0';
    return n >= 2;
}

void pvz2_guest_trace_host(std::uint64_t env_ptr, std::uint64_t key, std::uint64_t packed) {
    auto *env = reinterpret_cast<Pvz2Env *>(env_ptr);
    if (env == nullptr || env->img == nullptr) return;
    const unsigned part = static_cast<unsigned>(key & 3u);
    const unsigned id = static_cast<unsigned>(key >> 2);
    t_trace_regs[part * 2] = static_cast<std::uint32_t>(packed);
    t_trace_regs[part * 2 + 1] = static_cast<std::uint32_t>(packed >> 32);
    if (part != 3) return;
    std::uint32_t r[7] = {t_trace_regs[0], t_trace_regs[1], t_trace_regs[2], t_trace_regs[3],
                          t_trace_regs[4], t_trace_regs[5], t_trace_regs[6]};
    const std::uint32_t lr = t_trace_regs[7];
    std::uint32_t m0[8] = {};
    std::uint32_t m4[8] = {};
    int n0 = 0, n4 = 0;
    for (int i = 0; i < 8; ++i) {
        const std::uint32_t a = r[0] + static_cast<std::uint32_t>(i) * 4u;
        if (a < r[0] || !env->in_bounds(a, 4)) break;
        m0[n0++] = env->MemoryRead32(a);
    }
    for (int i = 0; i < 8; ++i) {
        const std::uint32_t a = r[4] + static_cast<std::uint32_t>(i) * 4u;
        if (a < r[4] || !env->in_bounds(a, 4)) break;
        m4[n4++] = env->MemoryRead32(a);
    }
    char text_buf[5][124];
    const char *texts[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    for (int i = 0; i < 4; ++i)
        if (guest_text(env, r[i], text_buf[i])) texts[i] = text_buf[i];
    if (guest_class_name(env, r[0], text_buf[4])) texts[4] = text_buf[4];
    pvz2_guest_trace_event(id, static_cast<unsigned>(env->img->so_base), lr, r, 7, m0, n0, m4,
                           n4, texts);
}
void level_tools_host(std::uint64_t hook, std::uint64_t r0_r1) {
    pvz2_level_tools_on_hook(static_cast<int>(hook), static_cast<unsigned>(r0_r1),
                             static_cast<unsigned>(r0_r1 >> 32));
}
void extra_world_host(std::uint64_t hook, std::uint64_t sp_r8) {
    pvz2_extra_world_on_difficulty(static_cast<int>(hook), static_cast<unsigned>(sp_r8),
                                   static_cast<unsigned>(sp_r8 >> 32));
}
void extra_world_draw_host(std::uint64_t hook, std::uint64_t entry_graphics) {
    pvz2_extra_world_on_draw(static_cast<int>(hook), static_cast<unsigned>(entry_graphics),
                             static_cast<unsigned>(entry_graphics >> 32));
    pvz2_first_rules_on_draw(static_cast<int>(hook), static_cast<unsigned>(entry_graphics));
    pvz2_first_roof_on_draw(static_cast<int>(hook), static_cast<unsigned>(entry_graphics),
                            static_cast<unsigned>(entry_graphics >> 32));
    pvz2_first_boss_on_draw(static_cast<int>(hook), static_cast<unsigned>(entry_graphics),
                            static_cast<unsigned>(entry_graphics >> 32));
}
void first_rules_host(std::uint64_t hook, std::uint64_t value_sp) {
    pvz2_first_rules_on_hook(static_cast<int>(hook), static_cast<unsigned>(value_sp), static_cast<unsigned>(value_sp >> 32));
}
void infinite_world_host(std::uint64_t hook, std::uint64_t value_sp) {
    pvz2_infinite_world_on_hook(static_cast<int>(hook), static_cast<unsigned>(value_sp), static_cast<unsigned>(value_sp >> 32));
}
void first_food_host(std::uint64_t hook, std::uint64_t value_sp) {
    pvz2_first_food_on_hook(static_cast<int>(hook), static_cast<unsigned>(value_sp), static_cast<unsigned>(value_sp >> 32));
}
void first_roof_host(std::uint64_t point) {
    pvz2_first_roof_on_touch(static_cast<unsigned>(point));
}
void first_roof_light_host(std::uint64_t column) { pvz2_first_roof_on_light(static_cast<unsigned>(column)); }
void first_roof_strip_host(std::uint64_t pc_sp, std::uint64_t x_y, std::uint64_t width) {
    pvz2_first_roof_on_strip(static_cast<unsigned>(pc_sp), static_cast<unsigned>(x_y), static_cast<unsigned>(x_y >> 32),
                             static_cast<unsigned>(width), static_cast<unsigned>(pc_sp >> 32));
}
void minigames_host(std::uint64_t hook, std::uint64_t value) {
    pvz2_minigames_on_hook(static_cast<int>(hook), static_cast<unsigned>(value));
}
/* These two answer under the stack, like the others. */
void first_roof_answer(std::uint32_t sp, std::uint32_t answer) {
    const pvz2_elf_image_t *img = g_image;
    if (img != nullptr && sp >= 0x1004u && sp <= img->mem_size) std::memcpy(reinterpret_cast<std::uint8_t *>(img->mem) + sp - 4, &answer, 4);
}
void first_roof_fill_host(std::uint64_t lr_sp) {
    first_roof_answer(static_cast<std::uint32_t>(lr_sp >> 32), pvz2_first_roof_on_fill(static_cast<unsigned>(lr_sp)));
}
void mummy_cards_host(std::uint64_t module_camel, std::uint64_t type_types, std::uint64_t sp) {
    first_roof_answer(static_cast<std::uint32_t>(sp), pvz2_mummy_cards_dealt(static_cast<unsigned>(module_camel), static_cast<unsigned>(module_camel >> 32),
                                                                             static_cast<unsigned>(type_types), static_cast<unsigned>(type_types >> 32)));
}
void minigames_mode_host(std::uint64_t first_config, std::uint64_t sp) {
    first_roof_answer(static_cast<std::uint32_t>(sp), pvz2_minigames_mode(static_cast<unsigned>(first_config), static_cast<unsigned>(first_config >> 32)));
}
void first_roof_held_host(std::uint64_t x_y, std::uint64_t sp) {
    first_roof_answer(static_cast<std::uint32_t>(sp), static_cast<std::uint32_t>(pvz2_first_roof_held(static_cast<int>(static_cast<std::uint32_t>(x_y)),
                                                                                                        static_cast<int>(static_cast<std::uint32_t>(x_y >> 32)))));
}
void first_pool_host(std::uint64_t hook, std::uint64_t r0_r1, std::uint64_t r4) {
    pvz2_first_pool_on_hook(static_cast<int>(hook), static_cast<unsigned>(r0_r1),
                            static_cast<unsigned>(r0_r1 >> 32), static_cast<unsigned>(r4));
}
void first_names_host(std::uint64_t hook, std::uint64_t object_value, std::uint64_t sp) {
    pvz2_first_names_on_hook(static_cast<int>(hook), static_cast<unsigned>(object_value),
                             static_cast<unsigned>(object_value >> 32), static_cast<unsigned>(sp));
}
void first_mowers_host(std::uint64_t hook, std::uint64_t r0_r1) {
    pvz2_first_mowers_on_hook(static_cast<int>(hook), static_cast<unsigned>(r0_r1),
                              static_cast<unsigned>(r0_r1 >> 32));
}
void first_music_host(std::uint64_t hook, std::uint64_t sp_r0) {
    pvz2_first_music_on_hook(static_cast<int>(hook), static_cast<unsigned>(sp_r0),
                             static_cast<unsigned>(sp_r0 >> 32));
}
}  // namespace

bool Pvz2Env::PreCodeReadHook(bool is_thumb, std::uint32_t pc,
                              Dynarmic::A32::IREmitter &ir) {
    if (img != nullptr && !is_thumb) {
        using Dynarmic::A32::Reg;
        const int hook = pvz2_minigames_hook_at(pc - static_cast<std::uint32_t>(img->so_base));
        if (hook == 1 || hook == 2) {
            const auto value = ir.GetRegister(hook == 1 ? Reg::R4 : Reg::R1);
            ir.CallHostFunction(&minigames_host, ir.Imm64(static_cast<std::uint64_t>(hook)), ir.Pack2x32To1x64(value, ir.Imm32(0)));
        } else if (hook == 3) {
            const auto sp = ir.GetRegister(Reg::SP);
            ir.CallHostFunction(&minigames_mode_host, ir.Pack2x32To1x64(ir.GetRegister(Reg::R1), ir.GetRegister(Reg::R5)), ir.Pack2x32To1x64(sp, sp));
            ir.SetRegister(Reg::R1, ir.ReadMemory32(ir.Sub(sp, ir.Imm32(4)), Dynarmic::IR::AccType::NORMAL));
        }
    }
    if (img != nullptr && !is_thumb && pvz2_mummy_cards_hook_at(pc - static_cast<std::uint32_t>(img->so_base)) != 0) {
        using Dynarmic::A32::Reg;
        const auto sp = ir.GetRegister(Reg::SP);
        ir.CallHostFunction(&mummy_cards_host, ir.Pack2x32To1x64(ir.GetRegister(Reg::R8), ir.GetRegister(Reg::R9)),
                            ir.Pack2x32To1x64(ir.GetRegister(Reg::R4), ir.GetRegister(Reg::R5)), ir.Pack2x32To1x64(sp, sp));
        ir.SetRegister(Reg::R4, ir.ReadMemory32(ir.Sub(sp, ir.Imm32(4)), Dynarmic::IR::AccType::NORMAL));
    }
    if (img != nullptr && !is_thumb) {
        const int hook = pvz2_level_tools_hook_at(pc - static_cast<std::uint32_t>(img->so_base));
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            const Reg first = hook == PVZ2_LEVEL_HOOK_PLANTING ? Reg::R2 : hook == PVZ2_LEVEL_HOOK_FED ? Reg::R4 : Reg::R0;
            const auto second = ir.GetRegister(hook >= PVZ2_LEVEL_HOOK_WON ? Reg::SP : Reg::R1);
            ir.CallHostFunction(&level_tools_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(first), second));
            if (hook == PVZ2_LEVEL_HOOK_WON)
                ir.SetRegister(Reg::R0, ir.ReadMemory32(ir.Sub(second, ir.Imm32(4)), Dynarmic::IR::AccType::NORMAL));
        }
    }
    if (img != nullptr && !is_thumb) {
        const int hook = pvz2_extra_world_hook_at(pc - static_cast<std::uint32_t>(img->so_base));
        if (hook >= 3) {
            using Dynarmic::A32::Reg;
            ir.CallHostFunction(&extra_world_draw_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(hook == 5 ? Reg::R4 : Reg::R8), ir.GetRegister(Reg::R5)));
        } else if (hook != 0) {
            using Dynarmic::A32::Reg;
            ir.CallHostFunction(&extra_world_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::SP), ir.GetRegister(Reg::R8)));
        }
    }
    if (img != nullptr && !is_thumb) {
        using Dynarmic::A32::Reg;
        const int hook = pvz2_first_roof_hook_at(pc - static_cast<std::uint32_t>(img->so_base));
        const auto under = [&ir](std::uint32_t bytes) {
            return ir.ReadMemory32(ir.Sub(ir.GetRegister(Reg::SP), ir.Imm32(bytes)), Dynarmic::IR::AccType::NORMAL);
        };
        if (hook == 1) ir.CallHostFunction(&first_roof_host, ir.Pack2x32To1x64(ir.GetRegister(Reg::R4), ir.GetRegister(Reg::R4)));
        if (hook == 2) ir.CallHostFunction(&first_roof_light_host, ir.Pack2x32To1x64(ir.GetRegister(Reg::R2), ir.GetRegister(Reg::R3)));
        if (hook == 3) {
            ir.CallHostFunction(&first_roof_strip_host, ir.Pack2x32To1x64(ir.Imm32(pc), ir.GetRegister(Reg::SP)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::R1), ir.GetRegister(Reg::R2)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::R3), ir.GetRegister(Reg::R3)));
            ir.SetRegister(Reg::R0, ir.GetRegister(Reg::R4));
            ir.SetRegister(Reg::R1, under(12));
            ir.SetRegister(Reg::R2, under(8));
            ir.SetRegister(Reg::R3, under(4));
        }
        if (hook == 4) {
            ir.CallHostFunction(&first_roof_fill_host, ir.Pack2x32To1x64(ir.GetRegister(Reg::LR), ir.GetRegister(Reg::SP)));
            ir.SetRegister(Reg::LR, under(4));
        }
        if (hook == 5) {
            ir.CallHostFunction(&first_roof_held_host, ir.Pack2x32To1x64(ir.GetRegister(Reg::R2), ir.GetRegister(Reg::R5)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::SP), ir.GetRegister(Reg::SP)));
            ir.SetRegister(Reg::R5, under(4));
        }
    }
    if (img != nullptr && !is_thumb) {
        const int hook = pvz2_first_pool_hook_at(pc - static_cast<std::uint32_t>(img->so_base));
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            ir.CallHostFunction(&first_pool_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::R0), ir.GetRegister(Reg::R1)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::R4), ir.GetRegister(Reg::R4)));
        }
    }
    if (img != nullptr && !is_thumb) {
        int object = 0, out = 0;
        const int hook = pvz2_first_names_hook_at(pc - static_cast<std::uint32_t>(img->so_base), &object, &out);
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            const auto sp = ir.GetRegister(Reg::SP);
            ir.CallHostFunction(&first_names_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(static_cast<Reg>(object)), ir.GetRegister(static_cast<Reg>(out))),
                                ir.Pack2x32To1x64(sp, sp));
            ir.SetRegister(static_cast<Reg>(out), ir.ReadMemory32(ir.Sub(sp, ir.Imm32(4)), Dynarmic::IR::AccType::NORMAL));
        }
    }
    if (img != nullptr && !is_thumb) {              /* before the rules: it brings the player they ask about */
        int reg = 0, answers = 0;
        const int hook = pvz2_infinite_world_hook_at(pc - static_cast<std::uint32_t>(img->so_base), &reg, &answers);
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            const auto sp = ir.GetRegister(Reg::SP);
            ir.CallHostFunction(&infinite_world_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(static_cast<Reg>(reg)), sp));
            if (answers != 0)
                ir.SetRegister(static_cast<Reg>(reg), ir.ReadMemory32(ir.Sub(sp, ir.Imm32(4)), Dynarmic::IR::AccType::NORMAL));
        }
    }
    if (img != nullptr && !is_thumb) {
        int reg = 0, answers = 0;
        const int hook = pvz2_first_rules_hook_at(pc - static_cast<std::uint32_t>(img->so_base), &reg, &answers);
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            const auto sp = ir.GetRegister(Reg::SP);
            ir.CallHostFunction(&first_rules_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(static_cast<Reg>(reg)), sp));
            if (answers != 0)
                ir.SetRegister(static_cast<Reg>(reg), ir.ReadMemory32(ir.Sub(sp, ir.Imm32(4)), Dynarmic::IR::AccType::NORMAL));
        }
    }
    if (img != nullptr && !is_thumb) {
        int reg = 0, answers = 0;
        const int hook = pvz2_first_food_hook_at(pc - static_cast<std::uint32_t>(img->so_base), &reg, &answers);
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            const auto sp = ir.GetRegister(Reg::SP);
            ir.CallHostFunction(&first_food_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(static_cast<Reg>(reg)), sp));
            if (answers != 0)
                ir.SetRegister(static_cast<Reg>(reg), ir.ReadMemory32(ir.Sub(sp, ir.Imm32(4)), Dynarmic::IR::AccType::NORMAL));
        }
    }
    if (img != nullptr && !is_thumb) {
        const int hook = pvz2_first_mowers_hook_at(pc - static_cast<std::uint32_t>(img->so_base));
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            ir.CallHostFunction(&first_mowers_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::R0), ir.GetRegister(Reg::R1)));
        }
    }
    if (img != nullptr && !is_thumb) {
        const int hook = pvz2_first_music_hook_at(pc - static_cast<std::uint32_t>(img->so_base));
        if (hook != 0) {
            using Dynarmic::A32::Reg;
            ir.CallHostFunction(&first_music_host, ir.Imm64(static_cast<std::uint64_t>(hook)),
                                ir.Pack2x32To1x64(ir.GetRegister(Reg::SP), ir.GetRegister(Reg::R0)));
            if (hook != 3)
                ir.SetRegister(Reg::R0, ir.ReadMemory32(ir.Sub(ir.GetRegister(Reg::SP), ir.Imm32(4)),
                                                        Dynarmic::IR::AccType::NORMAL));
        }
    }
    if (img != nullptr && pvz2_guest_trace_enabled()) {
        const std::uint32_t va = pc - static_cast<std::uint32_t>(img->so_base);
        unsigned id = 0;
        if (pvz2_guest_trace_lookup(va, &id)) {
            using Dynarmic::A32::Reg;
            const Dynarmic::IR::U64 env = ir.Imm64(reinterpret_cast<std::uint64_t>(this));
            const std::uint64_t key = static_cast<std::uint64_t>(id) * 4u;
            const auto p0 = ir.Pack2x32To1x64(ir.GetRegister(Reg::R0), ir.GetRegister(Reg::R1));
            const auto p1 = ir.Pack2x32To1x64(ir.GetRegister(Reg::R2), ir.GetRegister(Reg::R3));
            const auto p2 = ir.Pack2x32To1x64(ir.GetRegister(Reg::R4), ir.GetRegister(Reg::R5));
            const auto p3 = ir.Pack2x32To1x64(ir.GetRegister(Reg::R6), ir.GetRegister(Reg::LR));
            ir.CallHostFunction(&pvz2_guest_trace_host, env, ir.Imm64(key + 0), p0);
            ir.CallHostFunction(&pvz2_guest_trace_host, env, ir.Imm64(key + 1), p1);
            ir.CallHostFunction(&pvz2_guest_trace_host, env, ir.Imm64(key + 2), p2);
            ir.CallHostFunction(&pvz2_guest_trace_host, env, ir.Imm64(key + 3), p3);
        }
    }
    return true;
}

void Pvz2Env::InterpreterFallback(std::uint32_t pc, size_t num_instructions) {
    {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: InterpreterFallback at pc=0x%08x (%zu instr) -- halting\n", pc,
                    num_instructions);
    }
    should_halt = true;
    jit->HaltExecution();
}

GuestCall Pvz2Env::make_guest_call() {
    GuestCall call;
    call.img = img;
    call.rt = rt;
    call.regs = jit->Regs().data();
    call.env = this;
    call.halt_fn = &Pvz2Env::hook_halt;
    call.note_blocked_fn = &Pvz2Env::hook_note_blocked;
    call.spawn_thread_fn = &Pvz2Env::hook_spawn_thread;
    call.join_thread_fn = &Pvz2Env::hook_join_thread;
    call.call_guest_fn = &Pvz2Env::hook_call_guest;
    return call;
}

/* A blocking sync primitive reports here that the thread is about to wait.
 *
 * The runaway tick budget (kTickBudget) exists to catch a guest loop that never
 * yields; for the MAIN thread it is bounded per top-level call by begin_call().
 * A spawned worker, though, runs one entry point for the whole session and never
 * calls begin_call, so its ticks_used only ever grows -- and Wwise's audio
 * threads legitimately execute billions of instructions over a few minutes, so
 * they hit the budget and got HALTED mid-session. That killed the thread that
 * posts the audio semaphores, and the game deadlocked (tid=1/tid=7 stuck in
 * sem_wait) -- the real cause behind "freezes after a long while".
 *
 * Blocking on a semaphore or condition is proof the thread is making progress,
 * not spinning, so reset its budget here. A genuine spinlock never blocks and
 * still trips the cap. Only spawned threads need it; the main thread keeps its
 * per-call accounting so the heartbeat's tick figures stay honest. */
void Pvz2Env::hook_note_blocked(void *env) {
    if (guest_tls::self_id == 1) return; /* main thread: begin_call owns its budget */
    static_cast<Pvz2Env *>(env)->ticks_used = 0;
}

void Pvz2Env::hook_halt(void *env, const char *why) {
    auto *self = static_cast<Pvz2Env *>(env);
    /* pthread_exit is the one halt that carries a value back to whoever joins
     * this thread, and the only one after which resuming at the return address
     * would be wrong. */
    if (std::strcmp(why, "pthread_exit") == 0) {
        self->exited_early = true;
        self->exit_retval = self->jit->Regs()[0];
    }
    self->should_halt = true;
    self->jit->HaltExecution();
}

std::uint32_t Pvz2Env::hook_spawn_thread(void *env, std::uint32_t start, std::uint32_t arg) {
    return spawn_guest_thread_impl(static_cast<Pvz2Env *>(env)->rt, start, arg);
}

std::uint32_t Pvz2Env::hook_join_thread(void *env, std::uint32_t id) {
    return join_guest_thread_impl(static_cast<Pvz2Env *>(env)->rt, id);
}

void Pvz2Env::return_to_caller() {
    auto &regs = jit->Regs();
    const std::uint32_t lr = regs[14];
    regs[15] = lr & ~1u;
    if ((lr & 1u) != 0) jit->SetCpsr(jit->Cpsr() | 0x20u); /* resume in Thumb */
}

/* M0.8.45 diagnostic: PVZ2_IMPORT_PROFILE=1 counts every import call and the
 * host time spent in it (inclusive of any guest callback it makes), per import.
 * dump_import_profile() prints the top entries and resets; run_guest_call()
 * calls it after any boot phase or frame that took >= 1 s. Worker threads
 * share the counters, so their imports appear in whichever window they ran. */
namespace {
constexpr std::uint32_t kImportProfileSlots = 4096;
struct ImportProfileSlot {
    std::atomic<std::uint64_t> calls{0};
    std::atomic<std::uint64_t> ns{0};
};
ImportProfileSlot g_import_profile[kImportProfileSlots];
/* Imports made by the window thread (guest_tls::self_id == 1) -- the one that
 * runs onDrawFrame -- so their cost can be set against the frame time. */
std::atomic<std::uint64_t> g_main_import_calls{0};
std::atomic<std::uint64_t> g_main_import_ticks{0};

/* M0.8.45: the profiler's clock. The TSC costs ~10 ns to read against ~25-30 ns
 * for steady_clock, and this runs twice per import (tens of thousands per
 * frame). Ticks are converted to ns at dump time from a calibration against
 * steady_clock taken over the whole run. */
std::uint64_t prof_ticks() {
#if defined(_MSC_VER) && defined(_M_X64)
    return __rdtsc();
#else
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}

struct ProfCalibration {
    std::uint64_t ticks0;
    std::chrono::steady_clock::time_point clock0;
};
const ProfCalibration &prof_calibration() {
    static const ProfCalibration c{prof_ticks(), std::chrono::steady_clock::now()};
    return c;
}

double prof_ns_per_tick() {
    const ProfCalibration &c = prof_calibration();
    const double ns = std::chrono::duration<double, std::nano>(
        std::chrono::steady_clock::now() - c.clock0).count();
    const double ticks = static_cast<double>(prof_ticks() - c.ticks0);
    return ticks > 0.0 && ns > 0.0 ? ns / ticks : 1.0;
}

bool import_profile_on() {
    static const bool on = std::getenv("PVZ2_IMPORT_PROFILE") != nullptr;
    return on;
}

void dump_import_profile(pvz2_elf_image_t *img, const char *label, double ms) {
    struct Row { std::uint32_t idx; std::uint64_t calls, ns; };
    std::vector<Row> rows;
    std::uint64_t total_calls = 0, total_ns = 0;
    for (std::uint32_t i = 0; i < kImportProfileSlots; ++i) {
        const std::uint64_t c = g_import_profile[i].calls.exchange(0, std::memory_order_relaxed);
        const std::uint64_t n = g_import_profile[i].ns.exchange(0, std::memory_order_relaxed);
        if (c == 0) continue;
        rows.push_back({i, c, n});
        total_calls += c;
        total_ns += n;
    }
    if (rows.empty()) return;
    /* The slots hold profiler ticks; convert them to ns for printing. */
    const double ns_per_tick = prof_ns_per_tick();
    for (Row &r : rows) r.ns = static_cast<std::uint64_t>(static_cast<double>(r.ns) * ns_per_tick);
    total_ns = static_cast<std::uint64_t>(static_cast<double>(total_ns) * ns_per_tick);
    const std::uint64_t main_calls = g_main_import_calls.exchange(0, std::memory_order_relaxed);
    const double main_ms =
        static_cast<double>(g_main_import_ticks.exchange(0, std::memory_order_relaxed)) *
        ns_per_tick / 1e6;
    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.ns > b.ns; });
    std::printf("pvz2: [import-profile] %s (%.1f ms): %llu import call(s), %.1f ms inside them "
                "(all threads); top by time:\n",
                label, ms, (unsigned long long)total_calls, total_ns / 1e6);
    const size_t shown = std::min<size_t>(rows.size(), 25);
    for (size_t k = 0; k < shown; ++k) {
        const Row &r = rows[k];
        const char *name = r.idx < img->trampoline_count ? img->trampoline_names[r.idx] : "<callback>";
        std::printf("pvz2: [import-profile]   %-32s %10llu call(s) %9.1f ms  %7.0f ns/call\n",
                    name, (unsigned long long)r.calls, r.ns / 1e6,
                    static_cast<double>(r.ns) / static_cast<double>(r.calls));
    }
    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.calls > b.calls; });
    std::printf("pvz2: [import-profile] window thread only: %llu import call(s), %.1f ms inside them\n",
                (unsigned long long)main_calls, main_ms);
    std::printf("pvz2: [import-profile] top by count:");
    for (size_t k = 0; k < std::min<size_t>(rows.size(), 10); ++k) {
        const Row &r = rows[k];
        const char *name = r.idx < img->trampoline_count ? img->trampoline_names[r.idx] : "<callback>";
        std::printf(" %s=%llu", name, (unsigned long long)r.calls);
    }
    std::printf("\n");
    std::fflush(stdout);
}
}  // namespace

void Pvz2Env::handle_import_call(std::uint32_t idx) {
    auto &regs = jit->Regs();
    const char *name = (idx < img->trampoline_count) ? img->trampoline_names[idx] : "<unknown>";
    ++import_calls;
    if (trace::enabled()) {
        if (import_calls == kTraceCallLimit) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            trace::set(false);
            std::printf("pvz2: reached the trace limit (%u calls in this guest call) -- tracing "
                        "off, execution continues\n", kTraceCallLimit);
            pvz2_event_log_printf("IMPORT", "trace_limit", "limit=%u", kTraceCallLimit);
            std::fflush(stdout);
        } else {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: import call #%u -> %s(r0=0x%08x, r1=0x%08x, r2=0x%08x, r3=0x%08x) "
                        "lr=0x%08x\n",
                        import_calls, name, regs[0], regs[1], regs[2], regs[3], regs[14]);
            pvz2_event_log_printf("IMPORT", name,
                                  "call=%u r0=0x%08x r1=0x%08x r2=0x%08x r3=0x%08x lr=0x%08x",
                                  import_calls, regs[0], regs[1], regs[2], regs[3], regs[14]);
        }
    }

    /* No import-call cap: import_calls is kept purely as a diagnostic counter.
     * A legitimate boot issues hundreds of millions of import calls (per-field
     * __aeabi_memset in ResourceManager::Init, the 65536-iteration font-metrics
     * sweep, etc.), and long-lived worker threads run indefinitely, so any fixed
     * ceiling here is a guaranteed false positive rather than a runaway guard. */

    if (ImportHandler fn = resolve_import(idx)) {
        const bool ctor_trace = g_hot_flags.pc_sample &&
                                guest_tls::self_id == 1 &&
                                diagnostic_ctor_index >= 1136u &&
                                diagnostic_ctor_index != 0xFFFFFFFFu;
        if (ctor_trace) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [CTOR IMPORT BEGIN] index=%u call=%u idx=%u name=%s "
                        "pc=0x%08x lr=0x%08x r0=0x%08x r1=0x%08x r2=0x%08x r3=0x%08x\n",
                        diagnostic_ctor_index, import_calls, idx, name, regs[15], regs[14],
                        regs[0], regs[1], regs[2], regs[3]);
            std::fflush(stdout);
        }
        GuestCall call = make_guest_call();
        if (g_hot_flags.import_profile && idx < kImportProfileSlots) {
            (void)prof_calibration();
            const std::uint64_t p0 = prof_ticks();
            fn(call);
            const std::uint64_t dt = prof_ticks() - p0;
            g_import_profile[idx].calls.fetch_add(1, std::memory_order_relaxed);
            g_import_profile[idx].ns.fetch_add(dt, std::memory_order_relaxed); /* ticks */
            if (guest_tls::self_id == 1) {
                g_main_import_calls.fetch_add(1, std::memory_order_relaxed);
                g_main_import_ticks.fetch_add(dt, std::memory_order_relaxed);
            }
        } else {
            fn(call);
        }
        if (ctor_trace) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [CTOR IMPORT END] index=%u call=%u idx=%u name=%s "
                        "returns=%s r0=0x%08x lr=0x%08x\n",
                        diagnostic_ctor_index, import_calls, idx, name,
                        call.returns ? "true" : "false", regs[0], regs[14]);
            std::fflush(stdout);
        }
        /* See gl_strict_enabled(): names the GL call that produced an error,
         * instead of letting it surface at the next draw. */
        if (g_hot_flags.gl_strict && name[0] == 'g' && name[1] == 'l') {
            gl_check_error_after(call, name);
        }
        /* A handler that terminates the thread (pthread_exit) or redirects it
         * (longjmp writes its target into lr) must not be followed by the
         * ordinary return-to-caller. */
        if (call.returns) return_to_caller();
        return;
    }

    /* Unknown imports must stop the guest immediately. Returning a guessed
     * zero value lets the game continue with invalid state and turns one missing
     * ABI function into a misleading crash much later in boot. */
    {
        static std::mutex seen_lock;
        static std::set<std::string> seen;
        bool first = false;
        {
            std::lock_guard<std::mutex> lk(seen_lock);
            first = seen.insert(name).second;
        }
        if (first) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [MISSING IMPORT] %s -- no A32 handler; stopping guest session (lr=0x%08x)\n",
                        name, regs[14]);
            std::fflush(stdout);
        }
    }
    should_halt = true;
    jit->HaltExecution();
}

void Pvz2Env::CallSVC(std::uint32_t swi) {
    if (swi == 0) {
        if (verbose_boot()) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: guest function returned to host (halt sentinel)\n");
        }
        halted_by_guest_return = true;
        should_halt = true;
        jit->HaltExecution();
        return;
    }

    /* JNI and JavaVM slots belong to the DEX layer (src/dex/), which owns the
     * fake JNIEnv it installed at startup. */
    if (dex::owns_svc(swi)) {
        ++jni_calls;
        const bool ctor_trace = g_hot_flags.pc_sample &&
                                guest_tls::self_id == 1 &&
                                diagnostic_ctor_index >= 1136u &&
                                diagnostic_ctor_index != 0xFFFFFFFFu;
        if (ctor_trace) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [CTOR JNI BEGIN] index=%u call=%u slot=%u "
                        "pc=0x%08x lr=0x%08x r0=0x%08x r1=0x%08x r2=0x%08x r3=0x%08x\n",
                        diagnostic_ctor_index, jni_calls, swi,
                        static_cast<unsigned>(jit->Regs()[15]),
                        static_cast<unsigned>(jit->Regs()[14]),
                        static_cast<unsigned>(jit->Regs()[0]),
                        static_cast<unsigned>(jit->Regs()[1]),
                        static_cast<unsigned>(jit->Regs()[2]),
                        static_cast<unsigned>(jit->Regs()[3]));
            std::fflush(stdout);
        }
        GuestCall call = make_guest_call();
        dex::dispatch_svc(call, swi);
        if (ctor_trace) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [CTOR JNI END] index=%u call=%u slot=%u returns=%s "
                        "r0=0x%08x lr=0x%08x\n",
                        diagnostic_ctor_index, jni_calls, swi,
                        call.returns ? "true" : "false",
                        static_cast<unsigned>(jit->Regs()[0]),
                        static_cast<unsigned>(jit->Regs()[14]));
            std::fflush(stdout);
        }
        if (call.returns) return_to_caller();
        return;
    }

    handle_import_call(swi);
}

void Pvz2Env::ExceptionRaised(std::uint32_t pc, Dynarmic::A32::Exception exception) {
    auto &regs = jit->Regs();

    /* M0.8.30 -- state read AT the patched instruction, not after a fault.
     * The only way to get Exception::Breakpoint here is the single ARM BKPT #0
     * that elf32_loader.c writes when PVZ2_BKPT names an ELF VA, so `pc` is a
     * site we asked for and not guest misbehaviour. The run stops: nothing is
     * emulated, no register is written, and no instruction is skipped. */
    if (exception == Dynarmic::A32::Exception::Breakpoint) {
        const auto peek = [&](std::uint32_t address, std::uint32_t *value) -> bool {
            if (img == nullptr || img->mem == nullptr || address == 0 ||
                (std::uint64_t)address + 4 > img->mem_size)
                return false;
            *value = (std::uint32_t)img->mem[address] |
                     ((std::uint32_t)img->mem[address + 1] << 8) |
                     ((std::uint32_t)img->mem[address + 2] << 16) |
                     ((std::uint32_t)img->mem[address + 3] << 24);
            return true;
        };
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: [BKPT] stopped at pc=0x%08x r15=0x%08x lr=0x%08x sp=0x%08x\n",
                    static_cast<unsigned>(pc), static_cast<unsigned>(regs[15]),
                    static_cast<unsigned>(regs[14]), static_cast<unsigned>(regs[13]));
        std::printf("pvz2: [BKPT] r0=0x%08x r1=0x%08x r2=0x%08x r3=0x%08x "
                    "r4=0x%08x r5=0x%08x r6=0x%08x r7=0x%08x\n",
                    static_cast<unsigned>(regs[0]), static_cast<unsigned>(regs[1]),
                    static_cast<unsigned>(regs[2]), static_cast<unsigned>(regs[3]),
                    static_cast<unsigned>(regs[4]), static_cast<unsigned>(regs[5]),
                    static_cast<unsigned>(regs[6]), static_cast<unsigned>(regs[7]));
        std::printf("pvz2: [BKPT] r8=0x%08x r9=0x%08x r10=0x%08x r11=0x%08x ip=0x%08x\n",
                    static_cast<unsigned>(regs[8]), static_cast<unsigned>(regs[9]),
                    static_cast<unsigned>(regs[10]), static_cast<unsigned>(regs[11]),
                    static_cast<unsigned>(regs[12]));
        /* The three reads the resolved call site performs, in the same order:
         *   ldr r0,[r7] ; ldr r1,[r0,#0x34] ; mov r0,r7 ; blx r1
         * Printing them from the object's own memory is what names the vtable
         * and slot the null came from. */
        std::uint32_t value = 0;
        if (peek(static_cast<std::uint32_t>(regs[7]), &value))
            std::printf("pvz2: [BKPT] [r7]=0x%08x (vptr)\n", static_cast<unsigned>(value));
        else
            std::printf("pvz2: [BKPT] [r7] unreadable (r7=0x%08x)\n",
                        static_cast<unsigned>(regs[7]));
        const std::uint32_t base = static_cast<std::uint32_t>(regs[7]);
        if (peek(base, &value) && peek(value + 0x34, &value))
            std::printf("pvz2: [BKPT] [[r7]+0x34]=0x%08x (call target)\n",
                        static_cast<unsigned>(value));
        else
            std::printf("pvz2: [BKPT] [[r7]+0x34] unreadable\n");
        if (peek(static_cast<std::uint32_t>(regs[2]), &value))
            std::printf("pvz2: [BKPT] [r2]=0x%08x\n", static_cast<unsigned>(value));
        /* M0.8.42: optional read-only dump of guest memory at the stop.
         * PVZ2_BKPT_DUMP=<elf_va_hex>:<bytes_hex>, e.g. 2a9a4e8:40. */
        if (const char *dump = std::getenv("PVZ2_BKPT_DUMP")) {
            char *end = nullptr;
            const unsigned long va = std::strtoul(dump, &end, 16);
            const unsigned long len = (end != nullptr && *end == ':') ? std::strtoul(end + 1, nullptr, 16) : 0x40ul;
            const std::uint32_t base = static_cast<std::uint32_t>(img->so_base + va);
            for (unsigned long off = 0; off < len; off += 16) {
                std::printf("pvz2: [BKPT] dump ELF 0x%08lx:", va + off);
                for (unsigned long k = 0; k < 16 && off + k < len; k += 4) {
                    if (peek(base + static_cast<std::uint32_t>(off + k), &value))
                        std::printf(" %08x", static_cast<unsigned>(value));
                    else
                        std::printf(" ????????");
                }
                std::printf("\n");
            }
        }
        /* M0.8.44: register-relative dumps, comma separated:
         * PVZ2_BKPT_DUMP_REG=r4+e0:20,sp+0:30   (register + hex offset : hex bytes).
         * Registers r0..r12, sp, lr. Read-only, like the dump above. */
        if (const char *spec = std::getenv("PVZ2_BKPT_DUMP_REG")) {
            while (*spec != '\0') {
                int reg = -1;
                if (spec[0] == 's' && spec[1] == 'p') { reg = 13; spec += 2; }
                else if (spec[0] == 'l' && spec[1] == 'r') { reg = 14; spec += 2; }
                else if (spec[0] == 'r') { reg = static_cast<int>(std::strtol(spec + 1, const_cast<char **>(&spec), 10)); }
                if (reg < 0 || reg > 14 || *spec != '+') break;
                char *end = nullptr;
                const unsigned long off0 = std::strtoul(spec + 1, &end, 16);
                unsigned long len = 0x20ul;
                if (end != nullptr && *end == ':') len = std::strtoul(end + 1, &end, 16);
                const std::uint32_t base = static_cast<std::uint32_t>(regs[reg]) + static_cast<std::uint32_t>(off0);
                for (unsigned long off = 0; off < len; off += 16) {
                    std::printf("pvz2: [BKPT] dump r%d+0x%lx (0x%08x):", reg, off0 + off,
                                static_cast<unsigned>(base + off));
                    for (unsigned long k = 0; k < 16 && off + k < len; k += 4) {
                        if (peek(base + static_cast<std::uint32_t>(off + k), &value))
                            std::printf(" %08x", static_cast<unsigned>(value));
                        else
                            std::printf(" ????????");
                    }
                    std::printf("\n");
                }
                if (end == nullptr || *end != ',') break;
                spec = end + 1;
            }
        }
        std::fflush(stdout);
        should_halt = true;
        jit->HaltExecution();
        return;
    }

    {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        /* NoExecuteFault below the trampoline table is MemoryReadCode refusing
         * the null page, and it has exactly one cause worth naming: the guest
         * branched through a function pointer that was never filled in --
         * almost always a vtable slot on an object that is still zeroed, or an
         * object that was never constructed at all. LR is the call site, so it
         * names the caller directly; pc is null plus whatever field offset the
         * dispatch added, which identifies the slot. */
        if (exception == Dynarmic::A32::Exception::NoExecuteFault && img != nullptr &&
            pc < img->trampoline_base) {
            /* One line per distinct call site. A dead vtable slot is almost
             * always reached from onDrawFrame, so without this the first
             * occurrence -- the one during boot that explains the rest -- is
             * pushed out of the console by thousands of identical frames. */
            static std::set<std::uint64_t> seen;
            if (seen.insert(((std::uint64_t)pc << 32) | regs[14]).second) {
                std::printf("pvz2: [NULL CALL] guest branched to 0x%08x, lr=0x%08x "
                            "(libPVZ2 offset 0x%x) -- uninitialised function pointer. "
                            "Registers: r0=0x%08x r1=0x%08x r2=0x%08x r3=0x%08x "
                            "r4=0x%08x r5=0x%08x r6=0x%08x r7=0x%08x "
                            "r8=0x%08x r9=0x%08x r10=0x%08x r11=0x%08x "
                            "ip=0x%08x sp=0x%08x\n",
                            static_cast<unsigned>(pc), static_cast<unsigned>(regs[14]),
                            static_cast<unsigned>(regs[14] >= img->so_base
                                                      ? regs[14] - img->so_base
                                                      : regs[14]),
                            static_cast<unsigned>(regs[0]), static_cast<unsigned>(regs[1]),
                            static_cast<unsigned>(regs[2]), static_cast<unsigned>(regs[3]),
                            static_cast<unsigned>(regs[4]), static_cast<unsigned>(regs[5]),
                            static_cast<unsigned>(regs[6]), static_cast<unsigned>(regs[7]),
                            static_cast<unsigned>(regs[8]), static_cast<unsigned>(regs[9]),
                            static_cast<unsigned>(regs[10]), static_cast<unsigned>(regs[11]),
                            static_cast<unsigned>(regs[12]), static_cast<unsigned>(regs[13]));

                /* Dump only bounded guest-memory windows. This is read-only
                 * diagnostic instrumentation: it must never change registers,
                 * object fields, the JIT exit reason, or callback behaviour. */
                const auto dump_region = [&](const char *tag, std::uint32_t address,
                                             std::uint32_t byte_count) {
                    const std::uint64_t end = (std::uint64_t)address + byte_count;
                    if (address == 0 || img->mem == nullptr || end > img->mem_size) {
                        std::printf("pvz2: [NULL MEM] %s @0x%08x unavailable (size=0x%x)\n",
                                    tag, static_cast<unsigned>(address),
                                    static_cast<unsigned>(byte_count));
                        return;
                    }
                    for (std::uint32_t offset = 0; offset < byte_count; offset += 16) {
                        char ascii[17] = {};
                        std::printf("pvz2: [NULL MEM] %s +0x%03x @0x%08x:",
                                    tag, static_cast<unsigned>(offset),
                                    static_cast<unsigned>(address + offset));
                        for (std::uint32_t i = 0; i < 16 && offset + i < byte_count; ++i) {
                            const std::uint8_t value = img->mem[address + offset + i];
                            std::printf(" %02x", static_cast<unsigned>(value));
                            ascii[i] = (value >= 32 && value <= 126) ? (char)value : '.';
                        }
                        std::printf("  |%s|\n", ascii);
                    }
                };

                dump_region("stack", static_cast<std::uint32_t>(regs[13]), 0x100);
                for (std::uint32_t index = 0; index <= 12; ++index) {
                    const std::uint32_t address = static_cast<std::uint32_t>(regs[index]);
                    /* 0x100, not 0x40: the object the engine was about to call
                     * through holds two std::strings back to back (its class and
                     * its method name). At 0x40 the class name was cut off after
                     * "com/popcap/S", which is not enough to name the missing Java
                     * method -- and naming it is the whole point of this dump. */
                    if (address >= 0x1000 && (std::uint64_t)address + 0x100 <= img->mem_size)
                        dump_region(("r" + std::to_string(index)).c_str(), address, 0x100);
                }
                std::fflush(stdout);
            }
        } else {
            std::printf("pvz2: exception %d raised at pc=0x%08x lr=0x%08x r0=0x%08x r1=0x%08x "
                        "r2=0x%08x r3=0x%08x -- halting\n",
                        static_cast<int>(exception), pc,
                        static_cast<unsigned>(regs[14]), static_cast<unsigned>(regs[0]),
                        static_cast<unsigned>(regs[1]), static_cast<unsigned>(regs[2]),
                        static_cast<unsigned>(regs[3]));
        }
    }
    should_halt = true;
    jit->HaltExecution();
}

void Pvz2Env::AddTicks(std::uint64_t ticks) {
    ticks_used += ticks;
    if (ticks_used < budget_end) return;

    /* The budget is a runaway-loop guard for the WINDOW thread only. If the main
     * thread spins without yielding, the window stops pumping and the app hangs,
     * so halting it is the right call. A spawned worker crossing the budget is a
     * different story: Wwise's audio threads legitimately run billions of
     * instructions over minutes, and halting one kills whatever it feeds (the
     * audio semaphores) -- which is the real cause behind "audio dies / the game
     * freezes after ~5 minutes". note_blocked already rescues a worker that
     * blocks on a primitive; this is the backstop for one that computes straight
     * through without blocking. So a worker is never halted here: its budget is
     * reset (rearming the guard) and it keeps running. A true worker spinlock
     * then merely pins a core instead of deadlocking the game -- the lesser evil,
     * and far rarer than this false positive was. */
    if (guest_tls::self_id != 1) {
        static std::atomic<bool> warned{false};
        if (!warned.exchange(true)) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [thread %u] crossed the %llu-tick mark -- long-lived worker, "
                        "budget not enforced (normal for audio/streaming threads)\n",
                        guest_tls::self_id, (unsigned long long)kTickBudget);
        }
        ticks_used = 0;
        return;
    }

    /* While it loads, the game's main thread polls the thread that reads the
     * .obb. On a slow or busy disk that takes minutes, the polling alone spends
     * the budget, and halting it left a black screen for good (8.8.1,
     * 2026-12-22: 118 million import calls in 120 s). A halted call never leaves
     * a working game, so each budget only notes where the thread is, and the
     * call goes on until the extensions run out. */
    const bool halt = budget_extensions >= kMaxBudgetExtensions;
    {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        if (halt) {
            std::printf("pvz2: tick budget exhausted (%llu), halting\n", (unsigned long long)ticks_used);
        } else {
            std::printf("pvz2: [budget] main thread busy for %llu ticks -- a slow load or a runaway loop; "
                        "going on (%d/%d)\n",
                        (unsigned long long)ticks_used, budget_extensions + 1, kMaxBudgetExtensions);
        }
        /* Where the main thread was spinning: PC/LR/SP plus the first
         * return-address-looking words on its stack, to locate a runaway loop
         * or recursion in game code with a disassembler. */
        const auto &r = jit->Regs();
        std::printf("pvz2: [halt] pc=0x%08x lr=0x%08x sp=0x%08x r0=0x%08x r1=0x%08x\n", r[15],
                    r[14], r[13], r[0], r[1]);
        std::printf("pvz2: [halt] stack code words:");
        int shown = 0;
        for (std::uint32_t a = r[13]; a < r[13] + 4096 && shown < 24; a += 4) {
            const std::uint32_t w = MemoryRead32(a);
            if (w >= 0x00100000u && w < 0x02a00000u && (w & 1u) == 0) {
                std::printf(" %08x", w);
                ++shown;
            }
        }
        std::printf("\n");
    }
    if (!halt) {
        ++budget_extensions;
        budget_end = ticks_used + tick_budget();
        return;
    }
    should_halt = true;
    jit->HaltExecution();
}

std::uint64_t Pvz2Env::GetTicksRemaining() {
    /* Only the main thread is bounded by the budget (see AddTicks); a worker
     * always gets a full slice, and its ticks_used is reset before it could ever
     * reach kTickBudget, so it never falls into the "return 0" that would stop
     * it dead. */
    if (pvz2_config()->pc_sample) {
        static thread_local std::uint64_t tick_samples = 0;
        ++tick_samples;
        const bool main_thread = guest_tls::self_id == 1;
        const std::uint64_t cadence = main_thread ? 1024u : 256u;
        if (tick_samples <= 16 || (tick_samples % cadence) == 0) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [%s-tick] tid=%u sample=%llu ticks=%llu pc=0x%08x "
                        "lr=0x%08x r0=0x%08x r1=0x%08x sp=0x%08x\n",
                        main_thread ? "main" : "worker", guest_tls::self_id,
                        (unsigned long long)tick_samples, (unsigned long long)ticks_used,
                        jit->Regs()[15], jit->Regs()[14], jit->Regs()[0], jit->Regs()[1],
                        jit->Regs()[13]);
            std::fflush(stdout);
        }
    }
    std::uint64_t remaining = kPcSampleSlice;
    if (guest_tls::self_id == 1) {
        if (ticks_used >= budget_end) return 0;
        remaining = budget_end - ticks_used;
    }
    if (std::uint32_t slice = g_slice_override.load(std::memory_order_relaxed)) {
        return std::min<std::uint64_t>(remaining, slice);
    }
    if (hot_lo != hot_hi && hot_hits < kHotHitCap) {
        std::uint32_t pc = jit->Regs()[15];
        if (pc >= hot_lo && pc < hot_hi) return std::min<std::uint64_t>(remaining, 16);
    }
    return std::min<std::uint64_t>(remaining, kPcSampleSlice);
}

/* --- contexts and call setup ------------------------------------------------ */

GuestThreadCtx::GuestThreadCtx(pvz2_elf_image_t *img, GuestRuntime *rt, size_t processor_id,
                               bool count_cycles)
    : jit(make_arm_user_config(rt, &env, processor_id, count_cycles)) {
    env.img = img;
    env.rt = rt;
    env.jit = &jit;
}

GuestThreadCtx &main_ctx(pvz2_elf_image_t *img, GuestRuntime *rt) {
    if (!g_main_ctx) g_main_ctx = std::make_unique<GuestThreadCtx>(img, rt, 0);
    g_main_ctx->env.begin_call();
    return *g_main_ctx;
}

void release_main_ctx() {
    g_main_ctx.reset();
    release_main_ctx64();
}

void apply_call_setup(Dynarmic::A32::Jit &jit, Pvz2Env &env, pvz2_elf_image_t *img,
                      const GuestCallSetup &setup) {
    env.hot_lo = setup.hot_lo;
    env.hot_hi = setup.hot_hi;
    for (size_t i = 0; i < setup.stack_args.size(); ++i) {
        std::uint32_t val = setup.stack_args[i];
        std::memcpy(&img->mem[setup.sp + (std::uint32_t)i * 4], &val, 4);
    }
    auto &regs = jit.Regs();
    regs[0] = setup.r0;
    regs[1] = setup.r1;
    regs[2] = setup.r2;
    regs[3] = setup.r3;
    regs[13] = setup.sp;
    regs[14] = setup.lr;

    /* ARM/Thumb interworking, which every entry into guest code has to honour.
     *
     * A function POINTER carries the instruction set in its low bit: odd means
     * Thumb, and the real entry address is the value with that bit cleared.
     * Forcing ARM mode here regardless -- which is what this did -- makes the
     * JIT decode Thumb halfwords as 32-bit ARM words. That garbage decodes into
     * arbitrary instructions, and the process dies inside dynarmic's translator
     * on `assertion failed: reg != A32::Reg::PC` (a32_ir_emitter.cpp) when one
     * of them happens to name r15 as a destination -- a message that says
     * nothing about the actual cause.
     *
     * 1.6 hid this completely: every one of its 619 .init_array entries is ARM.
     * 4.5.2 has exactly ONE Thumb entry out of 1030, at index 1006, so it ran
     * 1005 constructors and then aborted. It applies to every entry point, not
     * just constructors -- a Thumb qsort comparator or OpenSL callback would
     * have failed the same way.
     *
     * Interworking WITHIN guest code needs nothing from us: BX/BLX carry the
     * bit themselves and dynarmic already tracks the T flag across them. */
    std::uint32_t entry_pc = setup.entry_pc;
    std::uint32_t cpsr = setup.cpsr;
    constexpr std::uint32_t kCpsrThumbBit = 0x20;
    if ((entry_pc & 1u) != 0) {
        entry_pc &= ~1u;
        cpsr |= kCpsrThumbBit;
    } else {
        cpsr &= ~kCpsrThumbBit;
    }
    regs[15] = entry_pc;
    jit.SetCpsr(cpsr);
}

void run_nested(Dynarmic::A32::Jit &jit, Pvz2Env &env) {
    WindowRegsScope regs_scope(jit); /* M0.8.46: guest PC for the profiler */
    const bool sample = pvz2_config()->pc_sample;
    std::uint64_t slices = 0;
    while (!env.should_halt) {
        jit.Run();
        ++slices;
        /* Diagnostic mode only: spawned workers and nested callbacks normally
         * run without cycle counting, so Run() never yields a PC to the host.
         * When pc_sample is enabled their Jits are constructed with counting
         * enabled and the session's small slice override makes this log useful
         * for locating a worker that spins or waits during native startup. */
        /* In the final constructor chain, nested once/callback routines can
         * execute almost all their work inside a single large JIT block. The
         * hot range is narrowed to 16 guest ticks by GetTicksRemaining(); keep
         * enough early samples to see whether the callback returns or loops. */
        if (sample && (slices <= 256 || (slices % 256) == 0)) {
            std::lock_guard<std::mutex> lg(env.rt->log_lock);
            std::printf("pvz2: [nested-pc] tid=%u slice=%llu ticks=%llu pc=0x%08x "
                        "lr=0x%08x r0=0x%08x r1=0x%08x sp=0x%08x\n",
                        guest_tls::self_id, (unsigned long long)slices,
                        (unsigned long long)env.ticks_used, jit.Regs()[15],
                        jit.Regs()[14], jit.Regs()[0], jit.Regs()[1], jit.Regs()[13]);
            std::fflush(stdout);
        }
    }
}

Dynarmic::HaltReason run_jit_sliced(Dynarmic::A32::Jit &jit, Pvz2Env &env) {
    WindowRegsScope regs_scope(jit); /* M0.8.46: guest PC for the profiler */
    Dynarmic::HaltReason hr{};
    for (;;) {
        hr = jit.Run();
        /* guest_tls::self_id is 1 on the thread driving the synchronous
         * top-level calls and 2+ inside spawned guest threads, so this keeps
         * the pump on the window's own thread. The callback rate-limits itself. */
        if (guest_tls::self_id == 1) {
            if (pvz2_host_pump_fn pump = g_host_pump.load(std::memory_order_relaxed)) pump();
        }
        if (env.should_halt) break; /* covers every real stop condition */
        if (!pvz2_config()->pc_sample) continue;
        std::uint32_t pc = jit.Regs()[15];
        if (env.hot_lo != env.hot_hi && pc >= env.hot_lo && pc < env.hot_hi) {
            env.hot_hits++;
            bool new_lr = env.hot_seen_lrs.insert(jit.Regs()[14]).second;
            if (env.hot_hits <= 40 || new_lr) {
                std::lock_guard<std::mutex> lg(env.rt->log_lock);
                std::printf("pvz2: [HOT #%u%s] tid=%u pc=0x%08x lr=0x%08x r0=0x%08x r1=0x%08x "
                            "r4=0x%08x sp=0x%08x\n",
                            env.hot_hits, new_lr ? " NEW-LR" : "", guest_tls::self_id, pc,
                            jit.Regs()[14], jit.Regs()[0], jit.Regs()[1], jit.Regs()[4],
                            jit.Regs()[13]);
                std::fflush(stdout);
            } else if (env.hot_hits == env.kHotHitCap) {
                std::lock_guard<std::mutex> lg(env.rt->log_lock);
                std::printf("pvz2: [HOT] cap reached (%u hits, %zu distinct LRs) -- reverting to "
                            "coarse sampling\n", env.hot_hits, env.hot_seen_lrs.size());
                std::fflush(stdout);
            }
            continue;
        }
        {
            std::lock_guard<std::mutex> lg(env.rt->log_lock);
            std::printf("pvz2: [pc-sample] tid=%u ticks=%llu pc=0x%08x lr=0x%08x sp=0x%08x\n",
                        guest_tls::self_id, (unsigned long long)env.ticks_used, jit.Regs()[15],
                        jit.Regs()[14], jit.Regs()[13]);
            std::fflush(stdout);
        }
    }
    return hr;
}

/* --- nested calls and threads ----------------------------------------------- */

std::uint32_t Pvz2Env::hook_call_guest(void *env, std::uint32_t fn, const std::uint32_t *args,
                                       int nargs) {
    auto *outer = static_cast<Pvz2Env *>(env);
    GuestRuntime *rt = outer->rt;
    if (fn == 0) return 0;

    /*
     * Guest callbacks can themselves invoke guest callbacks (for example,
     * pthread_once -> initialiser -> another pthread_once). ARM stacks grow
     * down. Giving every nested Jit the same SP lets the child overwrite the
     * paused parent's saved FP/LR and locals. Reserve one independent 128 KiB
     * stack slice per nesting level.
     */
    constexpr std::uint32_t kNestedStackSize = 128 * 1024;
    constexpr std::uint32_t kNestedStackDepth = 8;
    constexpr std::uint32_t kNestedStackTotal = kNestedStackSize * kNestedStackDepth;
    static thread_local GuestRuntime *nested_stack_owner = nullptr;
    static thread_local std::uint32_t nested_stack_top = 0;
    /* M0.8.45: one reusable Jit PER NESTING LEVEL. Level 0 always had one;
     * deeper levels used to build a throwaway Jit for every single callback,
     * which costs a fresh code cache plus re-translating everything the
     * callback runs. OpenSSL's initialisation (constructor [1196], via
     * pthread_once and friends) makes ~1200 such calls: 17 s of the boot.
     * A Jit is only ever mid-Run() at its own level, and a callback it makes
     * goes one level deeper, so a per-level Jit is never re-entered. */
    static thread_local std::unique_ptr<GuestThreadCtx> nested_ctxs[kNestedStackDepth];
    static thread_local GuestRuntime *nested_ctx_owner = nullptr;
    static thread_local int nested_depth = 0;

    if (nested_stack_owner != rt) {
        nested_stack_owner = rt;
        nested_stack_top = 0;
    }
    if (nested_stack_top == 0) {
        std::uint32_t base = rt->heap.alloc(kNestedStackTotal);
        if (base == 0) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [call-guest] no room for %u KiB of nested callback stacks -- "
                        "callback 0x%08x skipped\n",
                        kNestedStackTotal / 1024, fn);
            return 0;
        }
        nested_stack_top = (base + kNestedStackTotal) & ~7u;
    }
    if (nested_depth < 0 || static_cast<std::uint32_t>(nested_depth) >= kNestedStackDepth) {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: [call-guest] nested callback depth %d exceeds the %u-level "
                    "stack reservation -- callback 0x%08x refused\n",
                    nested_depth, kNestedStackDepth, fn);
        return 0;
    }
    if (nested_ctx_owner != rt) {
        for (auto &c : nested_ctxs) c.reset();
        nested_ctx_owner = rt;
    }

    GuestCallSetup setup;
    if (nargs > 0) setup.r0 = args[0];
    if (nargs > 1) setup.r1 = args[1];
    if (nargs > 2) setup.r2 = args[2];
    if (nargs > 3) setup.r3 = args[3];
    for (int i = 4; i < nargs; ++i) setup.stack_args.push_back(args[i]);
    setup.sp = nested_stack_top - static_cast<std::uint32_t>(nested_depth) * kNestedStackSize;
    setup.lr = outer->img->trampoline_base; /* LR -> the "$halt" sentinel */
    setup.entry_pc = fn;

    /* A qsort comparator is called once per comparison, and building a Jit per
     * call meant reserving a 128MB code cache and re-translating the comparator
     * every single time. One reusable nested Jit per guest thread translates it
     * once. A callback that itself makes another guest callback would re-enter
     * this Jit while it is mid-Run(), so that (rare) case still gets a
     * throwaway one. */
    {
        std::unique_ptr<GuestThreadCtx> &nested_ctx = nested_ctxs[nested_depth];
        if (!nested_ctx) {
            /* Ordinary operation keeps cycle counting off for this very hot
             * callback path. Diagnostic mode turns it on so run_nested() can
             * return at the configured slice and report the guest PC. */
            nested_ctx = std::make_unique<GuestThreadCtx>(
                outer->img, rt, guest_tls::self_id, pvz2_config()->pc_sample);
        }
        Pvz2Env &inner = nested_ctx->env;
        inner.begin_call();
        apply_call_setup(nested_ctx->jit, inner, outer->img, setup);
        /* Nested callbacks belong to their caller's constructor. Propagate its
         * diagnostic index so imports inside pthread_once/qsort callbacks are
         * traced with matching entry/return events too. */
        inner.diagnostic_ctor_index = outer->diagnostic_ctor_index;
        if (pvz2_config()->pc_sample && inner.diagnostic_ctor_index >= 1136u &&
            inner.diagnostic_ctor_index != 0xFFFFFFFFu) {
            inner.hot_lo = outer->img->so_base;
            inner.hot_hi = outer->img->so_base + static_cast<std::uint32_t>(outer->img->so_span);
            inner.hot_hits = 0;
            inner.hot_seen_lrs.clear();
        }
        const bool callback_trace = pvz2_config()->pc_sample &&
                                   guest_tls::self_id == 1 &&
                                   outer->diagnostic_ctor_index >= 1136u &&
                                   outer->diagnostic_ctor_index != 0xFFFFFFFFu;
        if (callback_trace) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [CTOR GUEST CALLBACK BEGIN] index=%u fn=0x%08x depth=%d nargs=%d sp=0x%08x\n",
                        outer->diagnostic_ctor_index, fn, nested_depth, nargs, setup.sp);
            std::fflush(stdout);
        }

        ++nested_depth;
        run_nested(nested_ctx->jit, inner);
        --nested_depth;

        if (callback_trace) {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [CTOR GUEST CALLBACK END] index=%u fn=0x%08x depth=%d "
                        "ticks=%llu halt=%s pc=0x%08x lr=0x%08x r0=0x%08x\n",
                        outer->diagnostic_ctor_index, fn, nested_depth,
                        (unsigned long long)inner.ticks_used,
                        inner.should_halt ? "true" : "false",
                        nested_ctx->jit.Regs()[15], nested_ctx->jit.Regs()[14],
                        nested_ctx->jit.Regs()[0]);
            std::fflush(stdout);
        }

        outer->ticks_used += inner.ticks_used;
        return nested_ctx->jit.Regs()[0];
    }
}

std::uint32_t Pvz2Env::spawn_guest_thread_impl(GuestRuntime *rt, std::uint32_t start_routine,
                                               std::uint32_t arg) {
    std::uint32_t stack_top;
    std::uint32_t id;
    std::uint32_t slot;
    {
        std::lock_guard<std::mutex> lock(rt->threads_lock);
        if (!rt->free_stack_slots.empty()) {
            slot = rt->free_stack_slots.back();
            rt->free_stack_slots.pop_back();
        } else if (rt->next_stack_slot < kThreadStackMax) {
            slot = rt->next_stack_slot++;
        } else {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: out of guest thread stack slots (max %u live threads)\n",
                        kThreadStackMax);
            return 0;
        }
        stack_top = kThreadStackBase + (slot + 1) * kThreadStackSize;
        id = rt->next_thread_id++;
    }

    std::thread th([rt, start_routine, arg, stack_top, id, slot]() {
        /* M0.8.43: declared first so it is destroyed last -- the slot (its
         * stack and its monitor processor id) returns to the pool only after
         * this thread's Jit is gone. */
        struct SlotRelease {
            GuestRuntime *rt;
            std::uint32_t slot;
            ~SlotRelease() {
                std::lock_guard<std::mutex> lock(rt->threads_lock);
                rt->free_stack_slots.push_back(slot);
            }
        } release{rt, slot};
        guest_tls::self_id = id;
        /* One Jit for the whole life of the thread -- it only ever runs this one
         * entry point, but hook_call_guest may reuse the context too.
         *
         * No cycle counting: AddTicks() already refuses to enforce the budget on
         * a spawned thread (halting one killed the audio), and nothing here
         * pumps the window or samples the PC, so the accounting bought nothing
         * while charging two extra host calls per import -- on precisely the
         * threads that run for the whole session. */
        /* Keep worker execution fast normally; with [log] pc_sample=1,
         * enable cycle accounting so run_nested() yields at each small slice
         * and reports this thread's PC/LR while diagnosing early startup. */
        const bool diagnostic_cycles = pvz2_config()->pc_sample;
        GuestThreadCtx ctx(rt->img, rt, 2u + slot, diagnostic_cycles);
        Pvz2Env &env = ctx.env;
        Dynarmic::A32::Jit &jit = ctx.jit;
        auto &regs = jit.Regs();

        GuestCallSetup setup;
        setup.r0 = arg;
        setup.sp = stack_top;
        setup.lr = rt->img->trampoline_base; /* LR -> "$halt" sentinel */
        setup.entry_pc = start_routine;
        apply_call_setup(jit, env, rt->img, setup);

        {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [thread %u] starting at 0x%08x (arg=0x%08x, cycle_count=%s)\n",
                        id, start_routine, arg, diagnostic_cycles ? "on" : "off");
            std::fflush(stdout);
        }
        /* Same slice trap as the nested callbacks: one Run() lasts a tick
         * slice, not a whole thread. This thread used to stop dead after
         * kPcSampleSlice ticks and report itself "finished" -- which is what a
         * worker that issues its read() and then never writes a completion
         * status looks like from the outside. */
        run_nested(jit, env);
        std::uint32_t retval = env.exited_early ? env.exit_retval : regs[0];
        {
            std::lock_guard<std::mutex> lg(rt->log_lock);
            std::printf("pvz2: [thread %u] finished, retval=0x%08x, import_calls=%u, "
                        "jni_calls=%u\n", id, retval, env.import_calls, env.jni_calls);
            std::fflush(stdout);
        }

        std::lock_guard<std::mutex> lock(rt->threads_lock);
        if (rt->detached_threads.erase(id) == 0) {
            rt->thread_retvals[id] = retval;
        }
    });

    std::lock_guard<std::mutex> lock(rt->threads_lock);
    rt->threads[id] = std::move(th);
    return id;
}

std::uint32_t Pvz2Env::join_guest_thread_impl(GuestRuntime *rt, std::uint32_t id) {
    std::thread th;
    {
        std::lock_guard<std::mutex> lock(rt->threads_lock);
        auto it = rt->threads.find(id);
        if (it == rt->threads.end()) return 0;
        th = std::move(it->second);
        rt->threads.erase(it);
    }
    if (th.joinable()) th.join();

    std::lock_guard<std::mutex> lock(rt->threads_lock);
    auto it = rt->thread_retvals.find(id);
    return it == rt->thread_retvals.end() ? 0 : it->second;
}

void join_leftover_guest_threads(GuestRuntime *rt) {
    std::vector<std::thread> leftover;
    {
        std::lock_guard<std::mutex> lock(rt->threads_lock);
        for (auto &kv : rt->threads) leftover.push_back(std::move(kv.second));
        rt->threads.clear();
    }
    for (auto &th : leftover) {
        if (th.joinable()) th.join();
    }
}

/* --- entering guest code ---------------------------------------------------- */

std::uint32_t make_fake_jstring(pvz2_elf_image_t *img, std::uint32_t addr, const char *utf8) {
    size_t len = std::strlen(utf8) + 1;
    std::memcpy(&img->mem[addr], utf8, len);
    return addr;
}

/* The C++ static/global constructors Android's linker calls during dlopen(),
 * before JNI_OnLoad or anything else touches the .so. pvz2_elf_load() only
 * loads and relocates; it never executes guest code, so skipping this left
 * every non-trivial global C++ object as raw zeroed memory instead of properly
 * constructed -- root cause of the AndroidAppEvent list in onDrawFrame spinning
 * forever copying from a never-self-initialised sentinel. Called with
 * argc=argv=envp=0 like a minimal libc startup would. */
namespace {

/* M0.8.45: per-constructor wall time, so a slow boot can be pinned on the
 * constructors that actually cost it instead of on the whole sequence. Kept
 * always on: it is one clock read per constructor and a short summary per
 * module (the slowest few), printed by report_slow_ctors(). */
struct CtorTiming {
    double ms;
    std::uint32_t index;
    std::uint32_t entry;
    std::uint32_t imports;
    std::uint64_t ticks;
};
std::vector<CtorTiming> g_ctor_timings;

void report_slow_ctors(const char *module) {
    if (g_ctor_timings.empty()) return;
    double total = 0.0;
    std::uint64_t total_ticks = 0;
    for (const CtorTiming &t : g_ctor_timings) {
        total += t.ms;
        total_ticks += t.ticks;
    }
    std::sort(g_ctor_timings.begin(), g_ctor_timings.end(),
              [](const CtorTiming &a, const CtorTiming &b) { return a.ms > b.ms; });
    std::printf("pvz2: [ctor-time] %s: %zu constructor(s), %.1f ms total, %llu guest ticks; "
                "slowest:\n", module, g_ctor_timings.size(), total,
                (unsigned long long)total_ticks);
    const size_t shown = std::min<size_t>(g_ctor_timings.size(), 12);
    for (size_t k = 0; k < shown; ++k) {
        const CtorTiming &t = g_ctor_timings[k];
        std::printf("pvz2: [ctor-time]   [%u] 0x%08x %.1f ms, %llu ticks, %u import call(s)\n",
                    t.index, t.entry, t.ms, (unsigned long long)t.ticks, t.imports);
    }
    std::fflush(stdout);
    g_ctor_timings.clear();
}

/* One constructor entry, called the way a minimal libc startup would. */
bool run_one_ctor(pvz2_elf_image_t *img, GuestRuntime *rt, std::uint32_t entry_addr,
                    const char *what, const char *module, std::uint32_t i) {
    GuestThreadCtx &ctx = main_ctx(img, rt);
    GuestCallSetup setup;
    setup.r0 = 0; /* argc */
    setup.r1 = 0; /* argv */
    setup.r2 = 0; /* envp */
    setup.sp = kStackTop;
    setup.lr = img->trampoline_base; /* LR -> "$halt" sentinel */
    setup.entry_pc = entry_addr;

    /* Targeted constructor diagnosis: with [log] pc_sample=1, sample the last
     * constructors at a 16-instruction slice granularity across the main ELF
     * image. This reveals the ARM PC/LR even when a constructor spins without
     * returning; ordinary launches keep this path disabled. */
    if (pvz2_config()->pc_sample && i >= 1188) {
        setup.hot_lo = img->so_base;
        setup.hot_hi = img->so_base + static_cast<std::uint32_t>(img->so_span);
    }

    apply_call_setup(ctx.jit, ctx.env, img, setup);
    if (pvz2_config()->pc_sample && std::strcmp(what, ".init_array") == 0) {
        ctx.env.diagnostic_ctor_index = i;
    }

    const auto t0 = std::chrono::steady_clock::now();
    const std::uint32_t imports_before = ctx.env.import_calls;
    const std::uint64_t ticks_before = ctx.env.ticks_used;
    Dynarmic::HaltReason hr = run_jit_sliced(ctx.jit, ctx.env);
    g_ctor_timings.push_back({ms_since(t0), i, entry_addr,
                              ctx.env.import_calls - imports_before,
                              ctx.env.ticks_used - ticks_before});
    ctx.env.diagnostic_ctor_index = 0xFFFFFFFFu;
    if (verbose_boot()) {
        std::printf("pvz2: %s %s[%u] (0x%08x) returned, halt_reason=0x%08x, import_calls=%u\n",
                    module, what, i, entry_addr, static_cast<unsigned>(hr), ctx.env.import_calls);
    }
    /* A constructor is successful only when it reaches our guest-return
     * sentinel. Missing imports, interpreter faults and budget halts must abort
     * the entire init sequence; running later constructors on half-initialised
     * libc++ state is unsafe and used to make diagnostics appear hung. */
    if (ctx.env.should_halt && !ctx.env.halted_by_guest_return) {
        std::printf("pvz2: [init] %s %s[%u] aborted; refusing to run later constructors\n",
                    module, what, i);
        std::fflush(stdout);
        return false;
    }
    return ctx.env.halted_by_guest_return;
}

/* JNI_OnLoad belongs to one shared object, not to the whole dependency graph.
 * Run it immediately after that object's constructors: libNimble stores its
 * JavaVM pointer in JNI_OnLoad, and dependent libPVZ2 constructors can call
 * EA::Nimble::getEnv() before libPVZ2 itself reaches JNI_OnLoad. */
bool run_one_jni_onload(pvz2_elf_image_t *img, GuestRuntime *rt,
                        const pvz2_elf_module_t &m) {
    const std::uint32_t entry_addr = pvz2_elf_find_symbol_in(&m, "JNI_OnLoad");
    if (entry_addr == 0) return true;

    std::printf("pvz2: ---- running JNI_OnLoad [%s] at 0x%08x ----\n", m.name, entry_addr);

    GuestThreadCtx &ctx = main_ctx(img, rt);
    GuestCallSetup setup;
    setup.r0 = dex::kJavaVmPtrAddr;
    setup.r1 = 0;
    setup.sp = kStackTop;
    setup.lr = img->trampoline_base;
    setup.entry_pc = entry_addr;
    apply_call_setup(ctx.jit, ctx.env, img, setup);

    Dynarmic::HaltReason hr = run_jit_sliced(ctx.jit, ctx.env);
    const std::uint32_t ret = ctx.jit.Regs()[0];
    std::printf("pvz2: JNI_OnLoad [%s] returned 0x%08x, halt_reason=0x%08x, import_calls=%u, "
                "jni_calls=%u, ticks_used=%llu\n",
                m.name, ret, static_cast<unsigned>(hr), ctx.env.import_calls,
                ctx.env.jni_calls, (unsigned long long)ctx.env.ticks_used);

    const bool returned_normally = ctx.env.halted_by_guest_return && !ctx.env.exited_early;
    const bool supported_version =
        ret == 0x00010001u || ret == 0x00010002u ||
        ret == 0x00010004u || ret == 0x00010006u;
    if (!returned_normally || !supported_version) {
        std::printf("pvz2: [init] JNI_OnLoad [%s] failed validation "
                    "(returned_normally=%s, JNI version=0x%08x); aborting library boot\n",
                    m.name, returned_normally ? "true" : "false", ret);
        std::fflush(stdout);
        return false;
    }
    return true;
}

}  // namespace

bool run_init_array(pvz2_elf_image_t *img, GuestRuntime *rt) {
    if (img->is_64bit) {
        std::printf("pvz2: [init] AArch64 constructor completion is not validated by this runtime; refusing startup\n");
        return false;
    }
    /* Every mapped module, in dependency order: libc++_shared.so's single
     * constructor has to have run before libPVZ2.so's 1044 do, or the engine's
     * first use of a libc++ global (a locale, an iostream) touches uninitialised
     * memory. init_order is the loader's post-order over DT_NEEDED; for a
     * single-module image it is just {0}, which is the old behaviour exactly.
     *
     * DT_INIT runs before DT_INIT_ARRAY within a module, as the ELF spec
     * requires -- libPVZ2 has none, but the NDK's libc++_shared does. */
    std::uint32_t total = 0;
    for (std::uint32_t k = 0; k < img->module_count; ++k) {
        total += img->modules[k].init_array_count;
    }
    if (total == 0 && img->module_count <= 1) {
        std::printf("pvz2: no .init_array entries, skipping\n");
        return true;
    }
    std::printf("pvz2: ---- running %u constructor(s) across %u module(s) ----\n", total,
                img->module_count);

    std::uint32_t done = 0;
    for (std::uint32_t k = 0; k < img->module_count; ++k) {
        const pvz2_elf_module_t &m = img->modules[img->init_order[k]];

        if (m.init_vaddr != 0 &&
            !run_one_ctor(img, rt, m.base + m.init_vaddr, "DT_INIT", m.name, 0)) {
            return false;
        }
        for (std::uint32_t i = 0; i < m.init_array_count; ++i) {
            std::uint32_t entry_addr = 0;
            std::memcpy(&entry_addr, &img->mem[m.base + m.init_array_vaddr + i * 4], 4);
            ++done;
            if (entry_addr == 0 || entry_addr == 0xFFFFFFFFu) continue; /* some toolchains pad with -1 */
            set_status("booting: static constructors %u/%u", done, total);
            if (!run_one_ctor(img, rt, entry_addr, ".init_array", m.name, i)) {
                return false;
            }
        }
        report_slow_ctors(m.name);
    }
    return true;
}

/* JNI_OnLoad(JavaVM*, void* reserved) -- a real exported symbol, but with a
 * DIFFERENT calling convention than every Java_* export (r0 is a JavaVM*, not a
 * JNIEnv*; there is no jclass in r1). Android calls this automatically right
 * after System.loadLibrary(), before any other native call. Skipping it left
 * the JavaVM and method-ID cache it allocates NULL for the whole process,
 * silently breaking every later call that re-derives a JNIEnv* via
 * JavaVM->GetEnv() instead of using the one handed to it.
 *
 * Run for EVERY module that exports one, not just libPVZ2.so. JNI_OnLoad is a
 * per-library entry point: each .so keeps its OWN JavaVM* in its OWN global, and
 * Android calls each library's as that library is loaded. Running only the main
 * image's is the same bug as skipping it entirely, just confined to the
 * dependencies -- and it cost a long hunt: libNimble.so's
 * EA::Nimble::getEnv() calls (*vm)->GetEnv(vm, &env, JNI_VERSION_1_6) with a vm
 * that only ITS JNI_OnLoad ever assigns, so the guest branched to 0 and halted
 * ~230 words deep inside applicationWillFinishLaunching. That aborted the
 * framework's main before its tail, which is the ONLY code that publishes the
 * AndroidAppDriver -- so the whole boot then ran with a NULL driver global and
 * drew nothing, several layers away from the cause.
 *
 * In init_order, i.e. dependency before dependent -- the same order the
 * constructors ran in, and the order the Java side would load them. */
bool run_jni_onload(pvz2_elf_image_t *img, GuestRuntime *rt) {
    if (img->is_64bit) {
        std::printf("pvz2: [init] AArch64 JNI_OnLoad completion is not validated by this runtime; refusing startup\n");
        return false;
    }
    unsigned ran = 0;
    for (std::uint32_t i = 0; i < img->module_count; ++i) {
        const pvz2_elf_module_t &m = img->modules[img->init_order[i]];
        const std::uint32_t entry_addr = pvz2_elf_find_symbol_in(&m, "JNI_OnLoad");
        if (entry_addr == 0) continue; /* most libraries have none -- normal */

        std::printf("pvz2: ---- running JNI_OnLoad [%s] at 0x%08x ----\n", m.name, entry_addr);

        GuestThreadCtx &ctx = main_ctx(img, rt);
        GuestCallSetup setup;
        setup.r0 = dex::kJavaVmPtrAddr; /* JavaVM* vm */
        setup.r1 = 0;                   /* void* reserved */
        setup.sp = kStackTop;
        setup.lr = img->trampoline_base;
        setup.entry_pc = entry_addr;
        apply_call_setup(ctx.jit, ctx.env, img, setup);

        Dynarmic::HaltReason hr = run_jit_sliced(ctx.jit, ctx.env);
        const std::uint32_t ret = ctx.jit.Regs()[0];
        std::printf("pvz2: JNI_OnLoad [%s] returned 0x%08x, halt_reason=0x%08x, import_calls=%u, "
                    "jni_calls=%u, ticks_used=%llu\n",
                    m.name, ret, static_cast<unsigned>(hr), ctx.env.import_calls,
                    ctx.env.jni_calls, (unsigned long long)ctx.env.ticks_used);

        /* JNI_OnLoad must return normally and report a JNI version accepted by
         * Android. A halted callback or an invalid version leaves this library's
         * JavaVM/class cache uninitialised; do not continue to another module or
         * any game lifecycle call in that state. */
        const bool returned_normally = ctx.env.halted_by_guest_return &&
                                       !ctx.env.exited_early;
        const bool supported_version =
            ret == 0x00010001u || /* JNI_VERSION_1_1 */
            ret == 0x00010002u || /* JNI_VERSION_1_2 */
            ret == 0x00010004u || /* JNI_VERSION_1_4 */
            ret == 0x00010006u;   /* JNI_VERSION_1_6 */
        if (!returned_normally || !supported_version) {
            std::printf("pvz2: [init] JNI_OnLoad [%s] failed validation "
                        "(returned_normally=%s, JNI version=0x%08x); aborting library boot\n",
                        m.name, returned_normally ? "true" : "false", ret);
            std::fflush(stdout);
            return false;
        }
        ++ran;
    }
    if (ran == 0) {
        std::printf("pvz2: symbol 'JNI_OnLoad' not found in any module, skipping\n");
    }
    return true;
}

/* Load each shared object in dependency order. Its constructors run first,
 * followed immediately by its own JNI_OnLoad, before we initialise a dependent
 * module. libNimble stores its JavaVM pointer in JNI_OnLoad; libPVZ2 constructors
 * call EA::Nimble::getEnv(), so a global "all constructors, then all JNI_OnLoad"
 * pass leaves that pointer null and crashes in the dependency. */
bool run_native_load_sequence(pvz2_elf_image_t *img, GuestRuntime *rt) {
    if (img->is_64bit) {
        std::printf("pvz2: [init] AArch64 native load sequence is not validated by this runtime; refusing startup\n");
        return false;
    }

    std::uint32_t total = 0;
    for (std::uint32_t k = 0; k < img->module_count; ++k) {
        total += img->modules[k].init_array_count;
    }
    if (total == 0) {
        std::printf("pvz2: no .init_array entries; checking module JNI_OnLoad callbacks\n");
    } else {
        std::printf("pvz2: ---- loading %u constructor(s) across %u module(s) ----\n",
                    total, img->module_count);
    }

    std::uint32_t done = 0;
    for (std::uint32_t k = 0; k < img->module_count; ++k) {
        const pvz2_elf_module_t &m = img->modules[img->init_order[k]];
        std::printf("pvz2: [init] loading module %s (%u/%u)\n",
                    m.name, k + 1, img->module_count);

        if (m.init_vaddr != 0 &&
            !run_one_ctor(img, rt, m.base + m.init_vaddr, "DT_INIT", m.name, 0)) {
            return false;
        }

        for (std::uint32_t i = 0; i < m.init_array_count; ++i) {
            std::uint32_t entry_addr = 0;
            std::memcpy(&entry_addr, &img->mem[m.base + m.init_array_vaddr + i * 4], 4);
            ++done;
            if (entry_addr == 0 || entry_addr == 0xFFFFFFFFu) continue;
            set_status("booting: static constructors %u/%u", done, total);
            if (!run_one_ctor(img, rt, entry_addr, ".init_array", m.name, i)) {
                return false;
            }
        }

        report_slow_ctors(m.name);
        if (!run_one_jni_onload(img, rt, m)) {
            return false;
        }
    }
    return true;
}

void run_export(pvz2_elf_image_t *img, GuestRuntime *rt, const char *entry_name,
                std::uint32_t arg2, std::uint32_t arg3) {
    if (img->is_64bit) {
        run_export64(img, rt, entry_name, arg2, arg3);
        return;
    }
    std::uint32_t entry_addr = pvz2_elf_find_symbol(img, entry_name);
    if (entry_addr == 0) {
        std::printf("pvz2: symbol '%s' not found, skipping\n", entry_name);
        return;
    }
    std::printf("pvz2: ---- running %s at 0x%08x ----\n", entry_name, entry_addr);

    /* Synchronous top-level calls never overlap, so they share one Jit -- and
     * with it every block it has already translated. */
    GuestThreadCtx &ctx = main_ctx(img, rt);
    GuestCallSetup setup;
    setup.r0 = dex::kJniEnvPtrAddr; /* JNIEnv* env */
    setup.r1 = 0x00000200;          /* jclass clazz (dummy placeholder) */
    setup.r2 = arg2;
    setup.r3 = arg3;
    setup.sp = kStackTop;
    setup.lr = img->trampoline_base; /* LR -> "$halt" sentinel (trampoline #0) */
    setup.entry_pc = entry_addr;
    apply_call_setup(ctx.jit, ctx.env, img, setup); /* ARM mode, supervisor, IRQ/FIQ masked */

    auto t0 = std::chrono::steady_clock::now();
    Dynarmic::HaltReason hr = run_jit_sliced(ctx.jit, ctx.env);
    std::printf("pvz2: %s returned, halt_reason=0x%08x, import_calls=%u, jni_calls=%u, "
                "ticks_used=%llu, ms=%.1f\n",
                entry_name, static_cast<unsigned>(hr), ctx.env.import_calls, ctx.env.jni_calls,
                (unsigned long long)ctx.env.ticks_used, ms_since(t0));
}

void run_guest_call(pvz2_elf_image_t *img, GuestRuntime *rt, const char *label,
                    std::uint64_t offset, std::uint32_t r0,
                    const std::vector<std::uint32_t> &extra_args, bool per_frame) {
    if (img->is_64bit) {
        std::vector<std::uint64_t> args64(extra_args.size());
        for (size_t i = 0; i < extra_args.size(); ++i) args64[i] = extra_args[i];
        run_guest_call64(img, rt, label, offset, r0, args64, per_frame);
        return;
    }
    std::uint32_t entry_addr = (std::uint32_t)(img->so_base + offset);
    const bool chatty = verbose_boot() || !per_frame;
    if (chatty) {
        std::printf("pvz2: ---- running %s at 0x%08x (offset 0x%llx) ----\n", label, entry_addr,
                    (unsigned long long)offset);
        /* Only the non-per-frame calls (the boot phases) update the window-title
         * status; a per-frame onDrawFrame doing it churned a mutex and a
         * vsnprintf every frame for a string nothing shows once booted -- the
         * title is FPS by then. */
        set_status("%s", label);
    }

    GuestThreadCtx &ctx = main_ctx(img, rt);
    GuestCallSetup setup;
    setup.r0 = r0;
    if (extra_args.size() > 0) setup.r1 = extra_args[0];
    if (extra_args.size() > 1) setup.r2 = extra_args[1];
    if (extra_args.size() > 2) setup.r3 = extra_args[2];
    if (extra_args.size() > 3) setup.stack_args.assign(extra_args.begin() + 3, extra_args.end());
    setup.sp = kStackTop;
    setup.lr = img->trampoline_base;
    setup.entry_pc = entry_addr;
    apply_call_setup(ctx.jit, ctx.env, img, setup);
    /* M0.8.55 deep mode: record the arguments the host gives to the game call. */
    if (pvz2_event_log_mode() == PVZ2_EVENT_LOG_DEEP) {
        pvz2_event_log_printf("NATIVE", "args",
                              "call=%s offset=0x%llx entry=0x%08x r0=0x%08x r1=0x%08x r2=0x%08x "
                              "r3=0x%08x stack_args=%zu lr=0x%08x",
                              label, (unsigned long long)offset, entry_addr, setup.r0, setup.r1,
                              setup.r2, setup.r3, setup.stack_args.size(), setup.lr);
    }

    auto t0 = std::chrono::steady_clock::now();
    Dynarmic::HaltReason hr = run_jit_sliced(ctx.jit, ctx.env);
    const double ms = ms_since(t0);
    g_last_call_stats = {ctx.env.import_calls, ctx.env.jni_calls, ctx.env.ticks_used, ms,
                         ctx.jit.Regs()[0]};
    /* M0.8.54: every native game function the host calls (lifecycle and each
     * onDrawFrame) goes into the real-time log with its result and cost. */
    /* M0.8.72: the plain frames were a third of the file and hid the rest. They
     * go as one line per 600; a slow or odd frame still gets its own. */
    static int frames = 0;
    static double frames_ms = 0, frames_worst = 0;
    static unsigned long long frames_imports = 0;
    const bool plain_frame = std::strncmp(label, "Native_onDrawFrame[", 19) == 0 && ms < 33.0 &&
                             ctx.jit.Regs()[13] == setup.sp &&
                             (static_cast<unsigned>(hr) == 0 || hr == Dynarmic::HaltReason::UserDefined1) &&
                             pvz2_event_log_mode() != PVZ2_EVENT_LOG_DEEP;
    if (plain_frame) {
        ++frames;
        frames_ms += ms;
        frames_worst = ms > frames_worst ? ms : frames_worst;
        frames_imports += ctx.env.import_calls;
        if (frames >= 600) {
            pvz2_event_log_printf("NATIVE", "frames",
                                  "last=%s plain_frames=%d guest_ms_avg=%.3f guest_ms_max=%.3f imports_avg=%llu",
                                  label, frames, frames_ms / frames, frames_worst, frames_imports / frames);
            frames = 0;
            frames_ms = frames_worst = 0;
            frames_imports = 0;
        }
    } else
    pvz2_event_log_printf("NATIVE", label,
                          "offset=0x%llx result=0x%08x guest_ms=%.3f imports=%u jni=%u ticks=%llu "
                          "returned=%d halt_reason=0x%08x",
                          (unsigned long long)offset, ctx.jit.Regs()[0], ms, ctx.env.import_calls,
                          ctx.env.jni_calls, (unsigned long long)ctx.env.ticks_used,
                          ctx.jit.Regs()[13] == setup.sp ? 1 : 0, static_cast<unsigned>(hr));
    if (import_profile_on()) {
        if (ms >= 1000.0) {
            dump_import_profile(img, label, ms);
        } else {
            static unsigned quiet = 0;
            if (++quiet % 600 == 0) dump_import_profile(img, "last 600 fast calls", ms);
        }
    }

    /* Did it actually return? A guest function that runs to its own `BX lr`
     * pops its frame first, so SP comes back to exactly the value set up here.
     * Anything else reached the halt sentinel by another route -- the classic
     * one being a branch into unmapped or uninitialised memory that slid into
     * the trampoline table (see MemoryReadCode) -- and the "returned" line
     * below would otherwise report a half-executed function as a success.
     * Said regardless of per_frame -- a frame that stops early is the single
     * most expensive thing to misread in this emulator -- but only ONCE per
     * label: onDrawFrame failing this way fails it every frame, and the flood
     * buries the boot-time occurrence that caused it. */
    if (ctx.jit.Regs()[13] != setup.sp) {
        /* Keyed on the ENTRY OFFSET, not on `label`: the per-frame callers
         * build labels like "Native_onDrawFrame[3076]", so a label-keyed set
         * never matches twice and dedupes nothing. */
        static std::set<std::uint64_t> seen;
        if (seen.insert(offset).second) {
            std::printf("pvz2: [!] %s did NOT return -- it halted with sp=0x%08x, expected 0x%08x "
                        "(%u words deep). Any 'returned' line for it is a return that did not "
                        "happen; everything after the halt point never ran. (reported once)\n",
                        label, ctx.jit.Regs()[13], setup.sp,
                        (unsigned)((setup.sp - ctx.jit.Regs()[13]) / 4));
        }
    }
    if (chatty) {
        std::printf("pvz2: %s returned, halt_reason=0x%08x, import_calls=%u, jni_calls=%u, "
                    "ticks_used=%llu, ms=%.1f\n",
                    label, static_cast<unsigned>(hr), ctx.env.import_calls, ctx.env.jni_calls,
                    (unsigned long long)ctx.env.ticks_used, ms);
    }
}

const CallStats &last_call_stats() { return g_last_call_stats; }

void run_at_offset(pvz2_elf_image_t *img, GuestRuntime *rt, const char *label,
                   std::uint64_t offset, const std::vector<std::uint32_t> &extra_args,
                   bool per_frame) {
    if (img->is_64bit) {
        std::vector<std::uint64_t> args64(extra_args.size());
        for (size_t i = 0; i < extra_args.size(); ++i) args64[i] = extra_args[i];
        run_at_offset64(img, rt, label, offset, args64, per_frame);
        return;
    }
    run_guest_call(img, rt, label, offset, dex::kJniEnvPtrAddr, extra_args, per_frame);
}

std::uint32_t call_guest_quiet_args(pvz2_elf_image_t *img, GuestRuntime *rt, std::uint32_t offset,
                                    const std::uint32_t *args, int nargs) {
    if (img->is_64bit) {
        std::vector<std::uint64_t> args64(nargs);
        for (int i = 0; i < nargs; ++i) args64[i] = args[i];
        return static_cast<std::uint32_t>(
            call_guest_quiet_args64(img, rt, offset, args64.data(), nargs));
    }
    GuestThreadCtx &ctx = main_ctx(img, rt);
    GuestCallSetup setup;
    if (nargs > 0) setup.r0 = args[0];
    if (nargs > 1) setup.r1 = args[1];
    if (nargs > 2) setup.r2 = args[2];
    if (nargs > 3) setup.r3 = args[3];
    for (int i = 4; i < nargs; ++i) setup.stack_args.push_back(args[i]);
    setup.sp = kStackTop;
    setup.lr = img->trampoline_base; /* LR -> "$halt" sentinel */
    setup.entry_pc = img->so_base + offset;
    apply_call_setup(ctx.jit, ctx.env, img, setup);
    run_nested(ctx.jit, ctx.env);
    return ctx.jit.Regs()[0];
}

/* The three-register form, which is the shape most callers want. It was a second
 * copy of the body above until the only difference left was how the arguments
 * arrive. */
std::uint32_t call_guest_quiet(pvz2_elf_image_t *img, GuestRuntime *rt, std::uint32_t offset,
                               std::uint32_t r0, std::uint32_t r1, std::uint32_t r2) {
    const std::uint32_t args[3] = {r0, r1, r2};
    return call_guest_quiet_args(img, rt, offset, args, 3);
}

}  // namespace runtime

/* --- the two hooks src/dependencies/ reaches back through -------------------- */

/* See dependency.h. Mints the SVC stub and binds its handler in one step, so a
 * caller building an OpenSL vtable gets back an address it can store straight
 * into guest memory. Startup only -- the handler table is never resized once
 * guest threads are indexing it. */
std::uint32_t make_guest_callback(const char *name, ImportHandler fn) {
    pvz2_elf_image_t *img = runtime::g_image;
    if (img == nullptr || fn == nullptr) return 0;
    const std::uint32_t addr = (std::uint32_t)pvz2_elf_add_trampoline_any(img, name);
    if (addr == 0) return 0;
    const std::uint32_t idx = (addr - img->trampoline_base) / 4;
    if (idx >= runtime::g_import_handlers.size()) return 0;
    runtime::g_import_handlers[idx] = fn;
    return addr;
}

/* See dependency.h. call_guest_quiet() takes an offset and re-adds so_base, so
 * an absolute address goes in as (fn - so_base). */
namespace runtime {
void write_guest_code(std::uint32_t addr, const std::uint32_t *words, int count) {
    if (g_image == nullptr || g_runtime == nullptr || (std::uint64_t)addr + count * 4u > g_image->mem_size) return;
    std::memcpy(static_cast<std::uint8_t *>(g_image->mem) + addr, words, count * 4u);
    main_ctx(g_image, g_runtime).jit.InvalidateCacheRange(addr, count * 4u);
}
}  // namespace runtime

std::uint32_t call_guest_between_frames(std::uint32_t fn, std::uint32_t a0, std::uint32_t a1) {
    pvz2_elf_image_t *img = runtime::g_image;
    GuestRuntime *rt = runtime::g_runtime;
    if (img == nullptr || rt == nullptr || fn < img->so_base) return 0;
    return runtime::call_guest_quiet(img, rt, fn - img->so_base, a0, a1);
}

std::uint32_t call_guest_between_frames_n(std::uint32_t fn, const std::uint32_t *args, int nargs) {
    pvz2_elf_image_t *img = runtime::g_image;
    GuestRuntime *rt = runtime::g_runtime;
    if (img == nullptr || rt == nullptr || fn < img->so_base) return 0;
    return runtime::call_guest_quiet_args(img, rt, fn - img->so_base, args, nargs);
}

}  // namespace pvz2native
