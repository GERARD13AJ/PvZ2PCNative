"""Read package/version metadata from text or Android binary XML manifests.

The parser is intentionally limited to manifest attributes needed by the APK/OBB
inventory. It does not install, extract, execute, or modify Android packages.
"""
from __future__ import annotations

import struct
import xml.etree.ElementTree as ET
from typing import Any

_RES_XML_TYPE = 0x0003
_RES_STRING_POOL_TYPE = 0x0001
_RES_XML_START_ELEMENT_TYPE = 0x0102
_TYPE_STRING = 0x03
_TYPE_INT_DEC = 0x10
_TYPE_INT_HEX = 0x11
_NO_INDEX = 0xFFFFFFFF
_ANDROID_NS = "http://schemas.android.com/apk/res/android"


class ManifestParseError(ValueError):
    """Raised when AndroidManifest.xml is invalid or lacks required metadata."""


def _u16(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 2 > len(data):
        raise ManifestParseError("Manifest truncado al leer un entero de 16 bits.")
    return struct.unpack_from("<H", data, offset)[0]


def _u32(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise ManifestParseError("Manifest truncado al leer un entero de 32 bits.")
    return struct.unpack_from("<I", data, offset)[0]


def _chunk(data: bytes, offset: int, limit: int) -> tuple[int, int, int]:
    if offset + 8 > limit:
        raise ManifestParseError("Cabecera de chunk Android XML truncada.")
    chunk_type, header_size, chunk_size = struct.unpack_from("<HHI", data, offset)
    if header_size < 8 or chunk_size < header_size or offset + chunk_size > limit:
        raise ManifestParseError("Tamaño de chunk Android XML no válido.")
    return chunk_type, header_size, chunk_size


def _length8(data: bytes, offset: int, limit: int) -> tuple[int, int]:
    if offset >= limit:
        raise ManifestParseError("Longitud UTF-8 truncada en el string pool.")
    first = data[offset]
    if first & 0x80:
        if offset + 2 > limit:
            raise ManifestParseError("Longitud UTF-8 extendida truncada.")
        return (((first & 0x7F) << 8) | data[offset + 1], offset + 2)
    return first, offset + 1


def _length16(data: bytes, offset: int, limit: int) -> tuple[int, int]:
    if offset + 2 > limit:
        raise ManifestParseError("Longitud UTF-16 truncada en el string pool.")
    first = _u16(data, offset)
    if first & 0x8000:
        if offset + 4 > limit:
            raise ManifestParseError("Longitud UTF-16 extendida truncada.")
        second = _u16(data, offset + 2)
        return (((first & 0x7FFF) << 16) | second, offset + 4)
    return first, offset + 2


def _parse_string_pool(data: bytes, offset: int, chunk_size: int, header_size: int) -> list[str]:
    end = offset + chunk_size
    if header_size < 28 or offset + header_size > end:
        raise ManifestParseError("Cabecera del string pool demasiado pequeña.")
    string_count = _u32(data, offset + 8)
    style_count = _u32(data, offset + 12)
    flags = _u32(data, offset + 16)
    strings_start = _u32(data, offset + 20)
    if string_count > 1_000_000 or style_count > 1_000_000:
        raise ManifestParseError("El string pool contiene demasiadas entradas.")
    offsets_start = offset + header_size
    offsets_end = offsets_start + string_count * 4 + style_count * 4
    if offsets_end > end or strings_start < header_size or offset + strings_start > end:
        raise ManifestParseError("Offsets del string pool fuera de los límites.")

    offsets = [
        _u32(data, offsets_start + i * 4)
        for i in range(string_count)
    ]
    strings_base = offset + strings_start
    utf8 = bool(flags & 0x100)
    result: list[str] = []

    for relative in offsets:
        pos = strings_base + relative
        if pos < strings_base or pos >= end:
            raise ManifestParseError("Offset de cadena fuera del string pool.")
        if utf8:
            _, pos = _length8(data, pos, end)
            byte_len, pos = _length8(data, pos, end)
            if pos + byte_len >= end or data[pos + byte_len] != 0:
                raise ManifestParseError("Cadena UTF-8 incompleta en el string pool.")
            raw = data[pos:pos + byte_len]
            try:
                result.append(raw.decode("utf-8"))
            except UnicodeDecodeError as exc:
                raise ManifestParseError("Cadena UTF-8 inválida en AndroidManifest.xml.") from exc
        else:
            char_len, pos = _length16(data, pos, end)
            byte_len = char_len * 2
            if pos + byte_len + 2 > end or data[pos + byte_len:pos + byte_len + 2] != b"\0\0":
                raise ManifestParseError("Cadena UTF-16 incompleta en el string pool.")
            try:
                result.append(data[pos:pos + byte_len].decode("utf-16le"))
            except UnicodeDecodeError as exc:
                raise ManifestParseError("Cadena UTF-16 inválida en AndroidManifest.xml.") from exc
    return result


def _string(strings: list[str], index: int) -> str | None:
    if index == _NO_INDEX:
        return None
    if index >= len(strings):
        raise ManifestParseError("Índice de cadena fuera del string pool.")
    return strings[index]


def _parse_integer(value: str) -> int:
    value = value.strip()
    return int(value, 16) if value.lower().startswith("0x") else int(value, 10)


def _parse_binary_manifest(data: bytes) -> dict[str, Any]:
    if len(data) < 8:
        raise ManifestParseError("AndroidManifest.xml binario demasiado pequeño.")
    root_type, root_header, root_size = struct.unpack_from("<HHI", data, 0)
    if root_type != _RES_XML_TYPE or root_header < 8 or root_size < root_header or root_size > len(data):
        raise ManifestParseError("Cabecera RES_XML_TYPE no válida.")
    limit = root_size
    offset = root_header
    strings: list[str] | None = None
    manifest_values: dict[str, Any] | None = None

    while offset < limit:
        chunk_type, header_size, chunk_size = _chunk(data, offset, limit)
        if chunk_type == _RES_STRING_POOL_TYPE:
            strings = _parse_string_pool(data, offset, chunk_size, header_size)
        elif chunk_type == _RES_XML_START_ELEMENT_TYPE:
            if strings is None:
                raise ManifestParseError("El start-element aparece antes del string pool.")
            if header_size < 16 or chunk_size < 36:
                raise ManifestParseError("Start-element Android XML truncado.")
            name_index = _u32(data, offset + 20)
            element_name = _string(strings, name_index)
            if element_name == "manifest":
                attr_start = _u16(data, offset + 24)
                attr_size = _u16(data, offset + 26)
                attr_count = _u16(data, offset + 28)
                if attr_size < 20 or attr_count > 4096:
                    raise ManifestParseError("Tabla de atributos de manifest no válida.")
                attr_base = offset + 16 + attr_start
                if attr_base < offset + header_size or attr_base + attr_count * attr_size > offset + chunk_size:
                    raise ManifestParseError("Atributos del manifest fuera de los límites.")
                values: dict[str, Any] = {}
                for i in range(attr_count):
                    pos = attr_base + i * attr_size
                    attr_name = _string(strings, _u32(data, pos + 4))
                    raw_index = _u32(data, pos + 8)
                    value_size = _u16(data, pos + 12)
                    value_type = data[pos + 15]
                    value_data = _u32(data, pos + 16)
                    if value_size < 8:
                        raise ManifestParseError("Valor tipado de atributo demasiado pequeño.")
                    raw_value = _string(strings, raw_index)
                    if attr_name == "package":
                        if raw_value is not None:
                            values["package"] = raw_value
                        elif value_type == _TYPE_STRING:
                            values["package"] = _string(strings, value_data)
                    elif attr_name in ("versionCode", "versionCodeMajor"):
                        if value_type in (_TYPE_INT_DEC, _TYPE_INT_HEX):
                            values[attr_name] = value_data
                        elif raw_value is not None:
                            try:
                                values[attr_name] = _parse_integer(raw_value)
                            except ValueError as exc:
                                raise ManifestParseError(f"{attr_name} no es un entero válido.") from exc
                manifest_values = values
                break
        offset += chunk_size

    if manifest_values is None:
        raise ManifestParseError("No se ha encontrado el elemento <manifest>.")
    return _validate_values(manifest_values.get("package"), manifest_values.get("versionCode"),
                            manifest_values.get("versionCodeMajor"))


def _parse_text_manifest(data: bytes) -> dict[str, Any]:
    try:
        root = ET.fromstring(data)
    except ET.ParseError as exc:
        raise ManifestParseError(f"XML de manifest no válido: {exc}") from exc
    if root.tag.rsplit("}", 1)[-1] != "manifest":
        raise ManifestParseError("El elemento raíz no es <manifest>.")
    package_name = root.attrib.get("package")
    version_code = root.attrib.get(f"{{{_ANDROID_NS}}}versionCode") or root.attrib.get("versionCode")
    version_major = root.attrib.get(f"{{{_ANDROID_NS}}}versionCodeMajor")
    try:
        version = _parse_integer(version_code) if version_code is not None else None
        major = _parse_integer(version_major) if version_major is not None else None
    except ValueError as exc:
        raise ManifestParseError("versionCode/versionCodeMajor no es numérico.") from exc
    return _validate_values(package_name, version, major)


def _validate_values(package_name: Any, version_code: Any, version_code_major: Any) -> dict[str, Any]:
    if not isinstance(package_name, str) or not package_name.strip():
        raise ManifestParseError("Falta el atributo package del manifest.")
    if not isinstance(version_code, int) or version_code < 0 or version_code > 0xFFFFFFFF:
        raise ManifestParseError("Falta versionCode o está fuera del rango admitido.")
    if version_code_major is not None and (
        not isinstance(version_code_major, int) or version_code_major < 0 or version_code_major > 0xFFFFFFFF
    ):
        raise ManifestParseError("versionCodeMajor no es un entero de 32 bits válido.")
    return {
        "package_name": package_name,
        "version_code": version_code,
        "version_code_major": version_code_major,
    }


def parse_android_manifest(data: bytes) -> dict[str, Any]:
    """Extract package and version attributes from text or binary Android XML."""
    if not isinstance(data, bytes):
        raise TypeError("data debe ser bytes")
    if data.lstrip().startswith(b"<"):
        return _parse_text_manifest(data)
    return _parse_binary_manifest(data)
