/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_ELF32_LOADER_H
#define PVZ2NATIVE_ELF32_LOADER_H

#include <stdint.h>
#include <stddef.h>

#include <pvz2native/elf/elf_loader.h>

#ifdef __cplusplus
extern "C" {
#endif

int pvz2_elf_load(const char *path, uint32_t space_size, pvz2_elf_image_t *out);

uint32_t pvz2_elf32_find_symbol(const pvz2_elf_image_t *img, const char *name);
uint32_t pvz2_elf32_find_symbol_in(const pvz2_elf_module_t *m, const char *name);
const pvz2_elf_module_t *pvz2_elf32_module_for_pc(const pvz2_elf_image_t *img, uint32_t pc);
uint32_t pvz2_elf32_add_trampoline(pvz2_elf_image_t *img, const char *name);
void pvz2_elf32_free(pvz2_elf_image_t *img);

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_ELF32_LOADER_H */
