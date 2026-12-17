/* SPDX-License-Identifier: MIT */
#include <pvz2native/elf64/elf64_loader.h>

#ifdef _WIN32
#include <pvz2native/elf/elf_compat.h>
#else
#include <elf.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef EM_AARCH64
#define EM_AARCH64 183
#endif

#ifndef R_AARCH64_NONE
#define R_AARCH64_NONE      0
#define R_AARCH64_ABS64     257
#define R_AARCH64_GLOB_DAT  1025
#define R_AARCH64_JUMP_SLOT 1026
#define R_AARCH64_RELATIVE  1027
#endif

#define PVZ2_MODULE_ALIGN 0x10000ull

static void write32(uint8_t *p, uint32_t v) {
    memcpy(p, &v, 4);
}

static void write64(uint8_t *p, uint64_t v) {
    memcpy(p, &v, 8);
}

static int read_entire_file(const char *path, uint8_t **out_buf, size_t *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "elf64_loader: failed to open '%s'\n", path);
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        return -1;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)size);
    if (!buf) {
        fclose(f);
        return -1;
    }
    if (size > 0 && fread(buf, 1, (size_t)size, f) != (size_t)size) {
        free(buf);
        fclose(f);
        return -1;
    }
    fclose(f);
    *out_buf = buf;
    *out_size = (size_t)size;
    return 0;
}

static int validate_header64(const Elf64_Ehdr *eh, size_t file_size, const char *path) {
    if (file_size < sizeof(Elf64_Ehdr)) {
        fprintf(stderr, "elf64_loader: '%s' is too small for an ELF64 header\n", path);
        return -1;
    }
    if (eh->e_ident[EI_MAG0] != 0x7f ||
        eh->e_ident[EI_MAG1] != 'E' ||
        eh->e_ident[EI_MAG2] != 'L' ||
        eh->e_ident[EI_MAG3] != 'F') {
        fprintf(stderr, "elf64_loader: '%s' is not an ELF file\n", path);
        return -1;
    }
    if (eh->e_ident[EI_CLASS] != ELFCLASS64) {
        fprintf(stderr, "elf64_loader: '%s' is not a 64-bit ELF (class %d)\n", path, eh->e_ident[EI_CLASS]);
        return -1;
    }
    if (eh->e_ident[EI_DATA] != ELFDATA2LSB) {
        fprintf(stderr, "elf64_loader: '%s' is not little-endian\n", path);
        return -1;
    }
    if (eh->e_machine != EM_AARCH64) {
        fprintf(stderr, "elf64_loader: '%s' machine is %u, expected %u (AArch64)\n",
                path, eh->e_machine, EM_AARCH64);
        return -1;
    }
    if (eh->e_type != ET_DYN) {
        fprintf(stderr, "elf64_loader: '%s' type is %u, expected %u (ET_DYN)\n",
                path, eh->e_type, ET_DYN);
        return -1;
    }
    if (eh->e_phoff == 0 || eh->e_phnum == 0 ||
        file_size < eh->e_phoff + (size_t)eh->e_phnum * eh->e_phentsize) {
        fprintf(stderr, "elf64_loader: '%s' program header table out of bounds\n", path);
        return -1;
    }
    return 0;
}

static int peek_load_span64(const char *path, uint64_t *out_span) {
    uint8_t *buf = NULL;
    size_t size = 0;
    if (read_entire_file(path, &buf, &size) != 0) return -1;
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *)buf;
    if (validate_header64(eh, size, path) != 0) {
        free(buf);
        return -1;
    }
    const Elf64_Phdr *phdrs = (const Elf64_Phdr *)(buf + eh->e_phoff);
    uint64_t span = 0;
    for (int i = 0; i < eh->e_phnum; ++i) {
        const Elf64_Phdr *ph = &phdrs[i];
        if (ph->p_type == PT_LOAD) {
            uint64_t end = ph->p_vaddr + ph->p_memsz;
            if (end > span) span = end;
        }
    }
    free(buf);
    *out_span = span;
    return 0;
}

