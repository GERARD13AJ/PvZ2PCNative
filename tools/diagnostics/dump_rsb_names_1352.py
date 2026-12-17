#!/usr/bin/env python3
"""Read only the RSG name tries from the exact PvZ2 ROW 13.5.2 OBB."""
from __future__ import annotations
import argparse
import struct
from pathlib import Path

def u32(b: bytes, off: int) -> int:
    if off < 0 or off + 4 > len(b):
        return 0
    return struct.unpack_from("<I", b, off)[0]

def u24(b: bytes, off: int) -> int:
    if off < 0 or off + 3 > len(b):
        return 0
    return b[off] | (b[off + 1] << 8) | (b[off + 2] << 16)

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("obb", type=Path)
    args = ap.parse_args()
    with args.obb.open("rb") as f:
        head = f.read(0x100)
        if len(head) != 0x100 or head[:4] != b"1bsr":
            raise SystemExit("Not a 1bsr RSB")
        number, table_off, record_size = u32(head, 0x28), u32(head, 0x2C), u32(head, 0x30)
        f.seek(0, 2)
        file_size = f.tell()
        if not number or record_size < 0x94 or table_off + number * record_size > file_size:
            raise SystemExit(f"Invalid RSG table: n={number} record_size={record_size}")
        f.seek(table_off)
        table = f.read(number * record_size)
        names: list[str] = []
        skipped = 0
        exact = []
        for i in range(number):
            rec = i * record_size
            rsg_off = u32(table, rec + 0x80)
            if not rsg_off:
                continue
            f.seek(rsg_off)
            hdr = f.read(0x60)
            if len(hdr) != 0x60:
                skipped += 1
                continue
            list_len, list_beg = u32(hdr, 0x48), u32(hdr, 0x4C)
            if not list_len or rsg_off + list_beg + list_len > file_size:
                skipped += 1
                continue
            f.seek(rsg_off + list_beg)
            trie = f.read(list_len)
            if len(trie) != list_len:
                skipped += 1
                continue
            stack: list[tuple[str, int]] = []
            name = ""
            pos = 0
            steps = 0
            while pos + 4 <= list_len and steps <= list_len * 2:
                steps += 1
                ch = trie[pos]
                branch = u24(trie, pos + 1)
                if ch == 0:
                    flag = u32(trie, pos + 4)
                    off = u32(trie, pos + 8)
                    size = u32(trie, pos + 12)
                    if name:
                        names.append(name)
                        if "PAK" in name.upper() or "MAIN" in name.upper():
                            exact.append((name, flag, off, size, i, hex(rsg_off)))
                    pos += 16 + (20 if flag == 1 else 0)
                    if not stack:
                        if not name:
                            break
                        name = ""
                    else:
                        name, pos = stack.pop()
                else:
                    if branch:
                        stack.append((name, branch * 4))
                    name += chr(ch)
                    pos += 4
            if steps > list_len * 2:
                skipped += 1
    print(f"RSB={args.obb} bytes={file_size}")
    print(f"RSG_COUNT={number} RECORD_SIZE={record_size} INDEXED_NAMES={len(names)} SKIPPED={skipped}")
    print("FIRST_NAMES:")
    for n in names[:40]:
        print("  " + repr(n))
    print("MAIN_OR_PAK_NAMES:")
    for n, flag, off, size, idx, roff in exact[:200]:
        print(f"  {n!r} flag={flag} rel_off=0x{off:x} size=0x{size:x} rsg={idx} rsg_off={roff}")
    print(f"PAK_NAME_COUNT={len(exact)}")
    print(f"EXACT_MAIN_PAK_COUNT={sum(1 for x in exact if x[0].upper() == 'MAIN.PAK')}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
