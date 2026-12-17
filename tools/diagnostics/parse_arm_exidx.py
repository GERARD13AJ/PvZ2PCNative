#!/usr/bin/env python3
"""Decode ARM EHABI .ARM.exidx prel31 function starts for the exact ELF."""
from __future__ import annotations
import argparse
import bisect
import hashlib
import struct
from pathlib import Path
import lief

TARGETS = {
    "first_thumb": 0x02334270,
    "file_driver_a": 0x00750bc4,
    "file_driver_b": 0x00855734,
    "virtual_call": 0x0217791c,
}

def sign_extend_prel31(word: int) -> int:
    value = word & 0x7fffffff
    if value & 0x40000000:
        value -= 0x80000000
    return value

def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument("elf",type=Path)
    ap.add_argument("--neighbors",type=int,default=8)
    args=ap.parse_args()
    data=args.elf.read_bytes()
    elf=lief.ELF.parse(str(args.elf))
    if elf is None or elf.header.machine_type != lief.ELF.ARCH.ARM:
        raise SystemExit("Not an ARM ELF")
    sec=next((s for s in elf.sections if s.name==".ARM.exidx"),None)
    ext=next((s for s in elf.sections if s.name==".ARM.extab"),None)
    if sec is None or int(sec.size)%8:
        raise SystemExit("Missing or malformed .ARM.exidx")
    count=int(sec.size)//8
    entries=[]
    for i in range(count):
        off=int(sec.offset)+i*8
        va=int(sec.virtual_address)+i*8
        word0,word1=struct.unpack_from("<II",data,off)
        fn=(va+sign_extend_prel31(word0)) & 0xffffffff
        entries.append((fn,word1,va,word0))
    entries.sort(key=lambda x:x[0])
    starts=[e[0] for e in entries]
    print("ELF SHA256",hashlib.sha256(data).hexdigest())
    print(".ARM.exidx",hex(int(sec.virtual_address)),hex(int(sec.offset)),hex(int(sec.size)),"entries",count)
    if ext:
        print(".ARM.extab",hex(int(ext.virtual_address)),hex(int(ext.offset)),hex(int(ext.size)))
    for name,target in TARGETS.items():
        pos=bisect.bisect_right(starts,target)
        print(f"\n=== {name} callsite={target:#010x} ===")
        print("predecessor / containing function candidate:")
        if pos:
            e=entries[pos-1]
            print(f"  start={e[0]:#010x} delta={target-e[0]:#x} exidx_entry={e[2]:#010x} raw=[{e[3]:08x},{e[1]:08x}]")
        else:
            print("  none")
        print("nearby unwind entries:")
        for e in entries[max(0,pos-args.neighbors):min(len(entries),pos+args.neighbors)]:
            kind="cantunwind" if e[1]==1 else ("compact" if (e[1]&0x80000000) else "extab")
            print(f"  fn={e[0]:#010x} raw=[{e[3]:08x},{e[1]:08x}] kind={kind} exidx={e[2]:#010x}")
    return 0

if __name__=="__main__":
    raise SystemExit(main())
