/* SPDX-License-Identifier: MIT */
#include <pvz2native/elf32/elf32_loader.h>
#include <pvz2native/elf32/elf32_defs.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h> /* VirtualAlloc: the fastmem address-space window */
void pvz2_crash_set_fastmem_window(const void *base, size_t size); /* diagnostics/crash_handler.cpp */
#endif

/* PVZ2_SO_BASE, PVZ2_TRAMPOLINE_BASE and PVZ2_TRAMPOLINE_MAX are declared in
 * elf32_loader.h so runtime/guest_memmap.h can assert that the harness structures
 * placed between the trampolines and the image do not collide with either. */

/* Gap between consecutive modules. Only alignment matters for correctness --
 * the gap exists so a module's address range is visibly distinct in a log. */
#define PVZ2_MODULE_ALIGN 0x00010000u

/* Undefined symbols of type STT_OBJECT are DATA, not code: the guest reads
 * through them instead of calling them. libPVZ2.so has ten -- __sF,
 * __stack_chk_guard, the three bionic ctype tables (_ctype_, _tolower_tab_,
 * _toupper_tab_) and five OpenSLES SL_IID_* interface ids.
 *
 * Pointing those at an SVC trampoline means the guest reads the instruction
 * word (0xEF0000xx) as if it were the datum. For the ctype tables that
 * silently corrupts every isalpha/isdigit/tolower in the engine, with no
 * error anywhere -- so they get real, writable guest memory instead, which
 * the dependency modules then fill in. */

