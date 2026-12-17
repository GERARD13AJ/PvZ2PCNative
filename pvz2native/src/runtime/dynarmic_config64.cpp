// SPDX-License-Identifier: MIT
#include <pvz2native/runtime/dynarmic_config64.h>
#include "runtime_internal.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

#include <pvz2native/config.h>
#include <pvz2native/dex/dex.h>
#include <pvz2native/runtime/dynarmic_config.h>
#include <pvz2native/runtime/guest_memmap.h>

namespace pvz2native {
namespace runtime {

namespace dex = pvz2native::dex;
namespace guest_tls = pvz2native::guest_tls;

namespace {
std::unique_ptr<GuestThreadCtx64> g_main_ctx64;

Dynarmic::A64::UserConfig make_a64_user_config(GuestRuntime *rt, Pvz2Env64 *env,
                                               size_t processor_id, bool count_cycles) {
    Dynarmic::A64::UserConfig config;
    config.callbacks = env;
    config.global_monitor = &rt->monitor;
    config.processor_id = processor_id;
    config.page_table = nullptr;
    config.page_table_address_space_bits = 32;
    config.silently_mirror_page_table = false;
    config.absolute_offset_page_table = true;
    config.enable_cycle_counting = count_cycles;
    config.optimizations = Dynarmic::all_safe_optimizations;
    return config;
}

struct GuestCallSetup64 {
    std::uint64_t x0 = 0;
    std::uint64_t x1 = 0;
    std::uint64_t x2 = 0;
    std::uint64_t x3 = 0;
    std::uint64_t x4 = 0;
    std::uint64_t x5 = 0;
    std::uint64_t x6 = 0;
    std::uint64_t x7 = 0;
    std::uint64_t sp = 0;
    std::uint64_t lr = 0;
    std::uint64_t entry_pc = 0;
};

void apply_call_setup64(Dynarmic::A64::Jit &jit, Pvz2Env64 &env, pvz2_elf_image_t *img,
                        const GuestCallSetup64 &setup) {
    env.begin_call();
    env.should_halt = false;
    env.exited_early = false;
    env.halted_by_guest_return = false;

    jit.Reset();
    jit.SetRegister(0, setup.x0);
    jit.SetRegister(1, setup.x1);
    jit.SetRegister(2, setup.x2);
    jit.SetRegister(3, setup.x3);
    jit.SetRegister(4, setup.x4);
    jit.SetRegister(5, setup.x5);
    jit.SetRegister(6, setup.x6);
    jit.SetRegister(7, setup.x7);
    jit.SetSP(setup.sp);
    jit.SetRegister(30, setup.lr);
    jit.SetPC(setup.entry_pc);
}

Dynarmic::HaltReason run_jit_sliced64(Dynarmic::A64::Jit &jit, Pvz2Env64 &env) {
    Dynarmic::HaltReason hr{};
    for (;;) {
        hr = jit.Run();
        if (guest_tls::self_id == 1) {
            if (pvz2_host_pump_fn pump = g_host_pump.load(std::memory_order_relaxed)) pump();
        }
        if (env.should_halt) break;
        if (!pvz2_config()->pc_sample) continue;
        std::uint64_t pc = jit.GetPC();
        if (env.hot_lo != env.hot_hi && pc >= env.hot_lo && pc < env.hot_hi) {
            env.hot_hits++;
            bool new_lr = env.hot_seen_lrs.insert(jit.GetRegister(30)).second;
            if (env.hot_hits <= 40 || new_lr) {
                std::lock_guard<std::mutex> lg(env.rt->log_lock);
                std::printf("pvz2: [HOT64 #%u%s] tid=%u pc=0x%08llx lr=0x%08llx x0=0x%08llx x1=0x%08llx "
                            "sp=0x%08llx\n",
                            env.hot_hits, new_lr ? " NEW-LR" : "", guest_tls::self_id,
                            (unsigned long long)pc, (unsigned long long)jit.GetRegister(30),
                            (unsigned long long)jit.GetRegister(0), (unsigned long long)jit.GetRegister(1),
                            (unsigned long long)jit.GetSP());
            }
            continue;
        }
    }
    return hr;
}

} // namespace

void Pvz2Env64::begin_call() {
    import_calls = 0;
    jni_calls = 0;
    halted_by_guest_return = false;
    exited_early = false;
    should_halt = false;
}

std::uint8_t Pvz2Env64::MemoryRead8(Dynarmic::A64::VAddr vaddr) {
    if (!in_bounds(vaddr, 1)) return 0;
    return img->mem[vaddr];
}

std::uint16_t Pvz2Env64::MemoryRead16(Dynarmic::A64::VAddr vaddr) {
    if (!in_bounds(vaddr, 2)) return 0;
    std::uint16_t val = 0;
    std::memcpy(&val, &img->mem[vaddr], 2);
    return val;
}

std::uint32_t Pvz2Env64::MemoryRead32(Dynarmic::A64::VAddr vaddr) {
    if (!in_bounds(vaddr, 4)) return 0;
    std::uint32_t val = 0;
    std::memcpy(&val, &img->mem[vaddr], 4);
    return val;
}

std::uint64_t Pvz2Env64::MemoryRead64(Dynarmic::A64::VAddr vaddr) {
    if (!in_bounds(vaddr, 8)) return 0;
    std::uint64_t val = 0;
    std::memcpy(&val, &img->mem[vaddr], 8);
    return val;
}

Dynarmic::A64::Vector Pvz2Env64::MemoryRead128(Dynarmic::A64::VAddr vaddr) {
    Dynarmic::A64::Vector val{};
    if (!in_bounds(vaddr, 16)) return val;
    std::memcpy(&val, &img->mem[vaddr], 16);
    return val;
}

void Pvz2Env64::MemoryWrite8(Dynarmic::A64::VAddr vaddr, std::uint8_t value) {
    if (!in_bounds(vaddr, 1)) return;
    img->mem[vaddr] = value;
}

void Pvz2Env64::MemoryWrite16(Dynarmic::A64::VAddr vaddr, std::uint16_t value) {
    if (!in_bounds(vaddr, 2)) return;
    std::memcpy(&img->mem[vaddr], &value, 2);
}

void Pvz2Env64::MemoryWrite32(Dynarmic::A64::VAddr vaddr, std::uint32_t value) {
    if (!in_bounds(vaddr, 4)) return;
    std::memcpy(&img->mem[vaddr], &value, 4);
}

void Pvz2Env64::MemoryWrite64(Dynarmic::A64::VAddr vaddr, std::uint64_t value) {
    if (!in_bounds(vaddr, 8)) return;
    std::memcpy(&img->mem[vaddr], &value, 8);
}

void Pvz2Env64::MemoryWrite128(Dynarmic::A64::VAddr vaddr, Dynarmic::A64::Vector value) {
    if (!in_bounds(vaddr, 16)) return;
    std::memcpy(&img->mem[vaddr], &value, 16);
}

bool Pvz2Env64::MemoryWriteExclusive8(Dynarmic::A64::VAddr vaddr, std::uint8_t value, std::uint8_t) {
    MemoryWrite8(vaddr, value);
    return true;
}

bool Pvz2Env64::MemoryWriteExclusive16(Dynarmic::A64::VAddr vaddr, std::uint16_t value, std::uint16_t) {
    MemoryWrite16(vaddr, value);
    return true;
}

bool Pvz2Env64::MemoryWriteExclusive32(Dynarmic::A64::VAddr vaddr, std::uint32_t value, std::uint32_t) {
    MemoryWrite32(vaddr, value);
    return true;
}

bool Pvz2Env64::MemoryWriteExclusive64(Dynarmic::A64::VAddr vaddr, std::uint64_t value, std::uint64_t) {
    MemoryWrite64(vaddr, value);
    return true;
}

bool Pvz2Env64::MemoryWriteExclusive128(Dynarmic::A64::VAddr vaddr, Dynarmic::A64::Vector value, Dynarmic::A64::Vector) {
    MemoryWrite128(vaddr, value);
    return true;
}

bool Pvz2Env64::IsReadOnlyMemory(Dynarmic::A64::VAddr) {
    return false;
}

std::optional<std::uint32_t> Pvz2Env64::MemoryReadCode(Dynarmic::A64::VAddr vaddr) {
    if (!in_bounds(vaddr, 4)) return std::nullopt;
    std::uint32_t val = 0;
    std::memcpy(&val, &img->mem[vaddr], 4);
    return val;
}

void Pvz2Env64::InterpreterFallback(Dynarmic::A64::VAddr pc, size_t num_instructions) {
    if (pc == 0 || pc >= img->mem_size) {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: [A64] invalid pc in InterpreterFallback (pc=0x%08llx) -- halting\n",
                    (unsigned long long)pc);
        should_halt = true;
        jit->HaltExecution();
        return;
    }
    std::uint32_t opcode = 0;
    std::memcpy(&opcode, &img->mem[pc], 4);
    {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: [A64] interpreter fallback at pc=0x%08llx opcode=0x%08x (%zu insns)\n",
                    (unsigned long long)pc, opcode, num_instructions);
    }
    if (opcode == 0) {
        should_halt = true;
        jit->HaltExecution();
        return;
    }
    jit->SetPC(pc + num_instructions * 4);
}

