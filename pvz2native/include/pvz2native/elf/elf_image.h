/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_ELF_IMAGE_H
#define PVZ2NATIVE_ELF_IMAGE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Bytes allocated past mem_size so a wide, unaligned access in the last guest
 * page cannot run off the end of the buffer -- see the calloc in
 * pvz2_elf_load() and build_page_table() in pvz2_run_test.cpp. */
#define PVZ2_MEM_GUARD_SLACK 4096u

/* Where libPVZ2.so's segments get placed inside the emulated address space, and
 * where the synthetic "SVC #index" import trampolines go. Chosen so everything
 * fits comfortably below a modest space_size (see pvz2_elf_load).
 *
 * Declared here rather than kept private to the loader because the gap between
 * the end of the trampolines and PVZ2_SO_BASE is where the harness puts all its
 * fabricated guest structures -- see <pvz2native/runtime/guest_memmap.h>, which
 * static_asserts that they fit and do not overlap each other. */
#define PVZ2_SO_BASE         0x00100000u
#define PVZ2_TRAMPOLINE_BASE 0x00001000u
#define PVZ2_TRAMPOLINE_MAX  4096u

/* ELF32 STT_OBJECT imports receive writable guest-memory slots below the main
 * image. Keep the region bounded by guest_memmap.h static assertions. */
#define PVZ2_DATA_IMPORT_BASE 0x0000B000u
#define PVZ2_DATA_IMPORT_SLOT 1024u
#define PVZ2_DATA_IMPORT_MAX  128u

/* How many shared objects may share one emulated address space: libPVZ2.so plus
 * the DT_NEEDED libraries actually shipped beside it -- for Reflourished that is
 * libc++_shared.so and libNimble.so.
 *
 * Well past what an APK ships, on purpose, because a mod is free to bring more
 * and the cost is nothing: about 8 KB of struct (each module carries a needed[]
 * of this size, so the array grows as n^2) against tens of megabytes of guest
 * image. The limit that actually binds is guest address space, and map_module
 * checks that per module and says so.
 *
 * Running out of table entries is a HARD ERROR, not a warning. A DT_NEEDED
 * library that ships with the game but does not get mapped still "resolves":
 * every symbol it exports falls through to a host trampoline that nothing
 * implements, so the boot carries on and dies much later somewhere unrelated --
 * or worse, calls a null pointer that NOP-slides to the $halt sentinel and
 * reports success. The load refuses instead. */
#define PVZ2_MAX_MODULES 32

/* One shared object mapped into the address space.
 *
 * Support for both ARM32 (ELF32) and ARM64 (ELF64) architectures is tracked via
 * is_64bit (0 = 32-bit ARM, 1 = 64-bit AArch64), with addresses stored in
 * 64-bit integer fields so they can represent the full address range of either.
 */
typedef struct {
    char name[64];             /* DT_SONAME, or the filename if absent */
    uint32_t is_64bit;         /* 0 = ARM32 (ELF32), 1 = ARM64 (ELF64) */
    uint64_t base;             /* load bias: where this module's segments were placed */
    uint64_t span;             /* highest (vaddr+memsz) among its PT_LOAD segments */

    /* dynamic symbol table, for cross-module resolution and find_symbol */
    const uint8_t *dynsym;     /* points into mem */
    uint32_t dynsym_count;
    const char *dynstr;        /* points into mem */
    uint64_t dynstr_size;      /* DT_STRSZ; bounds every dynamic string lookup */

    uint64_t dynamic_vaddr;    /* PT_DYNAMIC, unbiased -- re-walked during relocation */
    uint64_t dynamic_size;     /* PT_DYNAMIC p_memsz; bounds every dynamic-table walk */

    /* PT_ARM_EXIDX for this module (unbiased). __gnu_Unwind_Find_exidx must
     * answer with the table covering the THROWING pc, so with more than one
     * module this is a per-module lookup rather than a single range. */
    uint64_t exidx_vaddr;
    uint64_t exidx_size;

    /* This module's R+X range (unbiased) -- see text_vaddr on the image. */
    uint64_t text_vaddr;
    uint64_t text_size;

    uint64_t init_vaddr;        /* DT_INIT, unbiased; 0 if absent */
    uint64_t init_array_vaddr;  /* DT_INIT_ARRAY, unbiased; 0 if absent */
    uint32_t init_array_count;

    /* DT_NEEDED entries that resolved to another mapped module, by index. Used
     * only to order constructors: a dependency's must run before its
     * dependent's. */
    uint32_t needed_count;
    uint32_t needed[PVZ2_MAX_MODULES];
} pvz2_elf_module_t;

/* A flat emulated ARM address space (32-bit or 64-bit), plus enough bookkeeping to
 * resolve exported symbols by name (to find JNI entry points) and to
 * dispatch imported symbols to host trampolines (see trampoline_names). */
