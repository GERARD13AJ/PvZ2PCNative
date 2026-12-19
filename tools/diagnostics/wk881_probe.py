#!/usr/bin/env python3
"""Read-only probe: string VAs and ARM code references in a libPVZ2.so."""
from __future__ import annotations

import struct
import sys

import numpy as np
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM

LIB = sys.argv[1]
TARGET_OFFSETS = [int(x, 16) for x in sys.argv[2:]]

d = open(LIB, "rb").read()

# program headers -> offset/va map
e_phoff = struct.unpack_from("<I", d, 0x1C)[0]
e_phentsize, e_phnum = struct.unpack_from("<HH", d, 0x2A)
segs = []
for i in range(e_phnum):
    p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from(
        "<IIIIIIII", d, e_phoff + i * e_phentsize)
    if p_type == 1:
        segs.append((p_offset, p_offset + p_filesz, p_vaddr))


def off_to_va(off: int) -> int:
    for a, b, va in segs:
        if a <= off < b:
            return va + (off - a)
    return 0


def va_to_off(va: int) -> int:
    for a, b, base in segs:
        if base <= va < base + (b - a):
            return a + (va - base)
    return -1


# .text section
e_shoff = struct.unpack_from("<I", d, 0x20)[0]
e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", d, 0x2E)
secs = [struct.unpack_from("<IIIIII", d, e_shoff + i * e_shentsize) for i in range(e_shnum)]
shstr = secs[e_shstrndx][4]
text = None
for s in secs:
    name = d[shstr + s[0]:d.index(b"\0", shstr + s[0])].decode()
    if name == ".text":
        text = (s[3], s[4], s[5])
taddr, toff, tsize = text
words = np.frombuffer(d[toff:toff + tsize - (tsize % 4)], dtype="<u4").astype(np.int64)
n = len(words)

md = Cs(CS_ARCH_ARM, CS_MODE_ARM)

for target_off in TARGET_OFFSETS:
    va = off_to_va(target_off)
    s = d[target_off:target_off + 80].split(b"\0")[0]
    print(f"\n=== {target_off:#x} VA {va:#x} {s!r}")
    add_va = (va - 8 - words) & 0xFFFFFFFF
    idx = (add_va - taddr) // 4
    ok = (add_va >= taddr) & (add_va < taddr + n * 4) & ((add_va & 3) == 0)
    hits = []
    for p in np.nonzero(ok)[0]:
        a = int(idx[p])
        ins = int(words[a])
        if (ins & 0x0FFF0FF0) == 0x008F0000:
            lit_va = taddr + 4 * int(p)
            add_addr = taddr + 4 * a
            if 0 < lit_va - add_addr < 4096 or 0 < add_addr - lit_va < 4096:
                hits.append((add_addr, lit_va))
    print(f"  PIC refs: {len(hits)}")
    for add_addr, lit_va in sorted(hits):
        print(f"  --- add at {add_addr:#x}")
        start = add_addr - 0x40
        for ins in md.disasm(d[va_to_off(start):va_to_off(add_addr) + 16], start):
            print(f"    {ins.address:#010x}: {ins.mnemonic:<7} {ins.op_str}")
