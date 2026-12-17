#!/usr/bin/env python3
"""Focused ARM ELF literal/GOT resolver for PvZ2 13.5.2; read-only."""
from __future__ import annotations
import argparse
import struct
from pathlib import Path
import lief
from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_ARM, CS_MODE_LITTLE_ENDIAN
from capstone.arm import ARM_OP_MEM, ARM_REG_PC

def parse_loads(data: bytes):
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise ValueError("Expected little-endian ELF32")
    phoff = struct.unpack_from("<I", data, 28)[0]
    phentsize, phnum = struct.unpack_from("<HH", data, 42)
    loads = []
    for i in range(phnum):
        ent = struct.unpack_from("<IIIIIIII", data, phoff + i * phentsize)
        p_type, p_offset, p_vaddr, _, p_filesz, p_memsz, p_flags, _ = ent
        if p_type == 1:
            loads.append((p_vaddr, p_vaddr + p_filesz, p_offset, p_memsz, p_flags))
    return loads

def fileoff(loads, va):
    for start, end, off, memsz, flags in loads:
        if start <= va < end:
            return off + (va - start)
    return None

def read_va(data, loads, va, size):
    off = fileoff(loads, va)
    if off is None or off + size > len(data):
        return None
    return data[off:off + size]

def fmt_word(v):
    return "UNMAPPED" if v is None else f"0x{v:08x}"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", required=True)
    args = ap.parse_args()
    p = Path(args.elf)
    data = p.read_bytes()
    loads = parse_loads(data)
    print(f"ELF={p} size={len(data)} SHA256={__import__('hashlib').sha256(data).hexdigest()}")
    for s,e,o,m,f in loads:
        print(f"LOAD VA=0x{s:08x}..0x{e:08x} fileoff=0x{o:x} memsz=0x{m:x} flags={f}")
    print("\n=== LITERAL/PC-RELATIVE RESOLUTION (Thumb function 0x2334234) ===")
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_LITTLE_ENDIAN)
    md.detail = True
    start, size = 0x2334234, 0x100
    code = read_va(data, loads, start, size)
    if code is None:
        raise ValueError("Function not file-backed")
    for ins in md.disasm(code, start):
        ops = ins.operands
        pc_ref = None
        if len(ops) >= 2 and ops[1].type == ARM_OP_MEM and ops[1].mem.base == ARM_REG_PC:
            pc_base = ((ins.address + 4) & ~3)
            pc_ref = pc_base + ops[1].mem.disp
        if ins.address > start + 0xA0:
            break
        tail = ""
        if pc_ref is not None:
            raw = read_va(data, loads, pc_ref, 4)
            val = struct.unpack("<I", raw)[0] if raw else None
            tail = f"  ; PC-LDR target=0x{pc_ref:08x} word={fmt_word(val)}"
            if ins.address in (0x2334240, 0x233425c) and val is not None:
                add_addr = ((ins.address + 2 + 4) & ~3)
                resolved = (add_addr + val) & 0xffffffff
                tail += f" add-pc candidate=0x{resolved:08x}"
                for delta in (0, 0x1c, 0x44, 0x10):
                    ptr = read_va(data, loads, resolved + delta, 4)
                    pv = struct.unpack("<I", ptr)[0] if ptr else None
                    tail += f" [ +0x{delta:x} -> {fmt_word(pv)} ]"
        print(f"{ins.address:08x}: {ins.bytes.hex(' '):<12} {ins.mnemonic:<8} {ins.op_str}{tail}")
    print("\n=== RELEVANT DATA WORDS ===")
    for va in (0x23342bc,0x23342c0,0x23342c4,0x23342c8,0x23342cc,0x23342d0):
        raw=read_va(data,loads,va,16)
        print(f"0x{va:08x}: {raw.hex(' ') if raw else 'UNMAPPED'}")
    print("\n=== LIEF ELF ID ===")
    binary=lief.parse(str(p))
    if binary is not None:
        print(f"format={binary.format} arch={binary.header.machine_type} entry=0x{binary.header.entrypoint:x}")
        print(f"sections={len(binary.sections)} segments={len(binary.segments)} symbols={len(binary.dynamic_symbols)} dyn_relocs={len(binary.dynamic_relocations)}")

if __name__ == "__main__":
    main()