static int map_module64(pvz2_elf_image_t *img, const char *path, uint64_t base,
                        uint32_t index, uint64_t *entry_out) {
    uint8_t *file_buf = NULL;
    size_t file_size = 0;
    if (read_entire_file(path, &file_buf, &file_size) != 0) return -1;
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *)file_buf;
    if (validate_header64(eh, file_size, path) != 0) {
        free(file_buf);
        return -1;
    }

    pvz2_elf_module_t *m = &img->modules[index];
    memset(m, 0, sizeof(*m));
    m->is_64bit = 1;
    m->base = base;

    const Elf64_Phdr *phdrs = (const Elf64_Phdr *)(file_buf + eh->e_phoff);
    uint64_t span = 0, dynamic_vaddr = 0;
    for (int i = 0; i < eh->e_phnum; ++i) {
        const Elf64_Phdr *ph = &phdrs[i];
        if (ph->p_type == PT_LOAD) {
            uint64_t end = ph->p_vaddr + ph->p_memsz;
            if (end > span) span = end;
            if ((ph->p_flags & PF_X) && !(ph->p_flags & PF_W)) {
                if (m->text_vaddr == 0 || ph->p_vaddr < m->text_vaddr) {
                    m->text_vaddr = ph->p_vaddr;
                    m->text_size = ph->p_filesz;
                }
            }
        } else if (ph->p_type == PT_DYNAMIC) {
            dynamic_vaddr = ph->p_vaddr;
        }
    }
    if (dynamic_vaddr == 0) {
        fprintf(stderr, "elf64_loader: '%s' has no PT_DYNAMIC segment\n", path);
        free(file_buf);
        return -1;
    }
    if (base + span > img->mem_size) {
        fprintf(stderr, "elf64_loader: no room for '%s' at 0x%llx (needs 0x%llx, space is 0x%llx)\n",
                path, (unsigned long long)base, (unsigned long long)span, (unsigned long long)img->mem_size);
        free(file_buf);
        return -1;
    }

    for (int i = 0; i < eh->e_phnum; ++i) {
        const Elf64_Phdr *ph = &phdrs[i];
        if (ph->p_type != PT_LOAD) continue;
        memcpy(img->mem + base + ph->p_vaddr, file_buf + ph->p_offset, ph->p_filesz);
    }
    if (strstr(path, "libRFLib") != NULL || strstr(path, "librflib") != NULL) {
        printf("pvz2: [trace] memory mapped executable range for libRFLib64.so at 0x%08llx - 0x%08llx (R+X)\n",
               (unsigned long long)base, (unsigned long long)(base + span));
    }

    m->span = span;
    m->dynamic_vaddr = dynamic_vaddr;

    uint64_t strtab_vaddr = 0, symtab_vaddr = 0, hash_vaddr = 0, soname_off = 0;
    uint64_t init_array_size = 0;
    const Elf64_Dyn *dyn = (const Elf64_Dyn *)(img->mem + base + dynamic_vaddr);
    for (uint32_t i = 0; dyn[i].d_tag != DT_NULL; ++i) {
        switch (dyn[i].d_tag) {
            case DT_STRTAB: strtab_vaddr = dyn[i].d_un.d_val; break;
            case DT_SYMTAB: symtab_vaddr = dyn[i].d_un.d_val; break;
            case DT_HASH:   hash_vaddr   = dyn[i].d_un.d_val; break;
            case DT_SONAME: soname_off   = dyn[i].d_un.d_val; break;
            case DT_INIT:   m->init_vaddr = dyn[i].d_un.d_val; break;
            case DT_INIT_ARRAY:   m->init_array_vaddr = dyn[i].d_un.d_val; break;
            case DT_INIT_ARRAYSZ: init_array_size = dyn[i].d_un.d_val; break;
            default: break;
        }
    }
    if (!strtab_vaddr || !symtab_vaddr) {
        fprintf(stderr, "elf64_loader: '%s' missing DT_STRTAB/DT_SYMTAB\n", path);
        free(file_buf);
        return -1;
    }
    m->dynstr = (const char *)(img->mem + base + strtab_vaddr);
    m->dynsym = img->mem + base + symtab_vaddr;
    m->init_array_count = (uint32_t)(init_array_size / 8u); /* 8 bytes per pointer in 64-bit */

    if (hash_vaddr) {
        const uint32_t *hash = (const uint32_t *)(img->mem + base + hash_vaddr);
        m->dynsym_count = hash[1];
    } else {
        m->dynsym_count = 0;
    }

    const char *soname = soname_off ? (m->dynstr + soname_off) : NULL;
    if (!soname || !*soname) {
        const char *slash = strrchr(path, '/');
        const char *back = strrchr(path, '\\');
        if (back > slash) slash = back;
        soname = slash ? slash + 1 : path;
    }
    snprintf(m->name, sizeof(m->name), "%s", soname);

    if (entry_out) *entry_out = base + eh->e_entry;
    free(file_buf);
    return 0;
}

