/* SPDX-License-Identifier: MIT */
#include <pvz2native/elf/elf_loader.h>
#include <pvz2native/elf32/elf32_loader.h>
#include <pvz2native/elf64/elf64_loader.h>

#ifdef _WIN32
#include <pvz2native/elf/elf_compat.h>
#else
#include <elf.h>
#endif
#include <stdio.h>
#include <stdlib.h>

int pvz2_elf_is_64bit_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "elf_loader: failed to open '%s'\n", path);
        return -1;
    }
    unsigned char ident[5];
    if (fread(ident, 1, 5, f) != 5) {
        fclose(f);
        fprintf(stderr, "elf_loader: '%s' is too small for ELF identification\n", path);
        return -1;
    }
    fclose(f);
    if (ident[0] != 0x7f || ident[1] != 'E' || ident[2] != 'L' || ident[3] != 'F') {
        fprintf(stderr, "elf_loader: '%s' is not an ELF file\n", path);
        return -1;
    }
    if (ident[4] == ELFCLASS64) return 1;
    if (ident[4] == ELFCLASS32) return 0;
    fprintf(stderr, "elf_loader: '%s' has unknown ELF class %d\n", path, ident[4]);
    return -1;
}

int pvz2_elf_load_any(const char *path, uint64_t space_size, pvz2_elf_image_t *out) {
    int is64 = pvz2_elf_is_64bit_file(path);
    if (is64 < 0) return -1;
    if (is64) {
        return pvz2_elf64_load(path, space_size, out);
    } else {
        return pvz2_elf_load(path, (uint32_t)space_size, out);
    }
}

uint64_t pvz2_elf_find_symbol_any(const pvz2_elf_image_t *img, const char *name) {
    if (!img) return 0;
    if (img->is_64bit) {
        return pvz2_elf64_find_symbol(img, name);
    } else {
        return (uint64_t)pvz2_elf32_find_symbol(img, name);
    }
}

uint64_t pvz2_elf_find_symbol_in_any(const pvz2_elf_module_t *mod, const char *name) {
    if (!mod) return 0;
    if (mod->is_64bit) {
        return pvz2_elf64_find_symbol_in(mod, name);
    } else {
        return (uint64_t)pvz2_elf32_find_symbol_in(mod, name);
    }
}

const pvz2_elf_module_t *pvz2_elf_module_for_pc_any(const pvz2_elf_image_t *img, uint64_t pc) {
    if (!img) return NULL;
    if (img->is_64bit) {
        return pvz2_elf64_module_for_pc(img, pc);
    } else {
        return pvz2_elf32_module_for_pc(img, (uint32_t)pc);
    }
}

uint64_t pvz2_elf_add_trampoline_any(pvz2_elf_image_t *img, const char *name) {
    if (!img) return 0;
    if (img->is_64bit) {
        return pvz2_elf64_add_trampoline(img, name);
    } else {
        return (uint64_t)pvz2_elf32_add_trampoline(img, name);
    }
}

void pvz2_elf_free_any(pvz2_elf_image_t *img) {
    if (!img) return;
    if (img->is_64bit) {
        pvz2_elf64_free(img);
    } else {
        pvz2_elf32_free(img);
    }
}
