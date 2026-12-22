/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_GAME_PATCHES_H
#define PVZ2NATIVE_GAME_PATCHES_H

#include <pvz2native/elf32/elf32_loader.h>

namespace pvz2native {

/* Applies the version-fingerprinted offline gameplay repairs (patches.cpp).
 * Must run before the first guest instruction. Purchase connectivity,
 * receipts, payment state and validation paths are explicitly out of scope:
 * the runtime does not impersonate a store, generate receipts, or bypass EA
 * verification. */
void game_apply_patches(pvz2_elf_image_t *img);

}  // namespace pvz2native

#endif