static uint32_t read32(const uint8_t *p) {
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static void write32(uint8_t *p, uint32_t v) {
    memcpy(p, &v, sizeof(v));
}

/* The module image is a flat allocation, but every metadata walk still needs
 * an explicit upper bound. Use subtraction after checking the start so neither
 * vaddr+size nor a multiplication performed by a caller can wrap. */
static int module_range_ok(const pvz2_elf_module_t *m, uint64_t vaddr, uint64_t size) {
    return m != NULL && vaddr <= m->span && size <= m->span - vaddr;
}

/* A dynamic string is only valid when its offset is inside DT_STRTAB and a
 * terminating NUL occurs before DT_STRSZ. This keeps strcmp/printf away from
 * unrelated bytes in a malformed ELF image. */
static const char *module_string(const pvz2_elf_module_t *m, uint32_t offset) {
    if (m == NULL || m->dynstr == NULL || (uint64_t)offset >= m->dynstr_size) return NULL;
    const char *value = m->dynstr + offset;
    return memchr(value, '\0', (size_t)(m->dynstr_size - offset)) != NULL ? value : NULL;
}

/* GNU hash has no explicit dynsym count. Reconstruct it from the highest
 * non-empty bucket and its terminating chain bit, as ELF readers such as
 * LLVM/LLDB do. Every read is bounded by the mapped PT_LOAD span and a hard
 * symbol/iteration cap: a corrupt hash table must fail quickly, never walk
 * arbitrary memory or loop forever. */
#define PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS (1024u * 1024u)

static int derive_gnu_hash_symbol_count(const uint8_t *memory,
                                        const pvz2_elf_module_t *m,
                                        uint32_t hash_vaddr,
                                        uint32_t *count_out) {
    if (memory == NULL || count_out == NULL || !module_range_ok(m, hash_vaddr, 16u)) {
        fprintf(stderr, "elf32_loader: DT_GNU_HASH header lies outside the mapped module\n");
        return -1;
    }

    const uint8_t *table = memory + m->base + hash_vaddr;
    const uint32_t bucket_count = read32(table + 0);
    const uint32_t symbol_base = read32(table + 4);
    const uint32_t bloom_words = read32(table + 8);
    /* ELF32 uses 32-bit bloom words. Android's linker also requires the word
     * count to be a power of two. Keep dimensions capped before multiplying. */
    if (bucket_count == 0 || bucket_count > PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS ||
        bloom_words == 0 || bloom_words > PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS ||
        (bloom_words & (bloom_words - 1u)) != 0 ||
        symbol_base == 0 || symbol_base > PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS) {
        fprintf(stderr, "elf32_loader: invalid DT_GNU_HASH dimensions "
                        "(buckets=%u symoffset=%u bloom_words=%u)\n",
                bucket_count, symbol_base, bloom_words);
        return -1;
    }

    const uint64_t bloom_bytes = (uint64_t)bloom_words * sizeof(uint32_t);
    const uint64_t buckets_offset = 16u + bloom_bytes;
    const uint64_t buckets_bytes = (uint64_t)bucket_count * sizeof(uint32_t);
    const uint64_t chain_offset = buckets_offset + buckets_bytes;
    if (chain_offset < buckets_offset ||
        !module_range_ok(m, hash_vaddr, chain_offset)) {
        fprintf(stderr, "elf32_loader: DT_GNU_HASH bloom/bucket arrays exceed the mapped module\n");
        return -1;
    }

    const uint64_t chains_vaddr = (uint64_t)hash_vaddr + chain_offset;
    const uint64_t available_chains = (m->span - chains_vaddr) / sizeof(uint32_t);
    const uint64_t capped_chains =
        available_chains < (uint64_t)(PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS - symbol_base)
            ? available_chains
            : (uint64_t)(PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS - symbol_base);

    const uint8_t *buckets = table + buckets_offset;
    uint32_t highest_bucket = 0;
    for (uint32_t i = 0; i < bucket_count; ++i) {
        const uint32_t bucket = read32(buckets + (uint64_t)i * sizeof(uint32_t));
        if (bucket == 0) continue;
        if (bucket < symbol_base || bucket >= PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS ||
            (uint64_t)(bucket - symbol_base) >= capped_chains) {
            fprintf(stderr, "elf32_loader: DT_GNU_HASH bucket %u has invalid symbol index %u\n",
                    i, bucket);
            return -1;
        }
        if (bucket > highest_bucket) highest_bucket = bucket;
    }

    /* No bucket has a chain: the unhashed leading .dynsym entries still count. */
    if (highest_bucket == 0) {
        *count_out = symbol_base;
        return 0;
    }

    uint64_t symbol_index = highest_bucket;
    uint64_t chain_index = (uint64_t)highest_bucket - symbol_base;
    int terminated = 0;
    while (chain_index < capped_chains && symbol_index < PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS) {
        const uint64_t chain_vaddr = chains_vaddr + chain_index * sizeof(uint32_t);
        if (!module_range_ok(m, chain_vaddr, sizeof(uint32_t))) break;
        const uint32_t chain_hash =
            read32(memory + m->base + chain_vaddr);
        ++symbol_index;
        if ((chain_hash & 1u) != 0) {
            terminated = 1;
            break;
        }
        ++chain_index;
    }

    if (!terminated) {
        fprintf(stderr, "elf32_loader: DT_GNU_HASH chain from symbol %u has no bounded terminator\n",
                highest_bucket);
        return -1;
    }

    *count_out = (uint32_t)symbol_index;
    return 0;
}



/* Finds (or creates) the trampoline stub for an imported symbol name and
 * returns its address in the emulated address space. Deliberately shared across
 * modules: libc++_shared.so and libPVZ2.so both import `malloc`, and they must
 * get the SAME stub or memory allocated by one could not be freed by the
 * other. */
static uint32_t get_or_create_trampoline(pvz2_elf_image_t *img, const char *name) {
    for (uint32_t i = 0; i < img->trampoline_count; ++i) {
        if (strcmp(img->trampoline_names[i], name) == 0) {
            return img->trampoline_base + i * 4;
        }
    }
    if (img->trampoline_count >= img->trampoline_capacity) {
        fprintf(stderr, "elf32_loader: trampoline table full (max %u), cannot import '%s' -- "
                "raise PVZ2_TRAMPOLINE_MAX in elf32_loader.h\n", img->trampoline_capacity, name);
        img->import_overflow = 1; /* binds this symbol to 0; see the field's comment */
        return 0;
    }
    uint32_t idx = img->trampoline_count++;
    img->trampoline_names[idx] = strdup(name);
    write32(img->mem + img->trampoline_base + idx * 4, 0xEF000000u | (idx & 0x00FFFFFFu)); /* SVC #idx */
    return img->trampoline_base + idx * 4;
}

/* Public wrapper -- see the header. Deduplication by name is what we want here
 * too: every OpenSL vtable slot gets its own unique name, so each ends up with
 * its own index, which is how the handler knows which method was called. */
uint32_t pvz2_elf32_add_trampoline(pvz2_elf_image_t *img, const char *name) {
    if (img == NULL || name == NULL) return 0;
    return get_or_create_trampoline(img, name);
}

/* Gives an imported DATA symbol its own block of real guest memory (see
 * PVZ2_DATA_IMPORT_BASE). The block starts zeroed; dependency modules fill in
 * the ones whose contents matter. */
static uint32_t get_or_create_data_import(pvz2_elf_image_t *img, const char *name) {
    for (uint32_t i = 0; i < img->data_import_count; ++i) {
        if (strcmp(img->data_import_names[i], name) == 0) {
            return PVZ2_DATA_IMPORT_BASE + i * PVZ2_DATA_IMPORT_SLOT;
        }
    }
    if (img->data_import_count >= PVZ2_DATA_IMPORT_MAX) {
        fprintf(stderr, "elf32_loader: data-import table full (max %u), cannot import '%s' -- "
                "raise PVZ2_DATA_IMPORT_MAX\n", (unsigned)PVZ2_DATA_IMPORT_MAX, name);
        img->import_overflow = 1;
        return 0;
    }
    uint32_t idx = img->data_import_count;
    uint64_t addr = (uint64_t)PVZ2_DATA_IMPORT_BASE +
                    (uint64_t)idx * (uint64_t)PVZ2_DATA_IMPORT_SLOT;
    uint64_t end = addr + (uint64_t)PVZ2_DATA_IMPORT_SLOT;

    /* These slots must remain below both the mapped image and the allocated
     * guest address space. guest_memmap.h also checks the fixed layout at build time. */
    if (addr > UINT32_MAX || end > img->mem_size || end > PVZ2_SO_BASE) {
        fprintf(stderr,
                "elf32_loader: data-import guest-memory range overflow for '%s' "
                "(0x%llx..0x%llx, mem_size=0x%llx)\n",
                name,
                (unsigned long long)addr,
                (unsigned long long)end,
                (unsigned long long)img->mem_size);
        img->import_overflow = 1;
        return 0;
    }

    char *owned_name = strdup(name);
    if (owned_name == NULL) {
        fprintf(stderr, "elf32_loader: out of memory recording data import '%s'\n", name);
        img->import_overflow = 1;
        return 0;
    }

    img->data_import_names[idx] = owned_name;
    img->data_import_addrs[idx] = addr;
    img->data_import_count = idx + 1;
    return (uint32_t)addr;
}

/* --- symbol resolution ------------------------------------------------------ */

/* A defined symbol of this name in this module, or 0. */
static uint32_t module_lookup(const pvz2_elf_module_t *m, const char *name) {
    const Elf32_Sym *syms = (const Elf32_Sym *)m->dynsym;
    for (uint32_t i = 1; i < m->dynsym_count; ++i) { /* index 0 is the null symbol */
        if (syms[i].st_shndx == SHN_UNDEF) continue;
        const char *symbol_name = module_string(m, syms[i].st_name);
        if (symbol_name != NULL && strcmp(symbol_name, name) == 0) {
            return (uint32_t)(m->base + syms[i].st_value);
        }
    }
    return 0;
}

/* See pvz2_elf_set_host_import_query in elf_loader.h. */
static pvz2_host_import_query_fn g_host_import_query = NULL;

void pvz2_elf_set_host_import_query(pvz2_host_import_query_fn fn) { g_host_import_query = fn; }

/* Resolves a symbol reference (relocation target) to an address in the emulated
 * address space: the referencing module's own definition, else a definition
 * exported by any other mapped module, else a host trampoline (code) or a block
 * of guest memory (data).
 *
 * `cache` memoises by symbol index. Without it this is the boot's worst hot
 * spot: libPVZ2.so has ~13000 symbol-bearing relocations over 514 distinct
 * undefined symbols, and every one of them would re-scan ~9600 dynamic symbols
 * across the module set. */
static uint32_t resolve_symbol(pvz2_elf_image_t *img, uint32_t mod_index, uint32_t symidx,
                               uint32_t *cache) {
    const pvz2_elf_module_t *m = &img->modules[mod_index];
    if (symidx >= m->dynsym_count) {
        fprintf(stderr, "elf32_loader: relocation references symbol index %u outside %s dynsym (%u)\n",
                symidx, m->name, m->dynsym_count);
        img->import_overflow = 1;
        return 0;
    }
    const Elf32_Sym *sym = (const Elf32_Sym *)(m->dynsym) + symidx;
    if (sym->st_shndx != SHN_UNDEF) {
        return (uint32_t)(m->base + sym->st_value);
    }
    if (cache != NULL && cache[symidx] != 0) {
        return cache[symidx];
    }

    const char *name = module_string(m, sym->st_name);
    if (name == NULL) {
        fprintf(stderr, "elf32_loader: symbol %u in %s has an invalid DT_STRTAB offset\n",
                symidx, m->name);
        img->import_overflow = 1;
        return 0;
    }
    uint32_t addr = 0;
    for (uint32_t j = 0; j < img->module_count && addr == 0; ++j) {
        if (j == mod_index) continue;
        addr = module_lookup(&img->modules[j], name);
    }
    if (addr == 0 && (sym->st_info >> 4) == 2 /* STB_WEAK */ &&
        ELF32_ST_TYPE(sym->st_info) != STT_OBJECT && /* data imports are served separately */
        g_host_import_query != NULL && !g_host_import_query(name)) {
        /* Unresolved weak reference: 0, as bionic's linker binds it. Not
         * cached (0 means "not cached"); one log line per relocation that names
         * it, which is a handful for each such symbol. */
        printf("elf32_loader: weak symbol '%s' in %s: no module defines it and the host does "
               "not implement it -- bound to 0, as Android's linker does\n", name, m->name);
        return 0;
    }
    if (addr == 0) {
        addr = (ELF32_ST_TYPE(sym->st_info) == STT_OBJECT)
                   ? get_or_create_data_import(img, name)
                   : get_or_create_trampoline(img, name);
    }
    if (cache != NULL) cache[symidx] = addr;
    return addr;
}

static int apply_relocations(pvz2_elf_image_t *img, uint32_t mod_index, uint32_t rel_vaddr,
                              uint32_t rel_size, uint32_t *cache) {
    if (rel_vaddr == 0 && rel_size == 0) return 0;
    pvz2_elf_module_t *m = &img->modules[mod_index];
    if (rel_vaddr == 0 || rel_size == 0 ||
        (rel_size % sizeof(Elf32_Rel)) != 0 ||
        !module_range_ok(m, rel_vaddr, rel_size)) {
        fprintf(stderr, "elf32_loader: %s has an invalid relocation table range\n", m->name);
        return -1;
    }
    const uint32_t base = (uint32_t)m->base;
    const Elf32_Rel *rel = (const Elf32_Rel *)(img->mem + base + rel_vaddr);
    uint32_t count = rel_size / (uint32_t)sizeof(Elf32_Rel);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t type = ELF32_R_TYPE(rel[i].r_info);
        uint32_t symidx = ELF32_R_SYM(rel[i].r_info);
        if (!module_range_ok(m, rel[i].r_offset, sizeof(uint32_t))) {
            fprintf(stderr, "elf32_loader: %s relocation %u target 0x%08x is outside its image\n",
                    m->name, i, rel[i].r_offset);
            return -1;
        }
        uint8_t *target = img->mem + base + rel[i].r_offset;

        switch (type) {
            case R_ARM_RELATIVE: {
                uint32_t addend = read32(target);
                write32(target, addend + base);
                break;
            }
            case R_ARM_ABS32: {
                uint32_t addend = read32(target);
                uint32_t sym_addr = resolve_symbol(img, mod_index, symidx, cache);
                if (img->import_overflow) return -1;
                write32(target, addend + sym_addr);
                break;
            }
            case R_ARM_REL32: {
                uint32_t addend = read32(target);
                uint32_t sym_addr = resolve_symbol(img, mod_index, symidx, cache);
                if (img->import_overflow) return -1;
                write32(target, addend + sym_addr - (base + rel[i].r_offset));
                break;
            }
            case R_ARM_GLOB_DAT:
            case R_ARM_JUMP_SLOT: {
                uint32_t sym_addr = resolve_symbol(img, mod_index, symidx, cache);
                if (img->import_overflow) return -1;
                write32(target, sym_addr);
                break;
            }
            case R_ARM_COPY:
                fprintf(stderr, "elf32_loader: unsupported R_ARM_COPY relocation in %s\n", m->name);
                return -1;
            default:
                fprintf(stderr, "elf32_loader: unhandled relocation type %u in %s at offset 0x%08x\n",
                        type, m->name, rel[i].r_offset);
                return -1;
        }
    }
    return 0;
}

