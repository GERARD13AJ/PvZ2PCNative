/* SPDX-License-Identifier: MIT
 * Minimal ELF definitions required by the PvZ2 ARM64 loader on Windows.
 * The structures follow the ELF64 ABI layout; Linux builds use the system elf.h.
 */
#ifndef PVZ2NATIVE_ELF_COMPAT_H
#define PVZ2NATIVE_ELF_COMPAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint16_t Elf64_Half;
typedef uint32_t Elf64_Word;
typedef int32_t  Elf64_Sword;
typedef uint64_t Elf64_Xword;
typedef int64_t  Elf64_Sxword;
typedef uint64_t Elf64_Addr;
typedef uint64_t Elf64_Off;

#define EI_MAG0 0
#define EI_MAG1 1
#define EI_MAG2 2
#define EI_MAG3 3
#define EI_CLASS 4
#define EI_DATA 5
#define EI_NIDENT 16

#define ELFCLASSNONE 0
#define ELFCLASS32 1
#define ELFCLASS64 2
#define ELFDATA2LSB 1

#define ET_DYN 3
#define EM_AARCH64 183

#define PT_LOAD 1
#define PT_DYNAMIC 2

#define PF_X 0x1
#define PF_W 0x2

#define DT_NULL 0
#define DT_NEEDED 1
#define DT_HASH 4
#define DT_STRTAB 5
#define DT_SYMTAB 6
#define DT_RELA 7
#define DT_RELASZ 8
#define DT_INIT 12
#define DT_SONAME 14
#define DT_JMPREL 23
#define DT_PLTRELSZ 2
#define DT_INIT_ARRAY 25
#define DT_INIT_ARRAYSZ 27

#define SHN_UNDEF 0
#define STB_WEAK 2
#define STT_OBJECT 1

typedef struct {
    unsigned char e_ident[EI_NIDENT];
    Elf64_Half e_type;
    Elf64_Half e_machine;
    Elf64_Word e_version;
    Elf64_Addr e_entry;
    Elf64_Off e_phoff;
    Elf64_Off e_shoff;
    Elf64_Word e_flags;
    Elf64_Half e_ehsize;
    Elf64_Half e_phentsize;
    Elf64_Half e_phnum;
    Elf64_Half e_shentsize;
    Elf64_Half e_shnum;
    Elf64_Half e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    Elf64_Word p_type;
    Elf64_Word p_flags;
    Elf64_Off p_offset;
    Elf64_Addr p_vaddr;
    Elf64_Addr p_paddr;
    Elf64_Xword p_filesz;
    Elf64_Xword p_memsz;
    Elf64_Xword p_align;
} Elf64_Phdr;

typedef struct {
    Elf64_Sxword d_tag;
    union {
        Elf64_Xword d_val;
        Elf64_Addr d_ptr;
    } d_un;
} Elf64_Dyn;

typedef struct {
    Elf64_Word st_name;
    unsigned char st_info;
    unsigned char st_other;
    Elf64_Half st_shndx;
    Elf64_Addr st_value;
    Elf64_Xword st_size;
} Elf64_Sym;

typedef struct {
    Elf64_Addr r_offset;
    Elf64_Xword r_info;
    Elf64_Sxword r_addend;
} Elf64_Rela;

#define ELF64_ST_BIND(info) ((unsigned char)(info) >> 4)
#define ELF64_ST_TYPE(info) ((unsigned char)(info) & 0x0f)
#define ELF64_R_SYM(info) ((uint32_t)((uint64_t)(info) >> 32))
#define ELF64_R_TYPE(info) ((uint32_t)((uint64_t)(info) & 0xffffffffu))

#if defined(__cplusplus)
static_assert(sizeof(Elf64_Ehdr) == 64, "ELF64 header layout mismatch");
static_assert(sizeof(Elf64_Phdr) == 56, "ELF64 program header layout mismatch");
static_assert(sizeof(Elf64_Dyn) == 16, "ELF64 dynamic entry layout mismatch");
static_assert(sizeof(Elf64_Sym) == 24, "ELF64 symbol layout mismatch");
static_assert(sizeof(Elf64_Rela) == 24, "ELF64 RELA layout mismatch");
#else
typedef char pvz2_elf64_ehdr_size_check[(sizeof(Elf64_Ehdr) == 64) ? 1 : -1];
typedef char pvz2_elf64_phdr_size_check[(sizeof(Elf64_Phdr) == 56) ? 1 : -1];
typedef char pvz2_elf64_dyn_size_check[(sizeof(Elf64_Dyn) == 16) ? 1 : -1];
typedef char pvz2_elf64_sym_size_check[(sizeof(Elf64_Sym) == 24) ? 1 : -1];
typedef char pvz2_elf64_rela_size_check[(sizeof(Elf64_Rela) == 24) ? 1 : -1];
#endif

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_ELF_COMPAT_H */
