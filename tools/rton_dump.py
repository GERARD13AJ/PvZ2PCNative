"""Read-only RTON -> JSON dumper for PvZ2 13.5.2 research.

This is the simple (unencrypted) RTON variant used by the 13.5.2 OBB.
It never writes near the game package; the caller chooses the output path.
"""
from __future__ import annotations

import json
import struct
import sys
from pathlib import Path


class Reader:
    def __init__(self, data: bytes) -> None:
        self.data = data
        self.pos = 0
        self.strings90: list[str] = []
        self.strings92: list[str] = []

    def take(self, size: int) -> bytes:
        end = self.pos + size
        if end > len(self.data):
            raise EOFError(f"read past end at {self.pos}+{size}")
        value = self.data[self.pos:end]
        self.pos = end
        return value

    def u8(self) -> int:
        return self.take(1)[0]

    def varint(self) -> int:
        value = 0
        shift = 0
        while True:
            byte = self.u8()
            value |= (byte & 0x7F) << shift
            if not byte & 0x80:
                return value
            shift += 7
            if shift > 35:
                raise ValueError("varint too large")

    def zigzag(self) -> int:
        n = self.varint()
        return (n >> 1) ^ -(n & 1)

    def text(self) -> str:
        return self.take(self.varint()).decode("utf-8", "replace")

    def rtid(self) -> str:
        kind = self.u8()
        if kind == 0:
            return "RTID(0)"
        if kind == 1:
            a = self.varint()
            b = self.varint()
            c = struct.unpack("<I", self.take(4))[0]
            return f"RTID({b}.{a}.{c:08x}@)"
        if kind == 2:
            self.varint()
            alias = self.text()
            a = self.varint()
            b = self.varint()
            c = struct.unpack("<I", self.take(4))[0]
            return f"RTID({b}.{a}.{c:08x}@{alias})"
        if kind == 3:
            self.varint()
            alias = self.text()
            self.varint()
            name = self.text()
            return f"RTID({name}@{alias})"
        raise ValueError(f"unknown RTID kind {kind} at {self.pos}")

    def binary(self) -> str:
        self.u8()
        name = self.text()
        size = self.varint()
        return f"$BINARY({name}, {size})"


def key(reader: Reader) -> str:
    kind = reader.u8()
    if kind == 0xFF:
        return ""
    if kind == 0x02:
        return "*"
    if kind == 0x81:
        return reader.text()
    if kind == 0x82:
        reader.varint()
        return reader.text()
    if kind == 0x83:
        return reader.rtid()
    if kind == 0x84:
        return "RTID(0)"
    if kind == 0x87:
        return reader.binary()
    if kind == 0x90:
        value = reader.text()
        reader.strings90.append(value)
        return value
    if kind == 0x91:
        return reader.strings90[reader.varint()]
    if kind == 0x92:
        reader.varint()
        value = reader.text()
        reader.strings92.append(value)
        return value
    if kind == 0x93:
        return reader.strings92[reader.varint()]
    raise ValueError(f"unknown key kind 0x{kind:02x} at {reader.pos}")


def value(reader: Reader):
    kind = reader.u8()
    if kind == 0x00:
        return False
    if kind == 0x01:
        return True
    if kind == 0x02:
        return "*"
    if kind == 0x08:
        return struct.unpack("<b", reader.take(1))[0]
    if kind in (0x09, 0x0B):
        return 0
    if kind == 0x0A:
        return reader.u8()
    if kind == 0x10:
        return struct.unpack("<h", reader.take(2))[0]
    if kind == 0x11:
        return 0
    if kind == 0x12:
        return struct.unpack("<H", reader.take(2))[0]
    if kind == 0x13:
        return 0
    if kind == 0x20:
        return struct.unpack("<i", reader.take(4))[0]
    if kind == 0x21:
        return 0
    if kind == 0x22:
        return struct.unpack("<f", reader.take(4))[0]
    if kind == 0x23:
        return 0.0
    if kind == 0x24:
        return reader.varint()
    if kind == 0x25:
        return reader.zigzag()
    if kind == 0x26:
        return struct.unpack("<I", reader.take(4))[0]
    if kind == 0x27:
        return 0
    if kind == 0x28:
        return reader.varint()
    if kind == 0x40:
        return struct.unpack("<q", reader.take(8))[0]
    if kind == 0x41:
        return 0
    if kind == 0x42:
        return struct.unpack("<d", reader.take(8))[0]
    if kind == 0x43:
        return 0.0
    if kind == 0x44:
        return reader.varint()
    if kind == 0x45:
        return reader.zigzag()
    if kind == 0x46:
        return struct.unpack("<Q", reader.take(8))[0]
    if kind == 0x47:
        return 0
    if kind == 0x48:
        return reader.varint()
    if kind == 0x81:
        return reader.text()
    if kind == 0x82:
        reader.varint()
        return reader.text()
    if kind == 0x83:
        return reader.rtid()
    if kind == 0x84:
        return "RTID(0)"
    if kind == 0x85:
        return obj(reader)
    if kind == 0x86:
        return arr(reader)
    if kind == 0x87:
        return reader.binary()
    if kind == 0x90:
        value_text = reader.text()
        reader.strings90.append(value_text)
        return value_text
    if kind == 0x91:
        return reader.strings90[reader.varint()]
    if kind == 0x92:
        reader.varint()
        value_text = reader.text()
        reader.strings92.append(value_text)
        return value_text
    if kind == 0x93:
        return reader.strings92[reader.varint()]
    if kind == 0xBC:
        return reader.u8() != 0
    raise ValueError(f"unknown value kind 0x{kind:02x} at {reader.pos}")


def arr(reader: Reader) -> list:
    if reader.u8() != 0xFD:
        raise ValueError("array marker missing")
    result = [value(reader) for _ in range(reader.varint())]
    if reader.u8() != 0xFE:
        raise ValueError("array end missing")
    return result


def obj(reader: Reader) -> dict:
    result = {}
    while True:
        name = key(reader)
        if name == "":
            return result
        result[name] = value(reader)


def decode(path: Path) -> dict:
    reader = Reader(path.read_bytes())
    if reader.take(4) != b"RTON":
        raise ValueError("not RTON")
    if struct.unpack("<I", reader.take(4))[0] != 1:
        raise ValueError("unsupported RTON version")
    result = obj(reader)
    if reader.take(4) != b"DONE":
        raise ValueError("DONE marker missing")
    return result


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: rton_dump.py INPUT.RTON OUTPUT.json")
        return 2
    data = decode(Path(sys.argv[1]))
    Path(sys.argv[2]).write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"wrote {sys.argv[2]} ({len(data)} top-level keys)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