void Pvz2Env64::handle_import_call(std::uint32_t idx) {
    import_calls++;
    const char *name = (idx < img->trampoline_count) ? img->trampoline_names[idx] : "<unknown>";
    ImportHandler h = resolve_import(idx);
    if (!h) {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: [MISSING IMPORT 64] %s -- no A64 handler; stopping guest session (lr=0x%08llx)\n",
                    name, (unsigned long long)jit->GetRegister(30));
        should_halt = true;
        jit->HaltExecution();
        return;
    }
    GuestCall c = make_guest_call();
    h(c);
    jit->SetRegisters(regs64_cache);
    jit->SetSP(c.sp_val);
    if (c.returns) return_to_caller();
}

void Pvz2Env64::return_to_caller() {
    jit->SetPC(jit->GetRegister(30));
}

void Pvz2Env64::CallSVC(std::uint32_t swi) {
    if (swi == 0) {
        halted_by_guest_return = true;
        should_halt = true;
        jit->HaltExecution();
        return;
    }

    if (dex::owns_svc(swi)) {
        ++jni_calls;
        GuestCall call = make_guest_call();
        dex::dispatch_svc(call, swi);
        jit->SetRegisters(regs64_cache);
        jit->SetSP(call.sp_val);
        if (call.returns) return_to_caller();
        return;
    }

    handle_import_call(swi);
}

