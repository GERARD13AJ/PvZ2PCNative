#!/usr/bin/env python3
"""Experiment helper: list or add unlocked game-feature ids in a COPY of pp.dat.

Usage:
  ppdat_features.py PP.DAT                 # list gf ids
  ppdat_features.py PP.DAT --add 3 26 ...  # add ids (writes PP.DAT in place;
                                           # keeps PP.DAT.bak-features first)
Only for disposable save copies. Same encoding the game writes (0x24 varint,
0 as 0x21). Refuses anything that does not look like a PlayerInfo gf array.
"""
from __future__ import annotations

import shutil
import sys
from pathlib import Path


def varint(buf: bytes, pos: int) -> tuple[int, int]:
    value = shift = 0
    while True:
        b = buf[pos]
        pos += 1
        value |= (b & 0x7F) << shift
        if not b & 0x80:
            return value, pos
        shift += 7


def enc_varint(v: int) -> bytes:
    out = bytearray()
    while True:
        b = v & 0x7F
        v >>= 7
        out.append(b | (0x80 if v else 0))
        if not v:
            return bytes(out)


def locate(d: bytes):
    key = b"\x90\x02gf"
    at = d.find(key)
    if at < 0 or d.count(key) != 1:
        raise SystemExit("gf key not found exactly once")
    p = at + len(key)
    if d[p:p + 2] != b"\x86\xfd":
        raise SystemExit("gf is not an array")
    count, q = varint(d, p + 2)
    ids, r = [], q
    for _ in range(count):
        t = d[r]
        if t == 0x21:
            ids.append(0)
            r += 1
        elif t == 0x24:
            v, r = varint(d, r + 1)
            ids.append(v)
        else:
            raise SystemExit(f"unexpected element type 0x{t:02x}")
    if d[r] != 0xFE:
        raise SystemExit("gf array not terminated")
    return p, q, r, ids  # array start, first element, terminator, ids


def main() -> int:
    path = Path(sys.argv[1])
    d = path.read_bytes()
    start, first, term, ids = locate(d)
    if "--add" not in sys.argv:
        print("gf:", ids)
        return 0
    add = [int(x) for x in sys.argv[sys.argv.index("--add") + 1:] if int(x) not in ids]
    if not add:
        print("nothing to add; gf:", ids)
        return 0
    body = d[first:term] + b"".join(b"\x24" + enc_varint(i) for i in add)
    new = d[:start] + b"\x86\xfd" + enc_varint(len(ids) + len(add)) + body + b"\xfe" + d[term + 1:]
    shutil.copy2(path, str(path) + ".bak-features")
    path.write_bytes(new)
    print("added", add, "-> gf:", locate(new)[3])
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