static uint64_t find_symbol_in_dynsym64(const pvz2_elf_module_t *mod, const char *name) {
    if (mod->dynsym_count == 0 || mod->dynsym == NULL) return 0;
    const Elf64_Sym *syms = (const Elf64_Sym *)mod->dynsym;
    for (uint32_t i = 0; i < mod->dynsym_count; ++i) {
        const Elf64_Sym *sym = &syms[i];
        if (sym->st_shndx == SHN_UNDEF) continue;
        if (sym->st_value == 0) continue;
        const char *sname = mod->dynstr + sym->st_name;
        if (strcmp(sname, name) == 0) {
            return sym->st_value + mod->base;
        }
    }
    return 0;
}

uint64_t pvz2_elf64_find_symbol_in(const pvz2_elf_module_t *mod, const char *name) {
    if (!mod || !name) return 0;
    return find_symbol_in_dynsym64(mod, name);
}

uint64_t pvz2_elf64_find_symbol(const pvz2_elf_image_t *img, const char *name) {
    if (!img || !name) return 0;
    for (uint32_t i = 0; i < img->module_count; ++i) {
        uint64_t addr = find_symbol_in_dynsym64(&img->modules[i], name);
        if (addr != 0) return addr;
    }
    return 0;
}

uint64_t pvz2_elf64_add_trampoline(pvz2_elf_image_t *img, const char *name) {
    if (!img || !name) return 0;
    for (uint32_t i = 0; i < img->trampoline_count; ++i) {
        if (img->trampoline_names[i] && strcmp(img->trampoline_names[i], name) == 0) {
            return img->trampoline_base + (uint64_t)i * 4;
        }
    }
    if (img->trampoline_count >= img->trampoline_capacity) {
        fprintf(stderr, "elf64_loader: trampoline table full (max %u)\n", img->trampoline_capacity);
        return 0;
    }
    uint32_t idx = img->trampoline_count++;
    img->trampoline_names[idx] = strdup(name);

    /* SVC #imm16 -- AArch64 encoding: 0xd4000001 | ((imm16 & 0xffffu) << 5) */
    uint32_t svc_word = 0xd4000001u | ((idx & 0xffffu) << 5);
    write32(img->mem + img->trampoline_base + (uint64_t)idx * 4, svc_word);
    return img->trampoline_base + (uint64_t)idx * 4;
}

int pvz2_elf64_resolve_import(pvz2_elf_image_t *img, const char *name, uint64_t *out_addr) {
    if (!img || !name || !out_addr) return -1;
    uint64_t addr = pvz2_elf64_find_symbol(img, name);
    if (addr != 0) {
        *out_addr = addr;
        return 0;
    }
    uint64_t tramp = pvz2_elf64_add_trampoline(img, name);
    if (tramp == 0) return -1;
    *out_addr = tramp;
    return 0;
}