void Pvz2Env64::ExceptionRaised(Dynarmic::A64::VAddr pc, Dynarmic::A64::Exception exception) {
    std::lock_guard<std::mutex> lg(rt->log_lock);
    std::printf("pvz2: [A64 exception %d] at pc=0x%08llx lr=0x%08llx sp=0x%08llx -- halting\n",
                static_cast<int>(exception), (unsigned long long)pc,
                (unsigned long long)jit->GetRegister(30),
                (unsigned long long)jit->GetSP());
    should_halt = true;
    jit->HaltExecution();
}

void Pvz2Env64::AddTicks(std::uint64_t) {}

std::uint64_t Pvz2Env64::GetTicksRemaining() {
    return (import_calls >= 1000000000) ? 0 : 100000;
}

std::uint64_t Pvz2Env64::GetCNTPCT() {
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

GuestCall Pvz2Env64::make_guest_call() {
    GuestCall c;
    c.img = img;
    c.rt = rt;
    regs64_cache = jit->GetRegisters();
    auto vecs = jit->GetVectors();
    for (size_t i = 0; i < 32; ++i) {
        fpregs64_cache[i] = vecs[i][0];
    }
    c.regs64 = regs64_cache.data();
    c.fpregs64 = fpregs64_cache.data();
    c.sp_val = jit->GetSP();
    c.lr_val = regs64_cache[30];
    c.env = this;
    c.halt_fn = &Pvz2Env64::hook_halt;
    c.note_blocked_fn = &Pvz2Env64::hook_note_blocked;
    c.spawn_thread_fn = &Pvz2Env64::hook_spawn_thread;
    c.join_thread_fn = &Pvz2Env64::hook_join_thread;
    c.call_guest_fn = &Pvz2Env64::hook_call_guest;
    return c;
}

void Pvz2Env64::hook_halt(void *env, const char *why) {
    auto *e = static_cast<Pvz2Env64 *>(env);
    e->should_halt = true;
    e->jit->HaltExecution();
}

void Pvz2Env64::hook_note_blocked(void *) {
}

std::uint32_t Pvz2Env64::hook_spawn_thread(void *, std::uint32_t start, std::uint32_t arg) {
    return spawn_guest_thread_impl(g_runtime, start, arg);
}

std::uint32_t Pvz2Env64::hook_join_thread(void *, std::uint32_t id) {
    return join_guest_thread_impl(g_runtime, id);
}

std::uint32_t Pvz2Env64::hook_call_guest(void *env, std::uint32_t fn, const std::uint32_t *args, int nargs) {
    auto *outer = static_cast<Pvz2Env64 *>(env);
    std::vector<std::uint64_t> args64(nargs);
    for (int i = 0; i < nargs; ++i) args64[i] = args[i];
    return static_cast<std::uint32_t>(call_guest_quiet_args64(outer->img, outer->rt, fn, args64.data(), nargs));
}

std::uint32_t Pvz2Env64::spawn_guest_thread_impl(GuestRuntime *rt, std::uint32_t start_routine, std::uint32_t arg) {
    if (rt != nullptr) {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: [A64] guest pthread_create is not implemented; refusing thread start=0x%08x arg=0x%08x\n",
                    start_routine, arg);
    }
    return 0; /* libc_pthread maps this to EAGAIN; never reports a thread as created. */
}

