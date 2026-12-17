/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_GAME_PATCHES_H
#define PVZ2NATIVE_GAME_PATCHES_H

#include <pvz2native/elf32/elf32_loader.h>

namespace pvz2native {

/* Entry point kept for the session's initialization sequence.
 *
 * No executable patches are currently enabled. Purchase connectivity,
 * receipts, payment state and validation paths are explicitly out of scope:
 * the runtime does not impersonate a store, generate receipts, or bypass EA
 * verification. A future offline gameplay patch system must be separate,
 * version-fingerprinted, reversible, and must not affect purchase verification.
 */
void game_apply_patches(pvz2_elf_image_t *img);

}  // namespace pvz2native

#endif
