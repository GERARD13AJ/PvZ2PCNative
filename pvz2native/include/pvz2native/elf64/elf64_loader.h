/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_ELF64_LOADER_H
#define PVZ2NATIVE_ELF64_LOADER_H

#include <pvz2native/elf/elf_image.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Loads and fully relocates an AArch64 (ELF64) ET_DYN .so into a freshly
 * allocated flat buffer. Returns 0 on success.
 * space_size is the total size of the emulated address space to allocate. */
int pvz2_elf64_load(const char *path, uint64_t space_size, pvz2_elf_image_t *out);

/* Looks up a defined (exported) symbol's address in the emulated address
 * space across all mapped modules. Returns 0 if not found. */
uint64_t pvz2_elf64_find_symbol(const pvz2_elf_image_t *img, const char *name);
uint64_t pvz2_elf64_find_symbol_in(const pvz2_elf_module_t *mod, const char *name);

/* The module whose mapped range contains pc, or NULL. */
const pvz2_elf_module_t *pvz2_elf64_module_for_pc(const pvz2_elf_image_t *img, uint64_t pc);

/* Mints an SVC trampoline for a symbol name and returns its guest address. */
uint64_t pvz2_elf64_add_trampoline(pvz2_elf_image_t *img, const char *name);

/* Frees the memory allocated by pvz2_elf64_load. */
void pvz2_elf64_free(pvz2_elf_image_t *img);

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_ELF64_LOADER_H */
