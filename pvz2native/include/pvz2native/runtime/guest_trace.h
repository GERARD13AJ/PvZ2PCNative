/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_RUNTIME_GUEST_TRACE_H
#define PVZ2NATIVE_RUNTIME_GUEST_TRACE_H

#include <stdint.h>

#define PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY 64
#define PVZ2_GUEST_TRACE_CRASH_HOOK_NAME_SIZE 40

typedef struct pvz2_guest_trace_crash_state {
    uint32_t version;
    uint32_t total_hooks;
    uint32_t captured_hooks;
    char names[PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY][PVZ2_GUEST_TRACE_CRASH_HOOK_NAME_SIZE];
    uint32_t total[PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY];
    uint32_t traced[PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY];
    uint32_t deduped[PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY];
    uint32_t limit_dropped[PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY];
} pvz2_guest_trace_crash_state;

#ifdef __cplusplus
extern "C" {
#endif

/* M0.8.56: lightweight entry hooks inside a guest build.
 *
 * dynarmic's PreCodeReadHook runs once per instruction when a block is
 * translated. For the addresses in the hook tables it injects a host call
 * before the original instruction, so the hook costs nothing on every other
 * instruction. The host call logs registers, small word windows at r0/r4 and
 * any readable text that r0..r3 point to.
 *
 * M0.8.57: three hook tables, all version-specific and kept in
 * runtime/guest_trace.cpp away from the generic emulator:
 *   - World Keys research hooks (8.8.1 only; active in every log mode since
 *     M0.8.60, each hook capped at 120 with change detection), category WORLDKEYS;
 *   - game action hooks (category GAME, every log mode): functions of the original
 *     game whose argument names the real action (for example the sound event name);
 *     M0.8.60 also loads extra hooks from trace_hooks.txt next to the exe (or
 *     PVZ2_TRACE_HOOKS), under the same version-tag rule;
 *   - probe hooks from the environment variable PVZ2_TRACE_PROBE (comma list of ELF
 *     VAs, max 128; category PROBE) for research without rebuilding. Each probe logs
 *     at most PVZ2_TRACE_PROBE_LIMIT times (default 400). */

/* Called by session.cpp once the build version is known. log_enabled/log_mode
 * come from the event log (PVZ2_EVENT_LOG_*). */
void pvz2_guest_trace_configure(const char *version, int log_enabled, int log_mode);
int pvz2_guest_trace_enabled(void);
void pvz2_guest_trace_summary(void);
/* Copies a fixed, atomic-only World Keys snapshot for the crash minidump. */
void pvz2_guest_trace_crash_snapshot(pvz2_guest_trace_crash_state *out);

/* Looks up an ELF VA (PC - so_base). Returns 1 and fills id on a match. */
int pvz2_guest_trace_lookup(unsigned elf_va, unsigned *out_id);

/* Emits one traced call. regs = r0..r6, lr = link register. m0/m4 are the
 * readable word windows at r0 and r4 (bounded by the caller). texts[i] is the
 * decoded text at r_i (C string, libc++ or EASTL string) or NULL, for i = 0..3;
 * texts[4] is the C++ class name (from the game's own RTTI) of the object r0
 * points to, or NULL. */
void pvz2_guest_trace_event(unsigned id, unsigned so_base, unsigned lr, const unsigned *regs,
                            int nregs, const unsigned *m0, int nm0, const unsigned *m4, int nm4,
                            const char *const *texts);

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_RUNTIME_GUEST_TRACE_H */
