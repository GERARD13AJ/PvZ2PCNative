/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_ELF_LOADER_H
#define PVZ2NATIVE_ELF_LOADER_H

#include <pvz2native/elf/elf_image.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Inspects the ELF class of the file at path.
 * Returns 1 if 64-bit (ELFCLASS64), 0 if 32-bit (ELFCLASS32), -1 on error. */
int pvz2_elf_is_64bit_file(const char *path);

/* Loads an ELF shared object (either 32-bit ARM or 64-bit AArch64) into the
 * out image structure, mapping any DT_NEEDED dependencies. */
int pvz2_elf_load_any(const char *path, uint64_t space_size, pvz2_elf_image_t *out);

/* Looks up a defined (exported) symbol by name across all mapped modules.
 * Returns the emulated address, or 0 if not found. */
uint64_t pvz2_elf_find_symbol_any(const pvz2_elf_image_t *img, const char *name);
uint64_t pvz2_elf_find_symbol_in_any(const pvz2_elf_module_t *mod, const char *name);

/* Returns the module containing the given emulated program counter (pc), or NULL. */
const pvz2_elf_module_t *pvz2_elf_module_for_pc_any(const pvz2_elf_image_t *img, uint64_t pc);

/* Mints an SVC trampoline for a symbol name and returns its guest address. */
uint64_t pvz2_elf_add_trampoline_any(pvz2_elf_image_t *img, const char *name);

/* Frees the memory allocated by pvz2_elf_load_any. */
void pvz2_elf_free_any(pvz2_elf_image_t *img);

/* M0.8.45: tells the loader which imported names the host implements. With it
 * set, an undefined WEAK symbol that no mapped module defines and the host does
 * not implement is bound to 0 -- exactly what Android's linker does -- instead
 * of to a trampoline that would stop the game when called. Code built with weak
 * imports (libPVZ2's Anzu in-game-ads SDK, absent from the APK's lib set here)
 * tests the address for NULL before calling. NULL query = old behaviour. */
typedef int (*pvz2_host_import_query_fn)(const char *name);
void pvz2_elf_set_host_import_query(pvz2_host_import_query_fn fn);

static inline uint64_t pvz2_elf_find_symbol(const pvz2_elf_image_t *img, const char *name) {
    return pvz2_elf_find_symbol_any(img, name);
}

static inline uint64_t pvz2_elf_find_symbol_in(const pvz2_elf_module_t *mod, const char *name) {
    return pvz2_elf_find_symbol_in_any(mod, name);
}

static inline const pvz2_elf_module_t *pvz2_elf_module_for_pc(const pvz2_elf_image_t *img, uint64_t pc) {
    return pvz2_elf_module_for_pc_any(img, pc);
}

static inline uint64_t pvz2_elf_add_trampoline(pvz2_elf_image_t *img, const char *name) {
    return pvz2_elf_add_trampoline_any(img, name);
}

static inline void pvz2_elf_free(pvz2_elf_image_t *img) {
    pvz2_elf_free_any(img);
}

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_ELF_LOADER_H */
