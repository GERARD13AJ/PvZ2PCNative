#!/usr/bin/env python3
"""Read-only: extract named files (e.g. GAMEFEATURES.RTON) from a PvZ2 RSB/OBB.

Usage: rsb_extract.py OBB OUTDIR NAME [NAME...]
NAME is matched case-insensitively against the end of the indexed path
(e.g. "GAMEFEATURES.RTON" matches "PACKAGES\\GAMEFEATURES.RTON").

The OBB is only read. Each RSG packet's data part may be zlib-compressed;
file offsets in the packet's name list refer to the decompressed data.
Same name-trie walk as inspect_rsb_assets.py.
"""
from __future__ import annotations

import struct
import sys
import zlib
from pathlib import Path


def u32(buf: bytes, off: int) -> int:
    return struct.unpack_from("<I", buf, off)[0]


def u24(buf: bytes, off: int) -> int:
    return buf[off] | (buf[off + 1] << 8) | (buf[off + 2] << 16)


def walk_trie(trie: bytes):
    """Yields (name, flag, offset, length) from an RSG file-list trie."""
    stack = []
    name = bytearray()
    pos = 0
    n = len(trie)
    while pos + 4 <= n:
        ch = trie[pos]
        branch = u24(trie, pos + 1)
        if ch == 0:
            if pos + 16 > n:
                break
            flag = u32(trie, pos + 4)
            off = u32(trie, pos + 8)
            length = u32(trie, pos + 12)
            if name:
                yield name.decode("latin-1"), flag, off, length
            pos += 16 + (20 if flag == 1 else 0)
            if not stack:
                if not name:
                    break
                name.clear()
                continue
            prev, pos = stack.pop()
            name = bytearray(prev)
        else:
            if branch:
                stack.append((bytes(name), branch * 4))
            name.append(ch)
            pos += 4


def main() -> int:
    if len(sys.argv) < 4:
        print(__doc__)
        return 2
    obb, outdir, wanted = Path(sys.argv[1]), Path(sys.argv[2]), [w.upper() for w in sys.argv[3:]]
    outdir.mkdir(parents=True, exist_ok=True)
    size = obb.stat().st_size
    found = set()
    with obb.open("rb") as f:
        head = f.read(0x100)
        if head[:4] != b"1bsr":
            raise SystemExit("Not an RSB file (missing 1bsr header)")
        count, info_off, stride = u32(head, 0x28), u32(head, 0x2C), u32(head, 0x30)
        f.seek(info_off)
        info = f.read(count * stride)
        for index in range(count):
            rec = index * stride
            rsg_name = info[rec:rec + 0x80].split(b"\0")[0].decode("latin-1")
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
            hits = [e for e in entries if any(e[0].upper().replace("/", "\\").endswith(w) for w in wanted)]
            if not hits:
                continue
            flags = u32(hdr, 0x10)
            p0_off, p0_size, p0_zsize = u32(hdr, 0x18), u32(hdr, 0x1C), u32(hdr, 0x20)
            f.seek(rsg_off + p0_off)
            raw = f.read(p0_zsize if p0_zsize else p0_size)
            data = raw
            if raw[:1] == b"\x78":
                try:
                    data = zlib.decompress(raw)
                except zlib.error as exc:
                    print(f"  rsg {index} {rsg_name}: zlib error {exc}")
                    continue
            print(f"rsg {index} {rsg_name!r} flags={flags} part0 off=0x{p0_off:x} size={p0_size} "
                  f"zsize={p0_zsize} decompressed={len(data)}")
            for name, flag, off, length in hits:
                if flag != 0 or off + length > len(data):
                    print(f"  skip {name} flag={flag} off={off} len={length}")
                    continue
                target = outdir / (name.replace("\\", "_").replace("/", "_"))
                target.write_bytes(data[off:off + length])
                found.add(name.upper())
                magic = data[off:off + 4]
                print(f"  wrote {target} ({length} bytes, magic {magic!r})")
    missing = [w for w in wanted if not any(n.endswith(w) for n in found)]
    if missing:
        print("NOT FOUND:", ", ".join(missing))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
