#!/usr/bin/env python3
"""Read-only: list vtables and method addresses for Itanium RTTI class names in an ARM32 ELF."""
from __future__ import annotations

import struct
import sys

import numpy as np

lib = sys.argv[1]
needles = [s.encode() for s in sys.argv[2:]]
d = open(lib, "rb").read()
n_total = len(d)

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


# aligned word arrays per segment
word_arrays = []
for a, b, va in segs:
    off = a + ((4 - a % 4) % 4)
    count = (b - off) // 4
    if count > 0:
        arr = np.frombuffer(d, dtype="<u4", count=count, offset=off)
        word_arrays.append((off, va + (off - a), arr))


def find_words(value: int):
    hits = []
    for off, va0, arr in word_arrays:
        idx = np.nonzero(arr == value)[0]
        for i in idx:
            hits.append(va0 + 4 * int(i))
    return hits


for n in needles:
    key = str(len(n)).encode() + n
    off = d.find(key)
    while off >= 0:
        name_va = off_to_va(off)
        print(f"\n=== {n.decode()} mangled at off={off:#x} name_va={name_va:#x}")
        tinfos = []
        for name_ptr_va in find_words(name_va):
            tva = name_ptr_va - 4
            tinfos.append(tva)
            print(f"  typeinfo @ {tva:#x}")
        for tva in tinfos:
            for vt_slot in find_words(tva):
                vstart = vt_slot - 4
                voff = va_to_off(vstart)
                if voff < 0:
                    continue
                vals = struct.unpack_from("<24I", d, voff)
                if not (0x100000 <= vals[2] < 0x1c50000):
                    continue  # not a vtable: next word is not code
                print(f"    vtable @ {vstart:#x}:")
                print(f"      [0] offset-to-top {vals[0]:#x}  [1] typeinfo {vals[1]:#x}")
                for k in range(2, 24):
                    v = vals[k]
                    mark = " <text>" if 0x100000 <= v < 0x1c50000 else ""
                    print(f"      [{k-2:2d}] {v:#010x}{mark}")
        off = d.find(key, off + 1)
