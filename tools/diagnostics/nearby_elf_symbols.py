#!/usr/bin/env python3
"""List nearby exact-version ELF symbols and metadata around captured ARM32 call sites."""
from __future__ import annotations
import argparse
from pathlib import Path
import lief

TARGETS = {
    "first_thumb": 0x02334271 & ~1,
    "file_driver_a": 0x00750bc4,
    "file_driver_b": 0x00855734,
    "virtual_call": 0x0217791c,
}

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("elf", type=Path)
    ap.add_argument("--radius", type=lambda x:int(x,0), default=0x3000)
    args = ap.parse_args()
    elf = lief.ELF.parse(str(args.elf))
    if elf is None:
        raise SystemExit("ELF parsing failed")
    syms = [s for s in elf.symbols if s.name and int(s.value) != 0]
    print("ELF", args.elf)
    print("symbol_count", len(syms), "dynamic_symbol_count", len(elf.dynamic_symbols))
    for label, addr in TARGETS.items():
        print(f"\n=== {label} target={addr:#010x} ===")
        near = []
        for s in syms:
            value = int(s.value) & ~1
            delta = value - addr
            if abs(delta) <= args.radius:
                near.append((abs(delta), delta, s))
        for _, delta, s in sorted(near, key=lambda x:x[0])[:80]:
            print(f"{int(s.value):08x} size={int(s.size):6d} type={s.type} bind={s.binding} delta={delta:+#x} {s.name}")
        if not near:
            print("NO_SYMBOLS_WITHIN_RADIUS")
    print("\n=== SECTION TABLE ===")
    for s in elf.sections:
        if s.name in (".text",".plt",".dynsym",".symtab",".rodata",".init_array",".eh_frame",".ARM.exidx",".ARM.extab"):
            print(s.name, f"addr={int(s.virtual_address):#x}", f"offset={int(s.offset):#x}", f"size={int(s.size):#x}", s.type)
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
