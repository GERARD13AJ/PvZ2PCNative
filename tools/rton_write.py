"""JSON -> RTON encoder for PvZ2 13.5.2 (mirror of tools/rton_dump.py).

Writes the plain (unencrypted) RTON variant. Python ints become varint ints
(0x24 / zigzag 0x25; 64-bit ones 0x40 / 0x46), Python floats become doubles (0x42), so write 2.0 rather
than 2 for float fields. Strings of the form "RTID(name@alias)" become real
RTIDs; "RTID(0)" becomes the null RTID. Everything else is a UTF-8 string.

Usage: rton_write.py INPUT.json OUTPUT.rton
       rton_write.py --selftest FILE.rton [...]   (decode -> encode -> decode)
"""
from __future__ import annotations

import json
import re
import struct
import sys
from pathlib import Path

RTID_RE = re.compile(r"^RTID\(([^@()]*)@([^@()]*)\)$")


def varint(n: int) -> bytes:
    if n < 0:
        raise ValueError("varint must be non-negative")
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        if n:
            out.append(b | 0x80)
        else:
            out.append(b)
            return bytes(out)


def utf8_with_count(s: str) -> bytes:
    raw = s.encode("utf-8")
    return varint(len(s)) + varint(len(raw)) + raw


def string(s: str) -> bytes:
    if s == "RTID(0)":
        return b"\x84"
    m = RTID_RE.match(s)
    if m:
        name, alias = m.group(1), m.group(2)
        return b"\x83\x03" + utf8_with_count(alias) + utf8_with_count(name)
    if s.isascii():
        raw = s.encode("ascii")
        return b"\x81" + varint(len(raw)) + raw
    return b"\x82" + utf8_with_count(s)


def value(v) -> bytes:
    if v is True:
        return b"\x01"
    if v is False:
        return b"\x00"
    if isinstance(v, int):
        # 0x24/0x25 are 32-bit: saves also hold 64-bit numbers (dates, ids).
        if v > 0x7FFFFFFFFFFFFFFF:
            return b"\x46" + struct.pack("<Q", v)
        if v > 0xFFFFFFFF or v < -0x80000000:
            return b"\x40" + struct.pack("<q", v)
        if v >= 0:
            return b"\x24" + varint(v)
        return b"\x25" + varint((-v << 1) - 1)
    if isinstance(v, float):
        return b"\x42" + struct.pack("<d", v)
    if isinstance(v, str):
        return string(v)
    if isinstance(v, list):
        return b"\x86\xfd" + varint(len(v)) + b"".join(value(x) for x in v) + b"\xfe"
    if isinstance(v, dict):
        return b"\x85" + obj_body(v)
    raise TypeError(f"unsupported JSON value {v!r}")


def obj_body(d: dict) -> bytes:
    out = bytearray()
    for k, v in d.items():
        if not isinstance(k, str):
            raise TypeError("RTON keys must be strings")
        out += string(k)
        out += value(v)
    out.append(0xFF)
    return bytes(out)


def encode(root: dict) -> bytes:
    return b"RTON" + struct.pack("<I", 1) + obj_body(root) + b"DONE"


def _selftest(paths: list[str]) -> int:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import rton_dump  # noqa: E402
    import tempfile

    failures = 0
    for p in paths:
        original = rton_dump.decode(Path(p))
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "roundtrip.rton"
            out.write_bytes(encode(original))
            again = rton_dump.decode(out)
        same = json.dumps(original, sort_keys=True) == json.dumps(again, sort_keys=True)
        print(f"{'OK  ' if same else 'FAIL'} {p}")
        failures += 0 if same else 1
    return 1 if failures else 0


def main() -> int:
    if len(sys.argv) >= 3 and sys.argv[1] == "--selftest":
        return _selftest(sys.argv[2:])
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    root = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    Path(sys.argv[2]).write_bytes(encode(root))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