std::uint32_t Pvz2Env64::join_guest_thread_impl(GuestRuntime *rt, std::uint32_t id) {
    if (rt != nullptr) {
        std::lock_guard<std::mutex> lg(rt->log_lock);
        std::printf("pvz2: [A64] guest pthread_join is unavailable; requested tid=%u\n", id);
    }
    return 0;
}

GuestThreadCtx64::GuestThreadCtx64(pvz2_elf_image_t *img, GuestRuntime *rt, size_t processor_id,
                                   bool count_cycles)
    : jit(make_a64_user_config(rt, &env, processor_id, count_cycles)) {
    env.img = img;
    env.rt = rt;
    env.jit = &jit;
}

GuestThreadCtx64 &main_ctx64(pvz2_elf_image_t *img, GuestRuntime *rt) {
    if (!g_main_ctx64) g_main_ctx64 = std::make_unique<GuestThreadCtx64>(img, rt, 0);
    g_main_ctx64->env.img = img;
    g_main_ctx64->env.rt = rt;
    g_main_ctx64->env.jit = &g_main_ctx64->jit;
    return *g_main_ctx64;
}

void release_main_ctx64() {
    g_main_ctx64.reset();
}

void run_init_array64(pvz2_elf_image_t *img, GuestRuntime *rt) {
    std::uint32_t total = 0;
    for (std::uint32_t k = 0; k < img->module_count; ++k) {
        total += img->modules[k].init_array_count;
    }
    if (total == 0 && img->module_count <= 1) {
        std::printf("pvz2: no .init_array entries (64-bit), skipping\n");
        return;
    }
    std::printf("pvz2: ---- running %u constructor(s) across %u module(s) (64-bit) ----\n",
                total, img->module_count);

    std::uint32_t done = 0;
    for (std::uint32_t k = 0; k < img->module_count; ++k) {
        const pvz2_elf_module_t &m = img->modules[img->init_order[k]];
        for (std::uint32_t i = 0; i < m.init_array_count; ++i) {
            std::uint64_t entry_addr = 0;
            std::memcpy(&entry_addr, &img->mem[m.base + m.init_array_vaddr + i * 8], 8);
            if (i < 3) {
                std::lock_guard<std::mutex> lg(rt->log_lock);
                std::printf("pvz2: [debug-ctor] module '%s' ctor [%u] = 0x%08llx\n",
                            m.name, i, (unsigned long long)entry_addr);
                std::fflush(stdout);
            }
            ++done;
            if (entry_addr == 0 || entry_addr == 0xFFFFFFFFFFFFFFFFull) continue;
            if (pvz2_config()->verbose) {
                std::lock_guard<std::mutex> lg(rt->log_lock);
                std::printf("pvz2: [init_array64 %u/%u] module '%s' ctor #%u at 0x%08llx\n",
                            done, total, m.name, i, (unsigned long long)entry_addr);
                std::fflush(stdout);
            }
            GuestThreadCtx64 &ctx = main_ctx64(img, rt);
            GuestCallSetup64 setup;
            setup.sp = kStackTop;
            setup.lr = img->trampoline_base;
            setup.entry_pc = entry_addr;
            apply_call_setup64(ctx.jit, ctx.env, img, setup);
            run_jit_sliced64(ctx.jit, ctx.env);
        }
    }
}

