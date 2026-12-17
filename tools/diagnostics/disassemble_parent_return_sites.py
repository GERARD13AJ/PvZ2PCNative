#!/usr/bin/env python3
"""Disassemble caller return addresses recovered from M0.8.12 guest stack dumps."""
from __future__ import annotations
import argparse
import struct
from pathlib import Path
import lief
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_THUMB, CS_MODE_LITTLE_ENDIAN

SITES = {
    "parent_of_0x2334234": 0x0218C524,
    "parent_of_0x750B1C": 0x018A3F0C,
    "parent_of_0x85568C": 0x01D9E208,
    "parent_of_0x217785C": 0x021776B0,
}

def va_to_off(elf: lief.ELF.Binary, va: int, size: int) -> int:
    for seg in elf.segments:
        if seg.type != lief.ELF.Segment.TYPE.LOAD:
            continue
        start = int(seg.virtual_address)
        fsize = int(seg.physical_size)
        if start <= va and va + size <= start + fsize:
            return int(seg.file_offset) + va - start
    raise ValueError(f"0x{va:x}+0x{size:x} is not file-backed")

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("elf", type=Path)
    ap.add_argument("--before", type=lambda x:int(x,0), default=0x100)
    ap.add_argument("--after", type=lambda x:int(x,0), default=0x20)
    args = ap.parse_args()
    elf = lief.ELF.parse(str(args.elf))
    if elf is None or elf.header.machine_type != lief.ELF.ARCH.ARM:
        raise SystemExit("Not an ARM32 ELF")
    data = args.elf.read_bytes()
    for name, raw in SITES.items():
        thumb = bool(raw & 1)
        va = raw & ~1
        start = va - args.before
        end = va + args.after
        off = va_to_off(elf, start, end - start)
        code = data[off:off + end - start]
        md = Cs(CS_ARCH_ARM, (CS_MODE_THUMB if thumb else CS_MODE_ARM) | CS_MODE_LITTLE_ENDIAN)
        md.detail = True
        md.skipdata = True
        print(f"\n===== {name}: return=0x{raw:08x} mode={'Thumb' if thumb else 'ARM'} window=0x{start:08x}..0x{end:08x} =====")
        for ins in md.disasm(code, start):
            mark = " <== saved LR" if ins.address + ins.size == va else ""
            print(f"{ins.address:08x}: {ins.bytes.hex():<12} {ins.mnemonic:<9} {ins.op_str}{mark}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
