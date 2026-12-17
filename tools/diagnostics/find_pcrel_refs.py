#!/usr/bin/env python3
"""Read-only: find ARM-mode code in libPVZ2.so that materialises a given VA
with the PIC idiom   ldr rX, [pc, #imm]  ...  add rX, pc, rX
(the literal holds VA - (addr_of_add + 8)). Also reports GOT-style loads
(add rX, pc, rX followed by ldr rY, [rX]) by the same address arithmetic.

Usage: find_pcrel_refs.py LIBPVZ2.SO 0xVA [0xVA...]
"""
from __future__ import annotations

import struct
import sys

import numpy as np


def text_section(d: bytes):
    e_shoff = struct.unpack_from("<I", d, 0x20)[0]
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    secs = [struct.unpack_from("<IIIIII", d, e_shoff + i * e_shentsize) for i in range(e_shnum)]
    stroff = secs[e_shstrndx][4]
    for s in secs:
        name = d[stroff + s[0]:d.index(b"\0", stroff + s[0])].decode()
        if name == ".text":
            return s[3], s[4], s[5]
    raise SystemExit("no .text")


def main() -> int:
    d = open(sys.argv[1], "rb").read()
    addr, off, size = text_section(d)
    words = np.frombuffer(d[off:off + size - (size % 4)], dtype="<u4").astype(np.int64)
    n = len(words)
    for arg in sys.argv[2:]:
        target = int(arg, 0)
        # candidate add address for every word used as a literal
        add_va = (target - 8 - words) & 0xFFFFFFFF
        idx = (add_va - addr) // 4
        ok = (add_va >= addr) & (add_va < addr + n * 4) & ((add_va & 3) == 0)
        hits = []
        for p in np.nonzero(ok)[0]:
            a = int(idx[p])
            ins = int(words[a])
            # ADD Rd, PC, Rm (ARM, any cond): xxxx 0000 1000 1111 dddd 0000 0000 mmmm
            if (ins & 0x0FFF0FF0) == 0x008F0000:
                lit_va = addr + 4 * int(p)
                add_addr = addr + 4 * a
                if 0 < lit_va - add_addr < 4096 or 0 < add_addr - lit_va < 4096:
                    hits.append((add_addr, lit_va))
        print(f"0x{target:08x}: {len(hits)} PIC reference(s)")
        for add_addr, lit_va in sorted(hits):
            print(f"    add at 0x{add_addr:08x} (literal at 0x{lit_va:08x})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
