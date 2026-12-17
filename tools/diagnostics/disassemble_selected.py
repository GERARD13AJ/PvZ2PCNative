#!/usr/bin/env python3
from __future__ import annotations
import argparse
from pathlib import Path
import lief
from capstone import Cs,CS_ARCH_ARM,CS_MODE_ARM,CS_MODE_THUMB,CS_MODE_LITTLE_ENDIAN

TARGETS=[
 ("helper_2346edc",0x2346edc,"thumb",0x120),
 ("helper_751dc4",0x751dc4,"arm",0xc0),
 ("helper_8560b8",0x8560b8,"arm",0xc0),
 ("helper_1fc9a7c",0x1fc9a7c,"arm",0x120),
 ("helper_1fc6bf4",0x1fc6bf4,"arm",0x180),
 ("helper_1fb34b4",0x1fb34b4,"arm",0x100),
 ("helper_1fb33b8",0x1fb33b8,"arm",0xc0),
]
def offset(elf,va,n):
 for s in elf.segments:
  if s.type==lief.ELF.Segment.TYPE.LOAD and int(s.virtual_address)<=va and va+n<=int(s.virtual_address)+int(s.physical_size):
   return int(s.file_offset)+va-int(s.virtual_address)
 raise ValueError(f"not file backed: {va:#x}")
def main():
 ap=argparse.ArgumentParser();ap.add_argument("elf",type=Path);args=ap.parse_args()
 elf=lief.ELF.parse(str(args.elf));data=args.elf.read_bytes()
 for name,va,mode,n in TARGETS:
  md=Cs(CS_ARCH_ARM,(CS_MODE_THUMB if mode=="thumb" else CS_MODE_ARM)|CS_MODE_LITTLE_ENDIAN)
  md.skipdata=True
  off=offset(elf,va,n)
  print(f"\n=== {name} {mode} @{va:#x} ===")
  for i in md.disasm(data[off:off+n],va):
   print(f"{i.address:08x}: {i.bytes.hex():<12} {i.mnemonic:<9} {i.op_str}")
if __name__=="__main__":main()
