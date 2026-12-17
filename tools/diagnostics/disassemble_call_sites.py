#!/usr/bin/env python3
"""Disassemble ARM32 call sites from this exact guest ELF."""
from __future__ import annotations
import argparse
import sys
from pathlib import Path
import lief
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_THUMB, CS_MODE_LITTLE_ENDIAN

CALL_SITES = (0x2334271, 0x750BC4, 0x855734, 0x217791C)

def virtual_to_file_offset(elf: lief.ELF.Binary, address: int, size: int) -> int:
    for segment in elf.segments:
        if segment.type != lief.ELF.Segment.TYPE.LOAD:
            continue
        start = int(segment.virtual_address)
        file_size = int(segment.physical_size)
        if start <= address and address + size <= start + file_size:
            return int(segment.file_offset) + address - start
    raise ValueError(f"address 0x{address:x} is not file-backed")

def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("elf", type=Path)
    parser.add_argument("--before", type=lambda x:int(x,0), default=0x100)
    parser.add_argument("--after", type=lambda x:int(x,0), default=0x20)
    args=parser.parse_args()
    if not args.elf.is_file():
        print(f"ERROR: ELF not found: {args.elf}", file=sys.stderr); return 2
    elf=lief.ELF.parse(str(args.elf))
    if elf is None or elf.header.machine_type != lief.ELF.ARCH.ARM:
        print("ERROR: not ARM ELF", file=sys.stderr); return 2
    data=args.elf.read_bytes()
    print(f"ELF {args.elf} size={len(data)}")
    for lr in CALL_SITES:
        thumb=bool(lr&1); addr=lr&~1
        start=max(0,addr-args.before); end=addr+args.after
        off=virtual_to_file_offset(elf,start,end-start)
        code=data[off:off+(end-start)]
        md=Cs(CS_ARCH_ARM,(CS_MODE_THUMB if thumb else CS_MODE_ARM)|CS_MODE_LITTLE_ENDIAN)
        md.detail=True; md.skipdata=True
        print(f"\n=== LR=0x{lr:08x} mode={'Thumb' if thumb else 'ARM'} window=0x{start:08x}..0x{end:08x} ===")
        for ins in md.disasm(code,start):
            mark=" <== LR" if ins.address+ins.size==addr else ""
            print(f"{ins.address:08x}: {ins.bytes.hex():<12} {ins.mnemonic:<9} {ins.op_str}{mark}")
        hs=data[off+max(0,args.before-0x20):off+min(end-start,args.before+0x30)]
        print("RAW around LR:",hs.hex(" "))
    return 0

if __name__=="__main__":
    raise SystemExit(main())