void run_jni_onload64(pvz2_elf_image_t *img, GuestRuntime *rt) {
    unsigned ran = 0;
    for (std::uint32_t i = 0; i < img->module_count; ++i) {
        const pvz2_elf_module_t &m = img->modules[img->init_order[i]];
        const std::uint64_t entry_addr = pvz2_elf_find_symbol_in(&m, "JNI_OnLoad");
        if (entry_addr == 0) continue;

        std::printf("pvz2: ---- running JNI_OnLoad [%s] at 0x%08llx (64-bit) ----\n",
                    m.name, (unsigned long long)entry_addr);

        GuestThreadCtx64 &ctx = main_ctx64(img, rt);
        GuestCallSetup64 setup;
        setup.x0 = dex::kJavaVmPtrAddr;
        setup.x1 = 0;
        setup.sp = kStackTop;
        setup.lr = img->trampoline_base;
        setup.entry_pc = entry_addr;
        apply_call_setup64(ctx.jit, ctx.env, img, setup);

        run_jit_sliced64(ctx.jit, ctx.env);
        const std::uint64_t ret = ctx.jit.GetRegister(0);
        std::printf("pvz2: JNI_OnLoad [%s] (64-bit) returned 0x%08llx\n",
                    m.name, (unsigned long long)ret);
        ++ran;
    }
    if (ran == 0) std::printf("pvz2: symbol 'JNI_OnLoad' not found in any module (64-bit), skipping\n");
}

void run_export64(pvz2_elf_image_t *img, GuestRuntime *rt, const char *entry_name,
                  std::uint64_t arg2, std::uint64_t arg3) {
    std::uint64_t entry_addr = pvz2_elf_find_symbol(img, entry_name);
    if (entry_addr == 0) {
        std::printf("pvz2: error: exported symbol '%s' not found (64-bit)\n", entry_name);
        return;
    }
    GuestThreadCtx64 &ctx = main_ctx64(img, rt);
    GuestCallSetup64 setup;
    setup.x0 = dex::kJniEnvPtrAddr;
    setup.x1 = 0;
    setup.x2 = arg2;
    setup.x3 = arg3;
    setup.sp = kStackTop;
    setup.lr = img->trampoline_base;
    setup.entry_pc = entry_addr;
    apply_call_setup64(ctx.jit, ctx.env, img, setup);

    auto t0 = std::chrono::steady_clock::now();
    run_jit_sliced64(ctx.jit, ctx.env);
    g_last_call_stats.ms = ms_since(t0);
    g_last_call_stats.import_calls = ctx.env.import_calls;
    g_last_call_stats.jni_calls = ctx.env.jni_calls;
    g_last_call_stats.ticks = ctx.env.ticks_used;
    g_last_call_stats.result = static_cast<std::uint32_t>(ctx.jit.GetRegister(0));
}

