#!/usr/bin/env python3
"""Disassemble selected internal helper functions from a specific ARM ELF."""
from __future__ import annotations
import argparse
from pathlib import Path
import lief
from capstone import Cs,CS_ARCH_ARM,CS_MODE_ARM,CS_MODE_THUMB,CS_MODE_LITTLE_ENDIAN

TARGETS={
  "frame_crash_owner":(0x2334234,"thumb",0x150),
  "file_callback_a":(0x750b1c,"arm",0x130),
  "file_callback_b":(0x85568c,"arm",0x130),
  "frame_virtual_callback":(0x217785c,"arm",0x120),
  "helper_1fc3e1c":(0x1fc3e1c,"arm",0x100),
  "helper_1fb34b4":(0x1fb34b4,"arm",0x100),
  "helper_1fb33b8":(0x1fb33b8,"arm",0x100),
  "helper_1fc9a7c":(0x1fc9a7c,"arm",0x100),
  "helper_1fc6bf4":(0x1fc6bf4,"arm",0x100),
  "helper_1ffc1c8":(0x1ffc1c8,"arm",0x100),
  "helper_1fca728":(0x1fca728,"arm",0x100),
}
def fileoff(elf,va,n):
    for s in elf.segments:
        if s.type==lief.ELF.Segment.TYPE.LOAD:
            a=int(s.virtual_address); sz=int(s.physical_size)
            if a<=va and va+n<=a+sz: return int(s.file_offset)+va-a
    raise ValueError(hex(va))
def main():
    p=argparse.ArgumentParser(); p.add_argument("elf",type=Path); args=p.parse_args()
    elf=lief.ELF.parse(str(args.elf)); data=args.elf.read_bytes()
    for name,(start,mode,length) in TARGETS.items():
        md=Cs(CS_ARCH_ARM,(CS_MODE_THUMB if mode=="thumb" else CS_MODE_ARM)|CS_MODE_LITTLE_ENDIAN)
        md.detail=True; md.skipdata=True
        off=fileoff(elf,start,length); code=data[off:off+length]
        print(f"\n=== {name} {mode} VA=0x{start:x} length=0x{length:x} ===")
        for ins in md.disasm(code,start):
            print(f"{ins.address:08x}: {ins.bytes.hex():<12} {ins.mnemonic:<9} {ins.op_str}")
if __name__=="__main__": main()