typedef struct {
    uint8_t *mem;              /* flat buffer covering the whole emulated address space */
    uint64_t mem_size;
    /* M0.8.46: nonzero when mem is the start of a 4 GiB (+slack) address-space
     * reservation of which only mem_size + PVZ2_MEM_GUARD_SLACK is committed:
     * every 32-bit guest address then lands inside the reservation, which is
     * what dynarmic fastmem needs. Freed with VirtualFree, not free(). */
    uint32_t mem_fastmem_window;
    uint32_t is_64bit;         /* 0 = ARM32 (ELF32), 1 = ARM64 (ELF64) */

    /* Every shared object mapped here. modules[0] is ALWAYS libPVZ2.so, and the
     * legacy single-image fields below (so_base, so_span, dynsym, dynstr, the
     * exidx, text and init_array pairs) mirror it -- so all the code that
     * addresses the game as so_base + offset (symbols.cpp, patches.cpp, the
     * diagnostics) keeps working untouched. Anything that must be right for ALL
     * modules -- the unwinder, constant folding, constructor order, the heap
     * base -- goes through this array instead. */
    uint32_t module_count;
    pvz2_elf_module_t modules[PVZ2_MAX_MODULES];

    /* Module indices in the order their constructors must run: a dependency
     * before every module that needs it (post-order over DT_NEEDED). */
    uint32_t init_order[PVZ2_MAX_MODULES];

    /* Highest base+span across every module -- where the guest heap may start.
     * NOT so_base + so_span once dependencies are mapped after the main image. */
    uint64_t images_end;

    uint64_t so_base;          /* load bias: where libPVZ2.so's segments were placed in mem */
    uint64_t so_span;          /* highest (vaddr+memsz) among PT_LOAD segments, unbiased */
    uint64_t so_entry;         /* e_entry + so_base (mostly irrelevant for a .so) */

    /* dynamic symbol table, kept around for pvz2_elf_find_symbol() */
    const uint8_t *dynsym;     /* points into mem */
    uint32_t dynsym_count;
    const char *dynstr;        /* points into mem */

    /* One synthetic "SVC #index" stub per unique unresolved imported symbol.
     * trampoline_names[index] is the imported symbol's name (owned, malloc'd). */
    uint64_t trampoline_base;
    uint32_t trampoline_count;
    uint32_t trampoline_capacity;
    char **trampoline_names;

    /* PT_ARM_EXIDX: the ARM exception index table (unbiased vaddr + byte
     * size), needed by __gnu_Unwind_Find_exidx so C++ throws can unwind. */
    uint64_t exidx_vaddr;
    uint64_t exidx_size;

    /* The R+X PT_LOAD segment (unbiased vaddr + byte size): .text, .rodata and
     * the ELF/dynsym metadata, i.e. everything the guest may execute or read
     * but never writes. Nothing in the loader needs this -- the JIT does, to
     * constant-fold loads from it at translation time (Pvz2Env::
     * IsReadOnlyMemory). 0 when no such segment exists, which simply turns
     * the folding off. */
    uint64_t text_vaddr;
    uint64_t text_size;

    /* Imported symbols of type STT_OBJECT: data the guest READS, so they get
     * a block of real guest memory each rather than an SVC trampoline (which
     * the guest would read as an instruction word). data_import_addrs[i] is
     * where data_import_names[i] lives; dependency modules populate the ones
     * whose contents matter -- notably bionic's ctype tables. */
    uint32_t data_import_count;
    char *data_import_names[PVZ2_DATA_IMPORT_MAX];
    uint64_t data_import_addrs[PVZ2_DATA_IMPORT_MAX];
    /* DT_INIT_ARRAY: table of C++ static/global constructor function
     * pointers the ELF loader normally calls automatically at load time
     * (before any other code runs). Entries are already so_base-relocated
     * by the time pvz2_elf_load() returns (covered by DT_REL/DT_RELA like any other
     * data word). Caller is responsible for actually invoking them -- pvz2_elf_load()
     * only loads and relocates, it doesn't execute guest code itself. */
    uint64_t init_array_vaddr;   /* 0 if absent */
    uint32_t init_array_count;   /* number of function pointers */

    /* Set when the trampoline or data-import table ran out mid-relocation, which
     * leaves that symbol bound to address 0. It cannot be reported by a return
     * value -- it is discovered deep inside relocation, one symbol at a time --
     * so it is recorded here and pvz2_elf_load fails on it at the end.
     *
     * Worth failing on rather than warning about: a guest call through a null
     * pointer does not fault here. It runs into the zero page, NOP-slides down to
     * the $halt sentinel at trampoline index 0, and returns as though the
     * function had succeeded. */
    uint32_t import_overflow;
} pvz2_elf_image_t;

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_ELF_IMAGE_H */