/* --- mapping ---------------------------------------------------------------- */

/* Reads a whole file. Caller frees. */
static uint8_t *read_file(const char *path, long *size_out) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (file_size <= 0) {
        fclose(f);
        return NULL;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)file_size);
    if (!buf || fread(buf, 1, (size_t)file_size, f) != (size_t)file_size) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *size_out = file_size;
    return buf;
}

static int validate_header(const Elf32_Ehdr *eh, long file_size, const char *path) {
    if ((size_t)file_size < sizeof(Elf32_Ehdr) ||
        eh->e_ident[EI_MAG0] != 0x7f || eh->e_ident[EI_MAG1] != 'E' ||
        eh->e_ident[EI_MAG2] != 'L' || eh->e_ident[EI_MAG3] != 'F') {
        fprintf(stderr, "elf32_loader: '%s' is not an ELF file\n", path);
        return -1;
    }
    if (eh->e_ident[EI_CLASS] != ELFCLASS32 || eh->e_ident[EI_DATA] != ELFDATA2LSB ||
        eh->e_machine != EM_ARM) {
        fprintf(stderr, "elf32_loader: '%s' is not a 32-bit ARM ELF (class=%d machine=%d)\n",
                path, eh->e_ident[EI_CLASS], eh->e_machine);
        return -1;
    }
    if (eh->e_type != ET_DYN && eh->e_type != ET_EXEC) {
        fprintf(stderr, "elf32_loader: '%s' has unsupported e_type %d\n", path, eh->e_type);
        return -1;
    }
    return 0;
}