static int relocate_module64(pvz2_elf_image_t *img, pvz2_elf_module_t *mod) {
    uint64_t rela_vaddr = 0, rela_size = 0, jmprel_vaddr = 0, jmprel_size = 0;
    const Elf64_Dyn *dyn = (const Elf64_Dyn *)(img->mem + mod->base + mod->dynamic_vaddr);
    for (uint32_t k = 0; dyn[k].d_tag != DT_NULL; ++k) {
        switch (dyn[k].d_tag) {
            case DT_RELA:     rela_vaddr   = dyn[k].d_un.d_val; break;
            case DT_RELASZ:   rela_size    = dyn[k].d_un.d_val; break;
            case DT_JMPREL:   jmprel_vaddr = dyn[k].d_un.d_val; break;
            case DT_PLTRELSZ: jmprel_size  = dyn[k].d_un.d_val; break;
            default: break;
        }
    }

    const Elf64_Sym *syms = (const Elf64_Sym *)mod->dynsym;

    struct { uint64_t vaddr; uint64_t size; } tables[2] = {
        {rela_vaddr, rela_size},
        {jmprel_vaddr, jmprel_size}
    };

    for (int t = 0; t < 2; ++t) {
        if (tables[t].vaddr == 0 || tables[t].size == 0) continue;
        const Elf64_Rela *relas = (const Elf64_Rela *)(img->mem + mod->base + tables[t].vaddr);
        uint64_t count = tables[t].size / sizeof(Elf64_Rela);
        for (uint64_t i = 0; i < count; ++i) {
            const Elf64_Rela *rela = &relas[i];
            uint32_t r_type = ELF64_R_TYPE(rela->r_info);
            uint32_t r_sym  = ELF64_R_SYM(rela->r_info);
            uint64_t *target = (uint64_t *)(img->mem + mod->base + rela->r_offset);

            if (r_type == R_AARCH64_NONE) continue;
            if (r_type == R_AARCH64_RELATIVE) {
                uint64_t val = (*target != 0) ? *target : rela->r_addend;
                *target = mod->base + val;
                continue;
            }

            uint64_t sym_addr = 0;
            if (r_sym != 0 && r_sym < mod->dynsym_count) {
                const Elf64_Sym *sym = &syms[r_sym];
                const char *sname = mod->dynstr + sym->st_name;

                if (ELF64_ST_TYPE(sym->st_info) == STT_OBJECT) {
                    sym_addr = pvz2_elf64_find_symbol(img, sname);
                    if (sym_addr == 0) {
                        if (img->data_import_count < 16) {
                            uint32_t didx = img->data_import_count++;
                            img->data_import_names[didx] = strdup(sname);
                            sym_addr = img->trampoline_base + (uint64_t)img->trampoline_capacity * 4 + (uint64_t)didx * 4096;
                            img->data_import_addrs[didx] = sym_addr;
                        } else {
                            fprintf(stderr, "elf64_loader: too many STT_OBJECT imports\n");
                            img->import_overflow = 1;
                            return -1;
                        }
                    }
                } else {
                    int r = pvz2_elf64_resolve_import(img, sname, &sym_addr);
                    if (r != 0) {
                        if (ELF64_ST_BIND(sym->st_info) == STB_WEAK) {
                            sym_addr = 0;
                        } else {
                            img->import_overflow = 1;
                            return -1;
                        }
                    }
                }
            }

            if (r_type == R_AARCH64_GLOB_DAT || r_type == R_AARCH64_JUMP_SLOT || r_type == R_AARCH64_ABS64) {
                *target = sym_addr + rela->r_addend;
            } else {
                fprintf(stderr, "elf64_loader: unhandled relocation type %u in '%s'\n", r_type, mod->name);
                return -1;
            }
        }
    }
    return 0;
}

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int map_dependencies64(pvz2_elf_image_t *img, const char *dir, uint64_t *next_base) {
    /* Reflourished requires libRFLib.so before JNI_OnLoad of libPVZ2.so */
    if (img->module_count > 0) {
        const char *rfl_name = "libRFLib.so";
        char rfl_path[1024];
        snprintf(rfl_path, sizeof(rfl_path), "%s%s", dir, rfl_name);
        if (file_exists(rfl_path)) {
            int idx = -1;
            for (uint32_t j = 0; j < img->module_count; ++j) {
                if (strcmp(img->modules[j].name, rfl_name) == 0) {
                    idx = (int)j;
                    break;
                }
            }
            if (idx < 0 && img->module_count < PVZ2_MAX_MODULES) {
                uint64_t base = (*next_base + PVZ2_MODULE_ALIGN - 1) & ~(PVZ2_MODULE_ALIGN - 1);
                uint32_t index = img->module_count;
                if (map_module64(img, rfl_path, base, index, NULL) == 0) {
                    img->module_count = index + 1;
                    *next_base = base + img->modules[index].span;
                    idx = (int)index;
                    printf("pvz2: [trace] loaded extra dependency libRFLib.so\n");
                }
            }
            if (idx >= 0) {
                pvz2_elf_module_t *m0 = &img->modules[0];
                int already_needed = 0;
                for (uint32_t n = 0; n < m0->needed_count; ++n) {
                    if (m0->needed[n] == (uint32_t)idx) {
                        already_needed = 1;
                        break;
                    }
                }
                if (!already_needed && m0->needed_count < PVZ2_MAX_MODULES) {
                    m0->needed[m0->needed_count++] = (uint32_t)idx;
                }
            }
        }
    }
    for (uint32_t i = 0; i < img->module_count; ++i) {
        pvz2_elf_module_t *m = &img->modules[i];
        const Elf64_Dyn *dyn = (const Elf64_Dyn *)(img->mem + m->base + m->dynamic_vaddr);
        for (uint32_t k = 0; dyn[k].d_tag != DT_NULL; ++k) {
            if (dyn[k].d_tag != DT_NEEDED) continue;
            const char *name = m->dynstr + dyn[k].d_un.d_val;

            int idx = -1;
            for (uint32_t j = 0; j < img->module_count; ++j) {
                if (strcmp(img->modules[j].name, name) == 0) {
                    idx = (int)j;
                    break;
                }
            }

            if (idx < 0) {
                char path[1024];
                snprintf(path, sizeof(path), "%s%s", dir, name);
                if (!file_exists(path)) continue;

                if (img->module_count >= PVZ2_MAX_MODULES) {
                    fprintf(stderr, "elf64_loader: too many modules for '%s'\n", name);
                    return -1;
                }

                uint64_t base = (*next_base + PVZ2_MODULE_ALIGN - 1) & ~(PVZ2_MODULE_ALIGN - 1);
                uint32_t index = img->module_count;
                if (map_module64(img, path, base, index, NULL) != 0) return -1;
                img->module_count = index + 1;
                *next_base = base + img->modules[index].span;
                idx = (int)index;
            }

            if (m->needed_count < PVZ2_MAX_MODULES) {
                m->needed[m->needed_count++] = (uint32_t)idx;
            }
        }
    }
    return 0;
}

