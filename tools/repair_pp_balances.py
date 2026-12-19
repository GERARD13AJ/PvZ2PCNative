#!/usr/bin/env python3
"""Inspect and repair the coins/gems balances of a PvZ 2 pp.dat file.

The file is RTON (version 1) with the shape:

    {"version": 1, "objects": [{"uid": ..., "objclass": "PlayerInfo",
                                "objdata": {..., "c": coins, "g": gems, ...}}]}

The game stores both balances as signed 32-bit integers. A value above
2,147,483,647 wraps to a negative number and the game shows 0. This tool parses
the RTON tree to locate the two values, verifies the file format, replaces only
the bytes of "c" (coins) and "g" (gems), keeps a verified backup copy and writes
the file atomically. After writing, the result is parsed again and compared
byte for byte with the expected output; if that fails, the backup is restored.

All RTON integer tags used by the PvZ2 files are accepted on read
(tools/rton_dump.py documents them). Non-integer tags are rejected. Results are
always written as 0x21 for zero and 0x20 + little-endian int32 otherwise, which
is how the game itself writes large balances.

Usage:
    python3 tools/repair_pp_balances.py <pp.dat> --check
    python3 tools/repair_pp_balances.py <pp.dat> [--coins N] [--gems N]
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import struct
import sys
import tempfile
import time
from dataclasses import dataclass, field
from pathlib import Path

MAX_BALANCE = 2_147_483_647
INT_TAGS = {0x08, 0x09, 0x0A, 0x0B, 0x10, 0x11, 0x12, 0x13,
            0x20, 0x21, 0x24, 0x25, 0x26, 0x27, 0x28}


class PpError(Exception):
    """Base class for clear, user-facing pp.dat errors."""


class PpFormatError(PpError):
    """The file is not a valid pp.dat/RTON save or has an unexpected layout."""


class RepairError(PpError):
    """A repair could not be completed safely."""


@dataclass
class Entry:
    key: str
    value_start: int
    value_end: int
    tag: int
    value: object


@dataclass
class RtonObject:
    entries: list[Entry] = field(default_factory=list)

    def all(self, key: str) -> list[Entry]:
        return [entry for entry in self.entries if entry.key == key]


class _Reader:
    def __init__(self, data: bytes) -> None:
        self.data = data
        self.pos = 0
        self.strings90: list[str] = []
        self.strings92: list[str] = []

    def take(self, size: int) -> bytes:
        if size < 0:
            raise PpFormatError("longitud negativa en RTON")
        end = self.pos + size
        if end > len(self.data):
            raise PpFormatError(f"archivo truncado: se leyeron {size} bytes más allá del final")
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
            if shift > 63:
                raise PpFormatError(f"varint demasiado grande en la posición {self.pos}")

    def zigzag(self) -> int:
        n = self.varint()
        return (n >> 1) ^ -(n & 1)

    def text(self) -> str:
        length = self.varint()
        return self.take(length).decode("utf-8", "replace")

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
        raise PpFormatError(f"tipo de RTID desconocido 0x{kind:02x} en la posición {self.pos}")

    def binary(self) -> str:
        self.u8()
        name = self.text()
        size = self.varint()
        return f"$BINARY({name}, {size})"


def _read_key(reader: _Reader) -> str:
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
        index = reader.varint()
        try:
            return reader.strings90[index]
        except IndexError as exc:
            raise PpFormatError(f"referencia de cadena 0x91 fuera de rango ({index})") from exc
    if kind == 0x92:
        reader.varint()
        value = reader.text()
        reader.strings92.append(value)
        return value
    if kind == 0x93:
        index = reader.varint()
        try:
            return reader.strings92[index]
        except IndexError as exc:
            raise PpFormatError(f"referencia de cadena 0x93 fuera de rango ({index})") from exc
    raise PpFormatError(f"tipo de clave RTON desconocido 0x{kind:02x} en la posición {reader.pos}")


def _read_object(reader: _Reader) -> RtonObject:
    result = RtonObject()
    while True:
        key = _read_key(reader)
        if key == "":
            return result
        entry = _read_value(reader, key)
        result.entries.append(entry)


def _read_array(reader: _Reader) -> list[Entry]:
    if reader.u8() != 0xFD:
        raise PpFormatError(f"falta la marca de inicio de lista en la posición {reader.pos}")
    count = reader.varint()
    items = [_read_value(reader, "") for _ in range(count)]
    if reader.u8() != 0xFE:
        raise PpFormatError(f"falta la marca de fin de lista en la posición {reader.pos}")
    return items


def _read_value(reader: _Reader, key: str) -> Entry:
    start = reader.pos
    kind = reader.u8()
    if kind == 0x00:
        value: object = False
    elif kind == 0x01:
        value = True
    elif kind == 0x02:
        value = "*"
    elif kind == 0x08:
        value = struct.unpack("<b", reader.take(1))[0]
    elif kind in (0x09, 0x0B):
        value = 0
    elif kind == 0x0A:
        value = reader.u8()
    elif kind == 0x10:
        value = struct.unpack("<h", reader.take(2))[0]
    elif kind == 0x11:
        value = 0
    elif kind == 0x12:
        value = struct.unpack("<H", reader.take(2))[0]
    elif kind == 0x13:
        value = 0
    elif kind == 0x20:
        value = struct.unpack("<i", reader.take(4))[0]
    elif kind == 0x21:
        value = 0
    elif kind == 0x22:
        value = struct.unpack("<f", reader.take(4))[0]
    elif kind == 0x23:
        value = 0.0
    elif kind == 0x24:
        value = reader.varint()
    elif kind == 0x25:
        value = reader.zigzag()
    elif kind == 0x26:
        value = struct.unpack("<I", reader.take(4))[0]
    elif kind == 0x27:
        value = 0
    elif kind == 0x28:
        value = reader.varint()
    elif kind == 0x40:
        value = struct.unpack("<q", reader.take(8))[0]
    elif kind == 0x41:
        value = 0
    elif kind == 0x42:
        value = struct.unpack("<d", reader.take(8))[0]
    elif kind == 0x43:
        value = 0.0
    elif kind == 0x44:
        value = reader.varint()
    elif kind == 0x45:
        value = reader.zigzag()
    elif kind == 0x46:
        value = struct.unpack("<Q", reader.take(8))[0]
    elif kind == 0x47:
        value = 0
    elif kind == 0x48:
        value = reader.varint()
    elif kind == 0x81:
        value = reader.text()
    elif kind == 0x82:
        reader.varint()
        value = reader.text()
    elif kind == 0x83:
        value = reader.rtid()
    elif kind == 0x84:
        value = "RTID(0)"
    elif kind == 0x85:
        value = _read_object(reader)
    elif kind == 0x86:
        value = _read_array(reader)
    elif kind == 0x87:
        value = reader.binary()
    elif kind == 0x90:
        text = reader.text()
        reader.strings90.append(text)
        value = text
    elif kind == 0x91:
        index = reader.varint()
        try:
            value = reader.strings90[index]
        except IndexError as exc:
            raise PpFormatError(f"referencia de cadena 0x91 fuera de rango ({index})") from exc
    elif kind == 0x92:
        reader.varint()
        text = reader.text()
        reader.strings92.append(text)
        value = text
    elif kind == 0x93:
        index = reader.varint()
        try:
            value = reader.strings92[index]
        except IndexError as exc:
            raise PpFormatError(f"referencia de cadena 0x93 fuera de rango ({index})") from exc
    elif kind == 0xBC:
        value = reader.u8() != 0
    else:
        raise PpFormatError(f"tipo de valor RTON desconocido 0x{kind:02x} en la posición {start}")
    return Entry(key=key, value_start=start, value_end=reader.pos, tag=kind, value=value)


@dataclass
class ParsedBalances:
    coins_entry: Entry
    gems_entry: Entry
    coins: int
    gems: int


def _single(entries: list[Entry], what: str) -> Entry:
    if not entries:
        raise PpFormatError(f"falta {what} en pp.dat")
    if len(entries) > 1:
        raise PpFormatError(f"{what} aparece más de una vez en pp.dat")
    return entries[0]


def parse_pp(data: bytes) -> ParsedBalances:
    reader = _Reader(data)
    if reader.take(4) != b"RTON":
        raise PpFormatError("el archivo no empieza por RTON")
    version = struct.unpack("<I", reader.take(4))[0]
    if version != 1:
        raise PpFormatError(f"versión RTON no admitida: {version}")
    root = _read_object(reader)
    if reader.take(4) != b"DONE":
        raise PpFormatError("falta la marca DONE al final del RTON")
    if reader.pos != len(data):
        raise PpFormatError(f"hay {len(data) - reader.pos} bytes sobrantes después de DONE")

    objects_entry = _single(root.all("objects"), "la lista 'objects'")
    if not isinstance(objects_entry.value, list):
        raise PpFormatError("'objects' no es una lista RTON")
    if not objects_entry.value:
        raise PpFormatError("'objects' está vacío")

    coin_entries: list[Entry] = []
    gem_entries: list[Entry] = []
    for item in objects_entry.value:
        if not isinstance(item.value, RtonObject):
            continue
        objdata = item.value.all("objdata")
        if not objdata:
            continue
        if len(objdata) > 1:
            raise PpFormatError("'objdata' aparece más de una vez en un objeto")
        data_obj = objdata[0].value
        if not isinstance(data_obj, RtonObject):
            raise PpFormatError("'objdata' no es un objeto RTON")
        coin_entries.extend(data_obj.all("c"))
        gem_entries.extend(data_obj.all("g"))

    coins_entry = _single(coin_entries, "la clave 'c' (monedas)")
    gems_entry = _single(gem_entries, "la clave 'g' (gemas)")
    if coins_entry.tag not in INT_TAGS:
        raise PpFormatError(f"la clave 'c' tiene un tipo no entero: 0x{coins_entry.tag:02x}")
    if gems_entry.tag not in INT_TAGS:
        raise PpFormatError(f"la clave 'g' tiene un tipo no entero: 0x{gems_entry.tag:02x}")
    if not isinstance(coins_entry.value, int) or not isinstance(gems_entry.value, int):
        raise PpFormatError("las claves 'c' y 'g' no contienen enteros")
    if coins_entry.value_end > gems_entry.value_start and gems_entry.value_end > coins_entry.value_start:
        raise PpFormatError("los valores de 'c' y 'g' se solapan")
    return ParsedBalances(coins_entry, gems_entry, coins_entry.value, gems_entry.value)


def encode_value(value: int) -> bytes:
    if value < 0 or value > MAX_BALANCE:
        raise RepairError(f"saldo fuera de rango: {value} (debe estar entre 0 y {MAX_BALANCE})")
    if value == 0:
        return b"\x21"
    return b"\x20" + int(value).to_bytes(4, "little", signed=True)


@dataclass
class BalanceReport:
    path: Path
    coins: int
    gems: int
    coin_tag: int
    gem_tag: int
    issues: list[str]

    @property
    def valid(self) -> bool:
        return not self.issues


def inspect_file(pp_path: Path) -> BalanceReport:
    data = pp_path.read_bytes()
    parsed = parse_pp(data)
    issues: list[str] = []
    if parsed.coins < 0:
        issues.append(f"monedas negativas: {parsed.coins}")
    elif parsed.coins > MAX_BALANCE:
        issues.append(f"monedas por encima del máximo: {parsed.coins}")
    if parsed.gems < 0:
        issues.append(f"gemas negativas: {parsed.gems}")
    elif parsed.gems > MAX_BALANCE:
        issues.append(f"gemas por encima del máximo: {parsed.gems}")
    return BalanceReport(pp_path, parsed.coins, parsed.gems,
                         parsed.coins_entry.tag, parsed.gems_entry.tag, issues)


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _atomic_write(path: Path, data: bytes) -> None:
    fd, temp_name = tempfile.mkstemp(prefix=path.name + ".tmp-repair-", dir=str(path.parent))
    try:
        with os.fdopen(fd, "wb") as handle:
            handle.write(data)
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temp_name, path)
    finally:
        if os.path.exists(temp_name):
            os.unlink(temp_name)


def _restore_backup(pp_path: Path, backup: Path) -> bool:
    try:
        _atomic_write(pp_path, backup.read_bytes())
        return True
    except OSError:
        return False


def _verify_result(pp_path: Path, expected: bytes, backup: Path,
                   new_coins: int, new_gems: int) -> None:
    written = pp_path.read_bytes()
    if written != expected:
        raise RepairError("el archivo escrito no coincide con la salida esperada")
    parsed = parse_pp(written)
    if parsed.coins != new_coins or parsed.gems != new_gems:
        raise RepairError("los saldos releídos no coinciden con los pedidos")
    if parsed.coins_entry.tag not in (0x20, 0x21) or parsed.gems_entry.tag not in (0x20, 0x21):
        raise RepairError("los saldos no se escribieron con un tipo entero del juego")


def repair(pp_path: Path, coins: int | None, gems: int | None) -> tuple[int, int]:
    original = pp_path.read_bytes()
    parsed = parse_pp(original)
    old_coins, old_gems = parsed.coins, parsed.gems
    new_coins = old_coins if coins is None else coins
    new_gems = old_gems if gems is None else gems
    if new_coins < 0 or new_coins > MAX_BALANCE:
        raise RepairError(
            f"monedas fuera de rango: {new_coins} (debe estar entre 0 y {MAX_BALANCE})")
    if new_gems < 0 or new_gems > MAX_BALANCE:
        raise RepairError(
            f"gemas fuera de rango: {new_gems} (debe estar entre 0 y {MAX_BALANCE})")
    if (old_coins < 0 or old_coins > MAX_BALANCE) and coins is None:
        raise RepairError(
            f"las monedas actuales están corruptas ({old_coins}); indica --coins N para repararlas")
    if (old_gems < 0 or old_gems > MAX_BALANCE) and gems is None:
        raise RepairError(
            f"las gemas actuales están corruptas ({old_gems}); indica --gems N para repararlas")

    replacements = [
        (parsed.coins_entry.value_start, parsed.coins_entry.value_end, encode_value(new_coins)),
        (parsed.gems_entry.value_start, parsed.gems_entry.value_end, encode_value(new_gems)),
    ]
    replacements.sort(key=lambda item: item[0], reverse=True)
    expected = bytearray(original)
    for start, end, replacement in replacements:
        expected[start:end] = replacement
    expected_bytes = bytes(expected)

    stamp = time.strftime("%Y%m%d-%H%M%S")
    backup = pp_path.with_name(pp_path.name + ".bak-repair-" + stamp)
    suffix = 0
    while backup.exists():
        suffix += 1
        backup = pp_path.with_name(pp_path.name + ".bak-repair-" + stamp + f"-{suffix}")
    shutil.copy2(pp_path, backup)
    if (_sha256(backup.read_bytes()) != _sha256(original)
            or backup.stat().st_size != len(original)):
        raise RepairError(f"la copia de seguridad no coincide con el original: {backup}")

    try:
        _atomic_write(pp_path, expected_bytes)
        _verify_result(pp_path, expected_bytes, backup, new_coins, new_gems)
    except Exception as exc:
        restored = _restore_backup(pp_path, backup)
        if restored:
            raise RepairError(f"la verificación falló ({exc}); se restauró el pp.dat original desde {backup.name}") from exc
        raise RepairError(f"la verificación falló ({exc}) y no se pudo restaurar; copia en {backup}") from exc

    print(f"formato: RTON v1 (objects[].objdata)")
    print(f"backup: {backup} (sha256 {_sha256(original)})")
    print(f"monedas: {old_coins} -> {new_coins}")
    print(f"gemas:   {old_gems} -> {new_gems}")
    print(f"resultado: sha256 {_sha256(expected_bytes)}")
    return new_coins, new_gems


def main() -> int:
    parser = argparse.ArgumentParser(description="Revisa o repara monedas y gemas de pp.dat")
    parser.add_argument("pp", type=Path, help="ruta a pp.dat")
    parser.add_argument("--coins", type=int, default=None, help="nuevo saldo de monedas (0..2147483647)")
    parser.add_argument("--gems", type=int, default=None, help="nuevo saldo de gemas (0..2147483647)")
    parser.add_argument("--check", action="store_true", help="solo leer y comprobar; no escribe nada")
    args = parser.parse_args()
    try:
        if args.check:
            if args.coins is not None or args.gems is not None:
                parser.error("--check no se puede combinar con --coins ni --gems")
            report = inspect_file(args.pp)
            print("formato: RTON v1 (objects[].objdata)")
            print(f"monedas: {report.coins} (tipo 0x{report.coin_tag:02x})")
            print(f"gemas:   {report.gems} (tipo 0x{report.gem_tag:02x})")
            if report.valid:
                print("estado: OK")
                return 0
            for issue in report.issues:
                print(f"estado: CORRUPTO - {issue}", file=sys.stderr)
            return 1
        repair(args.pp, args.coins, args.gems)
    except (PpError, OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
