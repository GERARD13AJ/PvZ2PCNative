// SPDX-License-Identifier: MIT
/* Version-specific game image patching.
 *
 * Only offline gameplay repairs live here. This file must never rewrite
 * purchase connectivity checks, receipt verdicts, payment state, or
 * server-validation paths.
 *
 * Every patch names one build and lists the original instruction next to each
 * replacement. All originals are compared first; if one differs, nothing is
 * written and the refusal is printed. */

#include <pvz2native/game/patches.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <pvz2native/config.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

namespace pvz2native {
namespace {

struct Word {
    std::uint32_t elf_va;
    std::uint32_t original;
    std::uint32_t replacement;
};

/* Mummy Memory, 13.5.2 (retired from the levels in 6.7.1, code still shipped).
 *
 * A camel's virtual init (vtable +0xd0) must leave byte +0x341 = 1: SetPosition
 * (0xeb375c) runs that init again whenever the byte is 0. The normal camel
 * (0xeb092c) stores it. The touch camel's override (0xeb7938) does not, and it
 * notifies CamelMinigameModule (0x954cb0), which calls SetPosition on the same
 * camel -> init -> notify -> ... without end, on the first frame of the level.
 *
 * The missing store is added at the start of 0xeb7938, where r4 already holds
 * the camel. It takes the place of that one function's stack-canary load; the
 * matching check at the end then compares a register with itself. */
const Word kMummyTouchInit1352[] = {
    {0xeb7954, 0xe59f02d0, 0xe3a00001}, /* ldr r0,[pc,#0x2d0] -> mov  r0, #1            */
    {0xeb7958, 0xe08f0000, 0xe5c40341}, /* add r0, pc, r0     -> strb r0, [r4, #0x341]  */
    {0xeb795c, 0xe5900000, 0xe1a00000}, /* ldr r0, [r0]       -> nop                    */
    {0xeb7960, 0xe5900000, 0xe1a00000}, /* ldr r0, [r0]       -> nop                    */
    {0xeb7964, 0xe50b0014, 0xe1a00000}, /* str r0, [fp,#-0x14]-> nop                    */
    {0xeb7bc0, 0xe1510000, 0xe1510001}, /* cmp r1, r0         -> cmp r1, r1             */
};

/* CamelMinigameModule's handler (0x954cb0) places each new touch camel: position
 * plus a rise delay of CamelSegmentRiseStagger * segment index. It passes them to
 * the generic virtual at +0xf4, whose second argument is a bool now, so the delay
 * is lost, and which announces the camel again to this same handler -> endless
 * recursion. The touch camel's own function for (position, float delay) is
 * 0xeb7d24: it stores the delay and enters the touch rise states 0x12/0x13. The
 * tutorial spawner of this module (0x955840) still calls it for its segments. */
const Word kMummyPlacement1352[] = {
    {0x954fdc, 0xeeb50a40, 0xee102a10}, /* vcmp.f32 s0, #0 -> vmov r2, s0 (delay)  */
    {0x954fe0, 0xeef1fa10, 0xe1a00000}, /* vmrs apsr, fpscr -> nop                 */
    {0x954fe4, 0x13002001, 0xe1a00000}, /* movwne r2, #1    -> nop                 */
    {0x954ff0, 0xe12fff33, 0xeb158b4b}, /* blx r3           -> bl 0xeb7d24         */
};

/* The tutorial of day 7 deals nine cards and the waves forty-five: without it one card has
 * no partner. The game leaves it out when it has been seen; here it always comes. */
const Word kMummyTutorial1352[] = {
    {0x955550, 0x0a000004, 0xea000004}, /* beq 0x955568 -> b 0x955568              */
};

template <unsigned N>
bool apply(pvz2_elf_image_t *img, const char *name, const Word (&words)[N]) {
    std::uint8_t *base = static_cast<std::uint8_t *>(img->mem) + img->so_base;
    for (const Word &w : words) {
        std::uint32_t found = 0;
        if (w.elf_va + 4u <= img->so_span) std::memcpy(&found, base + w.elf_va, 4);
        if (found != w.original) {
            std::printf("pvz2: [patch] %s NOT applied: 0x%x holds %08x, expected %08x\n", name,
                        w.elf_va, found, w.original);
            pvz2_event_log_printf("MOD", "patch_refused", "name=%s va=0x%x found=%08x expected=%08x",
                                  name, w.elf_va, found, w.original);
            return false;
        }
    }
    for (const Word &w : words) std::memcpy(base + w.elf_va, &w.replacement, 4);
    std::printf("pvz2: [patch] %s applied (%u instructions)\n", name, N);
    pvz2_event_log_printf("MOD", "patch_applied", "name=%s words=%u", name, N);
    return true;
}

}  // namespace

void game_apply_patches(pvz2_elf_image_t *img) {
    if (img == nullptr) return;
    /* The touch camel only exists in levels supplied by a hot-package overlay,
     * so an unmodified game keeps every original instruction. */
    const bool is1352 = sym().version != nullptr && std::strstr(sym().version, "13.5.2") != nullptr;
    if (is1352 && pvz2_config()->hotpackage_overlay_dir[0] != '\0') {
        apply(img, "mummy_memory_touch_init", kMummyTouchInit1352);
        apply(img, "mummy_memory_placement", kMummyPlacement1352);
        apply(img, "mummy_memory_tutorial", kMummyTutorial1352);
    } else
        std::printf("pvz2: [patch] no executable patches needed\n");
    std::printf("pvz2: [patch] purchase and receipt verification remain untouched\n");
}

}  // namespace pvz2native
