#!/usr/bin/env python3
"""Resolve literal-pool globals referenced by captured ARM32 call sites."""
from __future__ import annotations
import argparse
import struct
from pathlib import Path
import lief

def read32(data: bytes, address: int) -> int:
    return struct.unpack_from("<I", data, address)[0]

def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument("elf",type=Path)
    args=ap.parse_args()
    elf=lief.ELF.parse(str(args.elf))
    if elf is None:
        raise SystemExit("Could not parse ELF")
    data=args.elf.read_bytes()
    # (name, LDR address, LDR literal immediate, ADD-PC address, field offset)
    specs=[
        ("thumb_frame_site",0x233425c,0x60,0x2334262,0x1c),
        ("arm_file_site_a",0x750b2c,0xe8,0x750b30,None),
        ("arm_file_site_b",0x85569c,0xe8,0x8556a0,None),
    ]
    for name,ldr_addr,imm,add_addr,field in specs:
        pc_ldr=((ldr_addr+4)&~3) if (name.startswith("thumb")) else (ldr_addr+8)
        literal=pc_ldr+imm
        delta=read32(data,literal)
        pc_add=((add_addr+4)&~3) if (name.startswith("thumb")) else (add_addr+8)
        global_addr=(pc_add+delta)&0xffffffff
        target=global_addr+field if field is not None else global_addr
        print(f"\n{name}: LDR@0x{ldr_addr:x} literal@0x{literal:x} delta=0x{delta:x}")
        print(f"  ADD-PC@0x{add_addr:x} pc=0x{pc_add:x} => global=0x{global_addr:x}")
        if field is not None:
            print(f"  field +0x{field:x} => 0x{target:x}")
        else:
            print(f"  dereference global 0x{target:x} twice in caller")
        containing=[]
        for s in elf.symbols:
            if not s.name:
                continue
            start=int(s.value)&~1
            size=max(int(s.size),1)
            if start<=target<start+size:
                containing.append((s.name,start,int(s.size),str(s.type),str(s.binding)))
        print("  containing symbols:",containing[:8] or "none/exported symbols unavailable")
        relocs=[]
        for r in elf.relocations:
            ra=int(r.address)
            if abs(ra-target)<0x30 or abs(ra-global_addr)<0x30:
                sym=(r.symbol.name if r.has_symbol else "")
                relocs.append((hex(ra),str(r.type),sym))
        print("  nearby relocations:",relocs[:20] or "none")
        lo=max(0,target-0x10)
        hi=min(len(data),target+0x30)
        if hi>lo:
            print("  raw bytes:",data[lo:hi].hex(" "))
    return 0

if __name__=="__main__":
    raise SystemExit(main())