/* The highest (vaddr + memsz) among a file's PT_LOAD segments, i.e. how much
 * address space mapping it will need -- read WITHOUT pulling the whole file in.
 *
 * pvz2_elf_load has to know this before it can allocate the address space, and
 * it used to get it by calling read_file() and throwing the buffer away, then
 * map_module() read the same file again from scratch. That is 18MB read twice for
 * 4.5.2 and 30MB twice for 9.6.1, on every single launch, to learn one number
 * that lives in the first few hundred bytes.
 *
 * Returns 0 on success. Diagnostics match read_file/validate_header so a bad file
 * reports the same way whichever path notices first. */
static int peek_load_span(const char *path, uint32_t *span_out) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "elf32_loader: cannot open '%s'\n", path);
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    long file_size = ftell(f);

    Elf32_Ehdr eh;
    if (fseek(f, 0, SEEK_SET) != 0 || fread(&eh, 1, sizeof(eh), f) != sizeof(eh) ||
        validate_header(&eh, file_size, path) != 0) {
        fclose(f);
        return -1;
    }

    const uint64_t phdr_bytes = (uint64_t)eh.e_phnum * sizeof(Elf32_Phdr);
    if (eh.e_phnum == 0 || eh.e_phentsize != sizeof(Elf32_Phdr) ||
        eh.e_phoff > (uint64_t)file_size ||
        phdr_bytes > (uint64_t)file_size - eh.e_phoff) {
        fprintf(stderr, "elf32_loader: '%s' has no usable program headers\n", path);
        fclose(f);
        return -1;
    }
    Elf32_Phdr *phdrs = (Elf32_Phdr *)malloc(phdr_bytes);
    if (!phdrs || fseek(f, (long)eh.e_phoff, SEEK_SET) != 0 ||
        fread(phdrs, 1, phdr_bytes, f) != phdr_bytes) {
        free(phdrs);
        fclose(f);
        fprintf(stderr, "elf32_loader: '%s' has a truncated program header table\n", path);
        return -1;
    }
    fclose(f);

    uint32_t span = 0;
    for (int i = 0; i < eh.e_phnum; ++i) {
        if (phdrs[i].p_type != PT_LOAD) continue;
        const Elf32_Phdr *ph = &phdrs[i];
        const uint64_t end = (uint64_t)ph->p_vaddr + ph->p_memsz;
        if (ph->p_filesz > ph->p_memsz ||
            ph->p_offset > (uint64_t)file_size ||
            ph->p_filesz > (uint64_t)file_size - ph->p_offset ||
            end > UINT32_MAX) {
            fprintf(stderr, "elf32_loader: '%s' has an invalid PT_LOAD segment\n", path);
            free(phdrs);
            return -1;
        }
        if ((uint32_t)end > span) span = (uint32_t)end;
    }
    free(phdrs);
    *span_out = span;
    return 0;
}

/* Maps one shared object at `base` and fills in modules[index]. Does NOT
 * relocate -- every module must be mapped before any is relocated, or a
 * cross-module reference would resolve to a host trampoline instead of the real
 * code. Returns 0 on success. */
