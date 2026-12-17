// SPDX-License-Identifier: MIT
/* Version-specific game image patching.
 *
 * No gameplay or purchase patches are currently enabled. In particular, this
 * function must never rewrite purchase connectivity checks, receipt verdicts,
 * payment state, or server-validation paths. Offline mods will use a separate,
 * explicit, version-gated resource/behaviour overlay system.
 */

#include <pvz2native/game/patches.h>

#include <cstdio>

namespace pvz2native {

void game_apply_patches(pvz2_elf_image_t *img) {
    if (img == nullptr) return;
    std::printf("pvz2: [patch] no executable patches enabled; purchase and receipt verification remain untouched\n");
}

}  // namespace pvz2native
