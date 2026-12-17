#!/usr/bin/env python3
"""Read-only: find string-pointer tables in libPVZ2.so that contain a given
string (e.g. "pirate_stargate_start") and print the whole table with indices.

Usage: feature_table.py LIBPVZ2.SO STRING [STRING...]

ARM32 shared objects use REL relocations, so a pointer slot in .data.rel.ro
already holds the link-time virtual address of its target. A table is a run
of consecutive 4-byte slots that all point at NUL-terminated strings.
"""
from __future__ import annotations

import struct
import sys


def load_sections(d: bytes):
    e_shoff = struct.unpack_from("<I", d, 0x20)[0]
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    secs = []
    for i in range(e_shnum):
        name, typ, flags, addr, off, size = struct.unpack_from("<IIIIII", d, e_shoff + i * e_shentsize)
        secs.append([name, typ, flags, addr, off, size])
    stroff = secs[e_shstrndx][4]
    out = {}
    for s in secs:
        n = d[stroff + s[0]:d.index(b"\0", stroff + s[0])].decode()
        out[n] = (s[3], s[4], s[5])
    return out


def va_to_off(secs, va):
    for _, (addr, off, size) in secs.items():
        if addr and addr <= va < addr + size:
            return off + (va - addr)
    return None


def cstr_at(d, secs, va):
    off = va_to_off(secs, va)
    if off is None or off >= len(d):
        return None
    end = d.find(b"\0", off, off + 256)
    if end < 0:
        return None
    raw = d[off:end]
    if not raw or any(c < 0x20 or c > 0x7E for c in raw):
        return None
    return raw.decode()


def main() -> int:
    so = open(sys.argv[1], "rb").read()
    secs = load_sections(so)
    for want in sys.argv[2:]:
        needle = want.encode() + b"\0"
        pos = so.find(b"\0" + needle)
        if pos < 0:
            print(f"{want}: string not found")
            continue
        str_off = pos + 1
        str_va = None
        for n, (addr, off, size) in secs.items():
            if addr and off <= str_off < off + size:
                str_va = addr + (str_off - off)
        print(f"{want}: string at file 0x{str_off:x} VA 0x{str_va:x}")
        for n in (".data.rel.ro", ".data", ".data.rel.ro.local"):
            if n not in secs:
                continue
            addr, off, size = secs[n]
            blob = so[off:off + size]
            for i in range(0, size - 3, 4):
                if struct.unpack_from("<I", blob, i)[0] != str_va:
                    continue
                slot_va = addr + i
                # grow the run of string pointers both ways
                lo = i
                while lo - 4 >= 0 and cstr_at(so, secs, struct.unpack_from("<I", blob, lo - 4)[0]):
                    lo -= 4
                hi = i
                while hi + 4 < size and cstr_at(so, secs, struct.unpack_from("<I", blob, hi + 4)[0]):
                    hi += 4
                count = (hi - lo) // 4 + 1
                print(f"  slot in {n} VA 0x{slot_va:x}; table VA 0x{addr + lo:x}, {count} entries, "
                      f"'{want}' at index {(i - lo) // 4}")
                if count <= 400:
                    for k in range(count):
                        p = struct.unpack_from("<I", blob, lo + 4 * k)[0]
                        print(f"    [{k:3d}] {cstr_at(so, secs, p)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
