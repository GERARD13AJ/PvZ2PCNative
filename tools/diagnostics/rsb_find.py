#!/usr/bin/env python3
"""Read-only: search a PvZ2 RSB/OBB for (a) indexed file names and (b) text
inside the decompressed data of every RSG packet.

Usage: rsb_find.py OBB REGEX [REGEX...]
Prints matching indexed paths, RSG names, and for data matches the RSG name,
the indexed file that contains the hit and a short context.
"""
from __future__ import annotations

import re
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from rsb_extract import u32, walk_trie  # noqa: E402


def main() -> int:
    obb = Path(sys.argv[1])
    pats = [re.compile(p.encode(), re.I) for p in sys.argv[2:]]
    size = obb.stat().st_size
    with obb.open("rb") as f:
        head = f.read(0x100)
        count, info_off, stride = u32(head, 0x28), u32(head, 0x2C), u32(head, 0x30)
        f.seek(info_off)
        info = f.read(count * stride)
        seen_names = 0
        for index in range(count):
            rec = index * stride
            rsg_name = info[rec:rec + 0x80].split(b"\0")[0].decode("latin-1")
            for p in pats:
                if p.search(rsg_name.encode()):
                    print(f"RSG name match: [{index}] {rsg_name}")
            rsg_off = u32(info, rec + 0x80)
            if not rsg_off:
                continue
            f.seek(rsg_off)
            hdr = f.read(0x60)
            if len(hdr) != 0x60 or hdr[:4] != b"pgsr":
                continue
            list_len, list_beg = u32(hdr, 0x48), u32(hdr, 0x4C)
            if not list_len or rsg_off + list_beg + list_len > size:
                continue
            f.seek(rsg_off + list_beg)
            entries = list(walk_trie(f.read(list_len)))
            seen_names += len(entries)
            for name, flag, off, length in entries:
                for p in pats:
                    if p.search(name.encode()):
                        print(f"  file name match: [{index} {rsg_name}] {name} ({length} bytes)")
            # data search: only part0 (data part), only text-bearing packets
            p0_off, p0_size, p0_zsize = u32(hdr, 0x18), u32(hdr, 0x1C), u32(hdr, 0x20)
            want = p0_zsize if p0_zsize else p0_size
            if not want or want > (96 << 20):
                continue
            f.seek(rsg_off + p0_off)
            raw = f.read(want)
            data = raw
            if raw[:1] == b"\x78":
                try:
                    data = zlib.decompress(raw)
                except zlib.error:
                    continue
            for p in pats:
                for m in list(p.finditer(data))[:20]:
                    owner = next((n for n, fl, o, ln in entries if fl == 0 and o <= m.start() < o + ln), "?")
                    ctx = data[max(0, m.start() - 40):m.end() + 40]
                    ctx = re.sub(rb"[^\x20-\x7e]", b".", ctx).decode()
                    print(f"  data match [{index} {rsg_name}] in {owner}: ...{ctx}...")
    print(f"(indexed names scanned: {seen_names})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
