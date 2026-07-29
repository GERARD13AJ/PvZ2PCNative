/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_RUNTIME_DYNARMIC_CONFIG64_H
#define PVZ2NATIVE_RUNTIME_DYNARMIC_CONFIG64_H

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <dynarmic/interface/A64/a64.h>
#include <dynarmic/interface/A64/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/elf32/elf32_loader.h>
#include <pvz2native/runtime/guest_runtime.h>

namespace pvz2native {
namespace runtime {

class Pvz2Env64 final : public Dynarmic::A64::UserCallbacks {
public:
    pvz2_elf_image_t *img = nullptr;
    GuestRuntime *rt = nullptr;
    Dynarmic::A64::Jit *jit = nullptr;

    std::uint32_t import_calls = 0;
    std::uint32_t jni_calls = 0;
    std::uint64_t ticks_used = 0;
    bool halted_by_guest_return = false;
    bool exited_early = false;
    std::uint32_t exit_retval = 0;
    bool should_halt = false;

    std::uint32_t hot_lo = 0, hot_hi = 0;
    std::uint32_t hot_hits = 0;
    static constexpr std::uint32_t kHotHitCap = 300;
    std::set<std::uint64_t> hot_seen_lrs;

    std::array<std::uint64_t, 31> regs64_cache{};
    std::array<std::uint64_t, 32> fpregs64_cache{};

    bool in_bounds(std::uint64_t vaddr, std::uint32_t size) const {
        return vaddr < img->mem_size && vaddr + size <= img->mem_size;
    }

    void begin_call();

    std::uint8_t MemoryRead8(Dynarmic::A64::VAddr vaddr) override;
    std::uint16_t MemoryRead16(Dynarmic::A64::VAddr vaddr) override;
    std::uint32_t MemoryRead32(Dynarmic::A64::VAddr vaddr) override;
    std::uint64_t MemoryRead64(Dynarmic::A64::VAddr vaddr) override;
    Dynarmic::A64::Vector MemoryRead128(Dynarmic::A64::VAddr vaddr) override;

    void MemoryWrite8(Dynarmic::A64::VAddr vaddr, std::uint8_t value) override;
    void MemoryWrite16(Dynarmic::A64::VAddr vaddr, std::uint16_t value) override;
    void MemoryWrite32(Dynarmic::A64::VAddr vaddr, std::uint32_t value) override;
    void MemoryWrite64(Dynarmic::A64::VAddr vaddr, std::uint64_t value) override;
    void MemoryWrite128(Dynarmic::A64::VAddr vaddr, Dynarmic::A64::Vector value) override;

    bool MemoryWriteExclusive8(Dynarmic::A64::VAddr vaddr, std::uint8_t value, std::uint8_t) override;
    bool MemoryWriteExclusive16(Dynarmic::A64::VAddr vaddr, std::uint16_t value, std::uint16_t) override;
    bool MemoryWriteExclusive32(Dynarmic::A64::VAddr vaddr, std::uint32_t value, std::uint32_t) override;
    bool MemoryWriteExclusive64(Dynarmic::A64::VAddr vaddr, std::uint64_t value, std::uint64_t) override;
    bool MemoryWriteExclusive128(Dynarmic::A64::VAddr vaddr, Dynarmic::A64::Vector value, Dynarmic::A64::Vector) override;

    bool IsReadOnlyMemory(Dynarmic::A64::VAddr vaddr) override;
    std::optional<std::uint32_t> MemoryReadCode(Dynarmic::A64::VAddr vaddr) override;

    void InterpreterFallback(Dynarmic::A64::VAddr pc, size_t num_instructions) override;
    void CallSVC(std::uint32_t swi) override;
    void ExceptionRaised(Dynarmic::A64::VAddr pc, Dynarmic::A64::Exception exception) override;
    void AddTicks(std::uint64_t ticks) override;
    std::uint64_t GetTicksRemaining() override;
    std::uint64_t GetCNTPCT() override;

    GuestCall make_guest_call();

    static void hook_halt(void *env, const char *why);
    static void hook_note_blocked(void *env);
    static std::uint32_t hook_spawn_thread(void *env, std::uint32_t start, std::uint32_t arg);
    static std::uint32_t hook_join_thread(void *env, std::uint32_t id);
    static std::uint32_t hook_call_guest(void *env, std::uint32_t fn, const std::uint32_t *args, int nargs);

    static std::uint32_t spawn_guest_thread_impl(GuestRuntime *rt, std::uint32_t start_routine, std::uint32_t arg);
    static std::uint32_t join_guest_thread_impl(GuestRuntime *rt, std::uint32_t id);

private:
    void note_watch(std::uint64_t vaddr, std::uint32_t size, std::uint64_t value);
    void handle_import_call(std::uint32_t idx);
    void return_to_caller();
};

struct GuestThreadCtx64 {
    Pvz2Env64 env;
    Dynarmic::A64::Jit jit;

    GuestThreadCtx64(pvz2_elf_image_t *img, GuestRuntime *rt, size_t processor_id, bool count_cycles = true);
};

GuestThreadCtx64 &main_ctx64(pvz2_elf_image_t *img, GuestRuntime *rt);
void release_main_ctx64();

void run_init_array64(pvz2_elf_image_t *img, GuestRuntime *rt);
void run_jni_onload64(pvz2_elf_image_t *img, GuestRuntime *rt);
void run_export64(pvz2_elf_image_t *img, GuestRuntime *rt, const char *entry_name,
                  std::uint64_t arg2 = 0, std::uint64_t arg3 = 0);
void run_guest_call64(pvz2_elf_image_t *img, GuestRuntime *rt, const char *label,
                      std::uint64_t offset, std::uint64_t r0,
                      const std::vector<std::uint64_t> &extra_args, bool per_frame = false);
void run_at_offset64(pvz2_elf_image_t *img, GuestRuntime *rt, const char *label,
                     std::uint64_t offset, const std::vector<std::uint64_t> &extra_args,
                     bool per_frame = false);
std::uint64_t call_guest_quiet_args64(pvz2_elf_image_t *img, GuestRuntime *rt, std::uint64_t offset,
                                      const std::uint64_t *args, int nargs);

} // namespace runtime
} // namespace pvz2native

#endif