static void order_inits64(const pvz2_elf_image_t *img, uint32_t index, uint8_t *state,
                          uint32_t *order, uint32_t *count) {
    if (state[index] != 0) return;
    state[index] = 1;
    const pvz2_elf_module_t *m = &img->modules[index];
    for (uint32_t i = 0; i < m->needed_count; ++i) {
        order_inits64(img, m->needed[i], state, order, count);
    }
    state[index] = 2;
    order[(*count)++] = index;
}

static void sort_init_order64(pvz2_elf_image_t *img) {
    uint8_t state[PVZ2_MAX_MODULES] = {0};
    uint32_t order[PVZ2_MAX_MODULES] = {0};
    uint32_t count = 0;
    for (uint32_t i = 0; i < img->module_count; ++i) {
        order_inits64(img, i, state, order, &count);
    }
    memcpy(img->init_order, order, sizeof(order));
}

int pvz2_elf64_load(const char *path, uint64_t space_size, pvz2_elf_image_t *out) {
    memset(out, 0, sizeof(*out));
    out->is_64bit = 1;

    uint64_t so_span = 0;
    if (peek_load_span64(path, &so_span) != 0) return -1;

    uint64_t trampoline_bytes = (uint64_t)PVZ2_TRAMPOLINE_MAX * 4;
    uint64_t required = PVZ2_SO_BASE + so_span;
    if (required < PVZ2_TRAMPOLINE_BASE + trampoline_bytes) {
        required = PVZ2_TRAMPOLINE_BASE + trampoline_bytes;
    }
    if (space_size < required) {
        fprintf(stderr, "elf64_loader: space_size 0x%llx too small, need at least 0x%llx\n",
                (unsigned long long)space_size, (unsigned long long)required);
        return -1;
    }

    out->mem = (uint8_t *)calloc(1, (size_t)space_size + PVZ2_MEM_GUARD_SLACK);
    if (!out->mem) {
        fprintf(stderr, "elf64_loader: failed to allocate emulated address space\n");
        return -1;
    }
    out->mem_size = space_size;
    out->trampoline_base = PVZ2_TRAMPOLINE_BASE;
    out->trampoline_capacity = PVZ2_TRAMPOLINE_MAX;
    out->trampoline_names = (char **)calloc(PVZ2_TRAMPOLINE_MAX, sizeof(char *));

    out->trampoline_names[0] = strdup("$halt");
    out->trampoline_count = 1;
    write32(out->mem + out->trampoline_base, 0xd4000001u); /* AArch64 SVC #0 */

    uint64_t entry = 0;
    if (map_module64(out, path, PVZ2_SO_BASE, 0, &entry) != 0) {
        pvz2_elf64_free(out);
        return -1;
    }
    out->module_count = 1;
    out->so_entry = entry;

    char dir[1024];
    snprintf(dir, sizeof(dir), "%s", path);
    {
        char *slash = strrchr(dir, '/');
        char *back = strrchr(dir, '\\');
        if (back > slash) slash = back;
        if (slash) slash[1] = '\0';
        else dir[0] = '\0';
    }

    uint64_t next_base = PVZ2_SO_BASE + out->modules[0].span;
    if (map_dependencies64(out, dir, &next_base) != 0) {
        pvz2_elf64_free(out);
        return -1;
    }

    for (uint32_t i = 0; i < out->module_count; ++i) {
        if (relocate_module64(out, &out->modules[i]) != 0) {
            pvz2_elf64_free(out);
            return -1;
        }
    }
    if (out->import_overflow) {
        pvz2_elf64_free(out);
        return -1;
    }

    sort_init_order64(out);

    out->so_base = out->modules[0].base;
    out->so_span = out->modules[0].span;
    out->dynsym  = out->modules[0].dynsym;
    out->dynsym_count = out->modules[0].dynsym_count;
    out->dynstr  = out->modules[0].dynstr;
    out->exidx_vaddr = out->modules[0].exidx_vaddr;
    out->exidx_size  = out->modules[0].exidx_size;
    out->text_vaddr  = out->modules[0].text_vaddr;
    out->text_size   = out->modules[0].text_size;
    out->init_array_vaddr = out->modules[0].init_array_vaddr;
    out->init_array_count = out->modules[0].init_array_count;
    out->images_end = next_base;

    return 0;
}

void pvz2_elf64_free(pvz2_elf_image_t *img) {
    if (!img) return;
    if (img->trampoline_names) {
        for (uint32_t i = 0; i < img->trampoline_count; ++i) {
            free(img->trampoline_names[i]);
        }
        free(img->trampoline_names);
        img->trampoline_names = NULL;
    }
    for (uint32_t i = 0; i < img->data_import_count; ++i) {
        free(img->data_import_names[i]);
        img->data_import_names[i] = NULL;
    }
    if (img->mem) {
        free(img->mem);
        img->mem = NULL;
    }
    memset(img, 0, sizeof(*img));
}

const pvz2_elf_module_t *pvz2_elf64_module_for_pc(const pvz2_elf_image_t *img, uint64_t pc) {
    if (!img || !img->mem) return NULL;
    for (uint32_t i = 0; i < img->module_count; ++i) {
        const pvz2_elf_module_t *m = &img->modules[i];
        if (pc >= m->base && pc < m->base + m->span) {
            return m;
        }
    }
    return NULL;
}