void run_guest_call64(pvz2_elf_image_t *img, GuestRuntime *rt, const char *label,
                      std::uint64_t offset, std::uint64_t r0,
                      const std::vector<std::uint64_t> &extra_args, bool per_frame) {
    GuestThreadCtx64 &ctx = main_ctx64(img, rt);
    GuestCallSetup64 setup;
    setup.x0 = r0;
    if (extra_args.size() > 0) setup.x1 = extra_args[0];
    if (extra_args.size() > 1) setup.x2 = extra_args[1];
    if (extra_args.size() > 2) setup.x3 = extra_args[2];
    if (extra_args.size() > 3) setup.x4 = extra_args[3];
    if (extra_args.size() > 4) setup.x5 = extra_args[4];
    if (extra_args.size() > 5) setup.x6 = extra_args[5];
    if (extra_args.size() > 6) setup.x7 = extra_args[6];
    setup.sp = kStackTop;
    for (int i = (int)extra_args.size() - 1; i >= 7; --i) {
        setup.sp -= 8;
        std::uint64_t val = extra_args[i];
        std::memcpy(&img->mem[setup.sp], &val, 8);
    }
    setup.lr = img->trampoline_base;
    setup.entry_pc = img->so_base + offset;
    apply_call_setup64(ctx.jit, ctx.env, img, setup);

    auto t0 = std::chrono::steady_clock::now();
    run_jit_sliced64(ctx.jit, ctx.env);
    g_last_call_stats.ms = ms_since(t0);
    g_last_call_stats.import_calls = ctx.env.import_calls;
    g_last_call_stats.jni_calls = ctx.env.jni_calls;
    g_last_call_stats.ticks = ctx.env.ticks_used;
    g_last_call_stats.result = static_cast<std::uint32_t>(ctx.jit.GetRegister(0));
}

void run_at_offset64(pvz2_elf_image_t *img, GuestRuntime *rt, const char *label,
                     std::uint64_t offset, const std::vector<std::uint64_t> &extra_args,
                     bool per_frame) {
    run_guest_call64(img, rt, label, offset, dex::kJniEnvPtrAddr, extra_args, per_frame);
}

std::uint64_t call_guest_quiet_args64(pvz2_elf_image_t *img, GuestRuntime *rt, std::uint64_t offset,
                                      const std::uint64_t *args, int nargs) {
    GuestThreadCtx64 &ctx = main_ctx64(img, rt);
    GuestCallSetup64 setup;
    if (nargs > 0) setup.x0 = args[0];
    if (nargs > 1) setup.x1 = args[1];
    if (nargs > 2) setup.x2 = args[2];
    if (nargs > 3) setup.x3 = args[3];
    if (nargs > 4) setup.x4 = args[4];
    if (nargs > 5) setup.x5 = args[5];
    if (nargs > 6) setup.x6 = args[6];
    if (nargs > 7) setup.x7 = args[7];
    setup.sp = kStackTop;
    for (int i = nargs - 1; i >= 8; --i) {
        setup.sp -= 8;
        std::uint64_t val = args[i];
        std::memcpy(&img->mem[setup.sp], &val, 8);
    }
    setup.lr = img->trampoline_base;
    setup.entry_pc = img->so_base + offset;
    apply_call_setup64(ctx.jit, ctx.env, img, setup);

    run_jit_sliced64(ctx.jit, ctx.env);
    return ctx.jit.GetRegister(0);
}

} // namespace runtime
} // namespace pvz2native