static int map_module(pvz2_elf_image_t *img, const char *path, uint32_t base, uint32_t index,
                      uint32_t *entry_out) {
    long file_size = 0;
    uint8_t *file_buf = read_file(path, &file_size);
    if (!file_buf) {
        fprintf(stderr, "elf32_loader: cannot read '%s'\n", path);
        return -1;
    }
    const Elf32_Ehdr *eh = (const Elf32_Ehdr *)file_buf;
    if (validate_header(eh, file_size, path) != 0) {
        free(file_buf);
        return -1;
    }

    pvz2_elf_module_t *m = &img->modules[index];
    memset(m, 0, sizeof(*m));
    m->is_64bit = 0;
    m->base = base;

    const uint64_t phdr_bytes = (uint64_t)eh->e_phnum * sizeof(Elf32_Phdr);
    if (eh->e_phnum == 0 || eh->e_phentsize != sizeof(Elf32_Phdr) ||
        eh->e_phoff > (uint64_t)file_size ||
        phdr_bytes > (uint64_t)file_size - eh->e_phoff) {
        fprintf(stderr, "elf32_loader: '%s' has an invalid program-header table\n", path);
        free(file_buf);
        return -1;
    }
    const Elf32_Phdr *phdrs = (const Elf32_Phdr *)(file_buf + eh->e_phoff);
    uint32_t span = 0, dynamic_vaddr = 0, dynamic_size = 0;
    for (int i = 0; i < eh->e_phnum; ++i) {
        const Elf32_Phdr *ph = &phdrs[i];
        if (ph->p_type == PT_LOAD) {
            const uint64_t end64 = (uint64_t)ph->p_vaddr + ph->p_memsz;
            if (ph->p_filesz > ph->p_memsz ||
                ph->p_offset > (uint64_t)file_size ||
                ph->p_filesz > (uint64_t)file_size - ph->p_offset || end64 > UINT32_MAX) {
                fprintf(stderr, "elf32_loader: '%s' has an invalid PT_LOAD segment\n", path);
                free(file_buf);
                return -1;
            }
            uint32_t end = (uint32_t)end64;
            if (end > span) span = end;
            /* Executable and not writable: the range the JIT may treat as
             * constant (see text_vaddr in the header). Modules have exactly one
             * such segment in practice, but a union is taken rather than assumed
             * so a split layout degrades into a bigger-but-still-correct range
             * instead of silently covering only part of .text. */
            if ((ph->p_flags & PF_X) != 0 && (ph->p_flags & PF_W) == 0) {
                uint32_t lo = ph->p_vaddr;
                uint32_t hi = end;
                if (m->text_size == 0) {
                    m->text_vaddr = lo;
                    m->text_size = hi - lo;
                } else {
                    if (lo < m->text_vaddr) {
                        m->text_size += m->text_vaddr - lo;
                        m->text_vaddr = lo;
                    }
                    if (hi > m->text_vaddr + m->text_size) {
                        m->text_size = hi - m->text_vaddr;
                    }
                }
            }
        } else if (ph->p_type == PT_ARM_EXIDX) {
            /* The ARM exception index table. dl_unwind_find_exidx needs its
             * address and entry count to unwind C++ exceptions; without them
             * a throw cannot find its handler. */
            m->exidx_vaddr = ph->p_vaddr;
            m->exidx_size = ph->p_filesz;
        } else if (ph->p_type == PT_DYNAMIC) {
            dynamic_vaddr = ph->p_vaddr;
            dynamic_size = ph->p_memsz;
        }
    }
    if (dynamic_vaddr == 0 || dynamic_size < sizeof(Elf32_Dyn) ||
        dynamic_size % sizeof(Elf32_Dyn) != 0) {
        fprintf(stderr, "elf32_loader: '%s' has no usable PT_DYNAMIC segment\n", path);
        free(file_buf);
        return -1;
    }
    if ((uint64_t)base + span > img->mem_size) {
        fprintf(stderr, "elf32_loader: no room for '%s' at 0x%08x (needs 0x%x, space is 0x%08x)\n",
                path, base, span, img->mem_size);
        free(file_buf);
        return -1;
    }

    for (int i = 0; i < eh->e_phnum; ++i) {
        const Elf32_Phdr *ph = &phdrs[i];
        if (ph->p_type != PT_LOAD) continue;
        memcpy(img->mem + base + ph->p_vaddr, file_buf + ph->p_offset, ph->p_filesz);
        /* remaining bytes up to p_memsz (BSS) are already zero from calloc */
    }

    m->span = span;
    m->dynamic_vaddr = dynamic_vaddr;
    m->dynamic_size = dynamic_size;
    if (!module_range_ok(m, dynamic_vaddr, dynamic_size)) {
        fprintf(stderr, "elf32_loader: '%s' PT_DYNAMIC lies outside its PT_LOAD image\n", path);
        free(file_buf);
        return -1;
    }

    /* Walk PT_DYNAMIC for the pieces needed to look symbols up. Relocation
     * tables are re-read later, once every module is mapped. */
    uint32_t strtab_vaddr = 0, symtab_vaddr = 0, hash_vaddr = 0;
    uint32_t gnu_hash_vaddr = 0, soname_off = 0, strtab_size = 0;
    uint32_t syment_size = sizeof(Elf32_Sym), init_array_size = 0;
    const Elf32_Dyn *dyn = (const Elf32_Dyn *)(img->mem + base + dynamic_vaddr);
    const uint32_t dyn_count = dynamic_size / (uint32_t)sizeof(Elf32_Dyn);
    int found_dynamic_null = 0;
    for (uint32_t i = 0; i < dyn_count; ++i) {
        if (dyn[i].d_tag == DT_NULL) {
            found_dynamic_null = 1;
            break;
        }
        switch (dyn[i].d_tag) {
            case DT_STRTAB: strtab_vaddr = dyn[i].d_un.d_val; break;
            case DT_STRSZ:  strtab_size  = dyn[i].d_un.d_val; break;
            case DT_SYMTAB: symtab_vaddr = dyn[i].d_un.d_val; break;
            case DT_SYMENT: syment_size  = dyn[i].d_un.d_val; break;
            case DT_HASH:   hash_vaddr   = dyn[i].d_un.d_val; break;
            case DT_GNU_HASH: gnu_hash_vaddr = dyn[i].d_un.d_val; break;
            case DT_SONAME: soname_off   = dyn[i].d_un.d_val; break;
            case DT_INIT:   m->init_vaddr = dyn[i].d_un.d_val; break;
            case DT_INIT_ARRAY:   m->init_array_vaddr = dyn[i].d_un.d_val; break;
            case DT_INIT_ARRAYSZ: init_array_size = dyn[i].d_un.d_val; break;
            default: break;
        }
    }
    if (!found_dynamic_null) {
        fprintf(stderr, "elf32_loader: '%s' PT_DYNAMIC has no bounded DT_NULL entry\n", path);
        free(file_buf);
        return -1;
    }
    if (!strtab_vaddr || !symtab_vaddr || !strtab_size ||
        syment_size != sizeof(Elf32_Sym) ||
        !module_range_ok(m, strtab_vaddr, strtab_size)) {
        fprintf(stderr, "elf32_loader: '%s' has invalid DT_STRTAB/DT_STRSZ/DT_SYMTAB/DT_SYMENT\n", path);
        free(file_buf);
        return -1;
    }
    m->dynstr = (const char *)(img->mem + base + strtab_vaddr);
    m->dynstr_size = strtab_size;
    m->dynsym = img->mem + base + symtab_vaddr;
    if ((init_array_size % sizeof(uint32_t)) != 0 ||
        (init_array_size != 0 &&
         !module_range_ok(m, (uint32_t)m->init_array_vaddr, init_array_size))) {
        fprintf(stderr, "elf32_loader: '%s' has an invalid DT_INIT_ARRAY range\n", path);
        free(file_buf);
        return -1;
    }
    m->init_array_count = init_array_size / sizeof(uint32_t);

    if (hash_vaddr) {
        if (!module_range_ok(m, hash_vaddr, 8u)) {
            fprintf(stderr, "elf32_loader: '%s' DT_HASH header lies outside its PT_LOAD image\n", path);
            free(file_buf);
            return -1;
        }
        m->dynsym_count = read32(img->mem + base + hash_vaddr + 4u);
        if (m->dynsym_count == 0 || m->dynsym_count > PVZ2_ELF32_MAX_GNU_HASH_SYMBOLS) {
            fprintf(stderr, "elf32_loader: '%s' has an invalid DT_HASH symbol count %u\n",
                    path, m->dynsym_count);
            free(file_buf);
            return -1;
        }
    } else if (gnu_hash_vaddr) {
        if (derive_gnu_hash_symbol_count(img->mem, m, gnu_hash_vaddr, &m->dynsym_count) != 0) {
            fprintf(stderr, "elf32_loader: '%s' has an invalid DT_GNU_HASH table\n", path);
            free(file_buf);
            return -1;
        }
        fprintf(stderr, "elf32_loader: '%s' GNU hash resolved %u dynamic symbols\n",
                path, m->dynsym_count);
    } else {
        fprintf(stderr, "elf32_loader: '%s' has neither DT_HASH nor DT_GNU_HASH\n", path);
        free(file_buf);
        return -1;
    }

    if (!module_range_ok(m, symtab_vaddr,
                         (uint64_t)m->dynsym_count * sizeof(Elf32_Sym))) {
        fprintf(stderr, "elf32_loader: '%s' dynamic symbol table exceeds its PT_LOAD image\n", path);
        free(file_buf);
        return -1;
    }

    /* Name: DT_SONAME if present, else the filename. */
    const char *soname = soname_off ? module_string(m, soname_off) : NULL;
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

/* --- DT_NEEDED discovery ----------------------------------------------------- */

static int module_index_by_name(const pvz2_elf_image_t *img, const char *name) {
    for (uint32_t i = 0; i < img->module_count; ++i) {
        if (strcmp(img->modules[i].name, name) == 0) return (int)i;
    }
    return -1;
}

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* Maps every DT_NEEDED library that ships beside the main .so, transitively.
 * `dir` is the main .so's directory including its trailing separator.
 *
 * Returns 0, or -1 if a library that IS shipped could not be mapped. Only one
 * thing is skipped quietly: a DT_NEEDED name with no file beside the .so, which
 * is every system library and is answered by the host shims. Anything else is
 * fatal -- see PVZ2_MAX_MODULES for why continuing is worse than refusing. */
static int map_dependencies(pvz2_elf_image_t *img, const char *dir, uint32_t *next_base) {
    /* Breadth-first over the mapped set: index `i` walks modules that exist,
     * appending any new ones it needs, so transitive dependencies are picked up
     * without recursion. */
    for (uint32_t i = 0; i < img->module_count; ++i) {
        pvz2_elf_module_t *m = &img->modules[i];
        const Elf32_Dyn *dyn = (const Elf32_Dyn *)(img->mem + m->base + m->dynamic_vaddr);
        const uint32_t dyn_count = (uint32_t)(m->dynamic_size / sizeof(Elf32_Dyn));
        int found_dynamic_null = 0;
        for (uint32_t k = 0; k < dyn_count; ++k) {
            if (dyn[k].d_tag == DT_NULL) {
                found_dynamic_null = 1;
                break;
            }
            if (dyn[k].d_tag != DT_NEEDED) continue;
            const char *name = module_string(m, dyn[k].d_un.d_val);
            if (name == NULL) {
                fprintf(stderr, "elf32_loader: %s has an invalid DT_NEEDED string offset\n", m->name);
                return -1;
            }

            int idx = module_index_by_name(img, name);
            if (idx < 0) {
                char path[1024];
                snprintf(path, sizeof(path), "%s%s", dir, name);
                if (!file_exists(path)) {
                    /* The normal case for libc.so, libm.so, libGLESv2.so and the
                     * rest of the system libraries: not shipped, and answered by
                     * the host shim layer instead. */
                    continue;
                }
                if (img->module_count >= PVZ2_MAX_MODULES) {
                    fprintf(stderr, "elf32_loader: '%s' needs '%s', but the module table is full "
                            "(%u mapped, max %u) -- raise PVZ2_MAX_MODULES in elf32_loader.h\n",
                            m->name, name, img->module_count, (unsigned)PVZ2_MAX_MODULES);
                    return -1;
                }
                uint32_t base = (*next_base + PVZ2_MODULE_ALIGN - 1) & ~(PVZ2_MODULE_ALIGN - 1);
                uint32_t index = img->module_count;
                if (map_module(img, path, base, index, NULL) != 0) {
                    fprintf(stderr, "elf32_loader: '%s' needs '%s', which ships at '%s' but could "
                            "not be mapped (see the error above)\n", m->name, name, path);
                    return -1;
                }
                img->module_count = index + 1;
                *next_base = base + img->modules[index].span;
                idx = (int)index;
                printf("elf32_loader:   dependency '%s' mapped at 0x%08x..0x%08x (%u KB, %u exports)\n",
                       img->modules[index].name, base, base + img->modules[index].span,
                       img->modules[index].span >> 10, img->modules[index].dynsym_count);
                /* map_module may have reallocated nothing, but `m` points into
                 * img->modules which is a fixed array -- still valid. dyn/name
                 * point into img->mem, which never moves either. */
            }
            /* needed[] is PVZ2_MAX_MODULES long and idx is a mapped module, so
             * this can only fill up if one DT_NEEDED name is listed repeatedly.
             * Dropping a duplicate costs nothing: it is used for constructor
             * ordering, where an edge already recorded says the same thing. */
            if (m->needed_count < PVZ2_MAX_MODULES) {
                m->needed[m->needed_count++] = (uint32_t)idx;
            }
        }
        if (!found_dynamic_null) {
            fprintf(stderr, "elf32_loader: %s PT_DYNAMIC lost its DT_NULL terminator\n", m->name);
            return -1;
        }
    }
    return 0;
}

/* --- constructor ordering ---------------------------------------------------- */

/* Post-order over DT_NEEDED: a module is appended only after everything it
 * depends on, so libc++_shared's constructors run before libPVZ2's. */
static void order_inits(const pvz2_elf_image_t *img, uint32_t index, uint8_t *state,
                        uint32_t *order, uint32_t *count) {
    if (state[index] != 0) return; /* done, or on the stack (a cycle) */
    state[index] = 1;
    const pvz2_elf_module_t *m = &img->modules[index];
    for (uint32_t i = 0; i < m->needed_count; ++i) {
        order_inits(img, m->needed[i], state, order, count);
    }
    state[index] = 2;
    order[(*count)++] = index;
}

/* --- public API -------------------------------------------------------------- */

int pvz2_elf_load(const char *path, uint32_t space_size, pvz2_elf_image_t *out) {
    memset(out, 0, sizeof(*out));
    out->is_64bit = 0;

    /* Peek at the main image's span before allocating, so "space too small" is
     * still reported up front rather than as a failed mapping. Headers only --
     * map_module reads the file properly a moment later. */
    uint32_t so_span = 0;
    if (peek_load_span(path, &so_span) != 0) return -1;

    uint32_t trampoline_bytes = PVZ2_TRAMPOLINE_MAX * 4;
    uint32_t required = PVZ2_SO_BASE + so_span;
    if (required < PVZ2_TRAMPOLINE_BASE + trampoline_bytes) {
        required = PVZ2_TRAMPOLINE_BASE + trampoline_bytes;
    }
    if (space_size < required) {
        fprintf(stderr, "elf32_loader: space_size 0x%08x too small, need at least 0x%08x\n",
                space_size, required);
        return -1;
    }

    /* One page of slack past mem_size. The JIT reaches guest memory through a
     * page table (see build_page_table in dynarmic_config.cpp), which resolves an
     * access to `mem + vaddr` and reads the full width from there without
     * re-checking the end of the buffer -- so an unaligned 8-byte load in the
     * very last guest page would read a few bytes past the allocation. The
     * slack absorbs that; mem_size still describes the addressable space. */
#if defined(_WIN32)
    /* M0.8.46: reserve the whole 32-bit range (plus slack for a wide access at
     * 0xFFFFFFFF) and commit only what calloc used to give us. Reserved pages
     * cost no memory; committed ones are zero-filled like calloc. A guest
     * address past the committed part then faults instead of reaching some
     * other host allocation, which is the contract dynarmic fastmem relies on
     * (see build_page_table in dynarmic_config.cpp). */
    {
        const SIZE_T window = ((SIZE_T)1 << 32) + 0x10000u;
        uint8_t *base = (uint8_t *)VirtualAlloc(NULL, window, MEM_RESERVE, PAGE_NOACCESS);
        if (base != NULL &&
            VirtualAlloc(base, (SIZE_T)space_size + PVZ2_MEM_GUARD_SLACK, MEM_COMMIT,
                         PAGE_READWRITE) != NULL) {
            out->mem = base;
            out->mem_fastmem_window = 1;
        } else if (base != NULL) {
            VirtualFree(base, 0, MEM_RELEASE);
        }
    }
    if (!out->mem)
#endif
    out->mem = (uint8_t *)calloc(1, (size_t)space_size + PVZ2_MEM_GUARD_SLACK);
    if (!out->mem) {
        fprintf(stderr, "elf32_loader: failed to allocate %u bytes of emulated address space\n", space_size);
        return -1;
    }
    out->mem_size = space_size;
    out->trampoline_base = PVZ2_TRAMPOLINE_BASE;
    out->trampoline_capacity = PVZ2_TRAMPOLINE_MAX;
    out->trampoline_names = (char **)calloc(PVZ2_TRAMPOLINE_MAX, sizeof(char *));

    /* Reserve trampoline index 0 as a "$halt" sentinel: callers can point an
     * emulated LR at (trampoline_base + 0) to detect "the guest function
     * returned" via CallSVC(0), without it colliding with a real import. */
    out->trampoline_names[0] = strdup("$halt");
    out->trampoline_count = 1;
    write32(out->mem + out->trampoline_base, 0xEF000000u);

    /* --- map the main image, then everything it needs that ships with it --- */
    uint32_t entry = 0;
    if (map_module(out, path, PVZ2_SO_BASE, 0, &entry) != 0) {
        pvz2_elf32_free(out);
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
    uint32_t next_base = PVZ2_SO_BASE + out->modules[0].span;
    if (map_dependencies(out, dir, &next_base) != 0) {
        pvz2_elf32_free(out);
        return -1;
    }

    /* --- relocate every module, now that they can all see each other --- */
    for (uint32_t i = 0; i < out->module_count; ++i) {
        pvz2_elf_module_t *m = &out->modules[i];
        uint32_t rel_vaddr = 0, rel_size = 0, jmprel_vaddr = 0, jmprel_size = 0;
        const Elf32_Dyn *dyn = (const Elf32_Dyn *)(out->mem + m->base + m->dynamic_vaddr);
        const uint32_t dyn_count = (uint32_t)(m->dynamic_size / sizeof(Elf32_Dyn));
        int found_dynamic_null = 0;
        for (uint32_t k = 0; k < dyn_count; ++k) {
            if (dyn[k].d_tag == DT_NULL) {
                found_dynamic_null = 1;
                break;
            }
            switch (dyn[k].d_tag) {
                case DT_REL:      rel_vaddr    = dyn[k].d_un.d_val; break;
                case DT_RELSZ:    rel_size     = dyn[k].d_un.d_val; break;
                case DT_JMPREL:   jmprel_vaddr = dyn[k].d_un.d_val; break;
                case DT_PLTRELSZ: jmprel_size  = dyn[k].d_un.d_val; break;
                default: break;
            }
        }
        if (!found_dynamic_null) {
            fprintf(stderr, "elf32_loader: %s PT_DYNAMIC lost its DT_NULL terminator during relocation scan\n", m->name);
            pvz2_elf32_free(out);
            return -1;
        }
        uint32_t *cache = (uint32_t *)calloc(m->dynsym_count ? m->dynsym_count : 1, sizeof(uint32_t));
        if (cache == NULL) {
            fprintf(stderr, "elf32_loader: cannot allocate relocation cache for %s\n", m->name);
            pvz2_elf32_free(out);
            return -1;
        }
        int rel_result = apply_relocations(out, i, rel_vaddr, rel_size, cache);
        if (rel_result == 0)
            rel_result = apply_relocations(out, i, jmprel_vaddr, jmprel_size, cache);
        free(cache);
        if (rel_result != 0) {
            pvz2_elf32_free(out);
            return -1;
        }
    }

    /* An import table that filled up leaves symbols bound to 0, which a guest
     * call reads as success rather than as a fault -- refuse the image instead.
     * Checked here and not at the overflow itself so the log lists EVERY symbol
     * that lost its binding, which is what says how much bigger the table needs
     * to be. */
    if (out->import_overflow) {
        fprintf(stderr, "elf32_loader: refusing to run '%s': the import tables overflowed and the "
                "symbols named above are bound to address 0\n", path);
        pvz2_elf32_free(out);
        return -1;
    }

    /* --- constructor order, and where the address space ends --- */
    uint8_t state[PVZ2_MAX_MODULES];
    uint32_t count = 0;
    memset(state, 0, sizeof(state));
    order_inits(out, 0, state, out->init_order, &count);
    for (uint32_t i = 0; i < out->module_count; ++i) { /* anything unreachable from main */
        if (state[i] == 0) order_inits(out, i, state, out->init_order, &count);
    }

    out->images_end = 0;
    for (uint32_t i = 0; i < out->module_count; ++i) {
        uint32_t end = out->modules[i].base + out->modules[i].span;
        if (end > out->images_end) out->images_end = end;
    }

    /* Legacy mirrors of modules[0] -- see the header. */
    out->so_base = out->modules[0].base;
    out->so_span = out->modules[0].span;
    out->dynsym = out->modules[0].dynsym;
    out->dynsym_count = out->modules[0].dynsym_count;
    out->dynstr = out->modules[0].dynstr;
    out->exidx_vaddr = out->modules[0].exidx_vaddr;
    out->exidx_size = out->modules[0].exidx_size;
    out->text_vaddr = out->modules[0].text_vaddr;
    out->text_size = out->modules[0].text_size;
    out->init_array_vaddr = out->modules[0].init_array_vaddr;
    out->init_array_count = out->modules[0].init_array_count;

    /* M0.8.30 diagnostic -- stop the guest ON one instruction.
     *
     * The post-fault dump of the null call at ELF 0x021a560c does not add up:
     * it reports r7=0 while the same run shows the `ldr r0,[r7]` two
     * instructions earlier completing. Reading registers after the branch is
     * therefore not trustworthy, so this patches ONE instruction with ARM
     * `BKPT #0` BEFORE the JIT exists (no translated block to invalidate) and
     * ExceptionRaised stops there, with the real state at that instruction.
     *
     * Byte-for-byte reversible and off unless PVZ2_BKPT names an ELF VA, e.g.
     * PVZ2_BKPT=21a5608 (the `blx r1` of the indirect call). Nothing about the
     * guest is emulated or skipped: the run halts instead of executing it. */
    {
        const char *bkpt = getenv("PVZ2_BKPT");
        if (bkpt != NULL && bkpt[0] != '\0') {
            unsigned long long va = strtoull(bkpt, NULL, 16);
            unsigned long long at = (unsigned long long)out->so_base + va;
            if (va != 0 && (va & 1u) != 0 && at + 1 <= out->mem_size) {
                /* M0.8.43: an ODD address names a Thumb instruction (the
                 * usual "+1" convention); patch the 16-bit Thumb BKPT #0. */
                at &= ~1ull;
                uint16_t old_half = 0;
                memcpy(&old_half, out->mem + (uint32_t)at, 2);
                uint16_t bkpt_half = 0xBE00u; /* Thumb: BKPT #0 */
                memcpy(out->mem + (uint32_t)at, &bkpt_half, 2);
                printf("elf32_loader: [BKPT] Thumb ELF 0x%08llx -> runtime 0x%08llx, was 0x%04x, now BKPT #0\n",
                       va & ~1ull, at, old_half);
            } else if (va != 0 && at + 4 <= out->mem_size) {
                uint32_t old_insn = 0;
                memcpy(&old_insn, out->mem + (uint32_t)at, 4);
                uint32_t bkpt_insn = 0xE1200070u; /* ARM: BKPT #0 */
                memcpy(out->mem + (uint32_t)at, &bkpt_insn, 4);
                printf("elf32_loader: [BKPT] ELF 0x%08llx -> runtime 0x%08llx, was 0x%08x, now BKPT #0\n",
                       va, at, old_insn);
            } else {
                fprintf(stderr, "elf32_loader: [BKPT] ELF 0x%llx is outside the image (so_base=0x%08x)\n",
                        va, out->so_base);
            }
            fflush(stdout);
        }
    }

    printf("elf32_loader: loaded '%s' at base=0x%08x span=0x%x entry=0x%08x symbols=%u imports=%u init_array=%u\n",
           path, out->so_base, out->so_span, out->so_entry, out->dynsym_count, out->trampoline_count,
           out->init_array_count);
    printf("elf32_loader: read-only (R+X) range 0x%08x..0x%08x (%u KB), foldable at translation time\n",
           out->so_base + out->text_vaddr, out->so_base + out->text_vaddr + out->text_size,
           out->text_size >> 10);
    if (out->module_count > 1) {
        printf("elf32_loader: %u modules mapped, images end at 0x%08x; constructor order:",
               out->module_count, out->images_end);
        for (uint32_t i = 0; i < count; ++i) {
            printf(" %s", out->modules[out->init_order[i]].name);
        }
        printf("\n");
    }

    return 0;
}

uint32_t pvz2_elf32_find_symbol(const pvz2_elf_image_t *img, const char *name) {
    for (uint32_t i = 0; i < img->module_count; ++i) {
        uint32_t addr = module_lookup(&img->modules[i], name);
        if (addr != 0) return addr;
    }
    return 0;
}

uint32_t pvz2_elf32_find_symbol_in(const pvz2_elf_module_t *m, const char *name) {
    return module_lookup(m, name);
}

const pvz2_elf_module_t *pvz2_elf32_module_for_pc(const pvz2_elf_image_t *img, uint32_t pc) {
    for (uint32_t i = 0; i < img->module_count; ++i) {
        const pvz2_elf_module_t *m = &img->modules[i];
        if (pc >= m->base && pc < m->base + m->span) return m;
    }
    return NULL;
}

void pvz2_elf32_free(pvz2_elf_image_t *img) {
    if (img->trampoline_names) {
        for (uint32_t i = 0; i < img->trampoline_count; ++i) {
            free(img->trampoline_names[i]);
        }
        free(img->trampoline_names);
    }
    for (uint32_t i = 0; i < img->data_import_count; ++i) {
        free(img->data_import_names[i]);
    }
#if defined(_WIN32)
    if (img->mem_fastmem_window) {
        /* The crash black box first: a JIT fault on this range after the
         * release is a real crash, not an expected fastmem fault. */
        pvz2_crash_set_fastmem_window(NULL, 0);
        VirtualFree(img->mem, 0, MEM_RELEASE);
    } else
#endif
    free(img->mem);
    memset(img, 0, sizeof(*img));
}
