from __future__ import annotations

import struct
import tempfile
import unittest
import zipfile
from pathlib import Path

from tools.android_manifest import ManifestParseError, parse_android_manifest
from tools.inspect_game_package import (
    PackageInspectionError,
    build_report,
    inspect_apk,
    parse_elf_header,
)

PACKAGE = "com.example.pvz2"
VERSION_CODE = 42


def make_elf(elf_class: int, machine: int, *, elf_type: int = 3, endian: int = 1) -> bytes:
    size = 52 if elf_class == 1 else 64
    data = bytearray(size)
    data[:4] = b"\x7fELF"
    data[4] = elf_class
    data[5] = endian
    data[6] = 1
    struct.pack_into("<HH", data, 16, elf_type, machine)
    return bytes(data)


def make_text_manifest(package: str = PACKAGE, version_code: int = VERSION_CODE) -> bytes:
    return (
        '<?xml version="1.0" encoding="utf-8"?>'
        '<manifest xmlns:android="http://schemas.android.com/apk/res/android" '
        f'package="{package}" android:versionCode="{version_code}">'
        '</manifest>'
    ).encode("utf-8")


def _encode_length8(length: int) -> bytes:
    if length < 0x80:
        return bytes((length,))
    return bytes((0x80 | (length >> 8), length & 0xFF))


def make_binary_manifest(package: str = PACKAGE, version_code: int = VERSION_CODE) -> bytes:
    # Android ResStringPool with UTF-8 strings.
    strings = ["manifest", "package", "versionCode", package]
    encoded_strings = []
    for value in strings:
        raw = value.encode("utf-8")
        encoded_strings.append(
            _encode_length8(len(value)) + _encode_length8(len(raw)) + raw + b"\0"
        )

    string_offsets = []
    cursor = 0
    for item in encoded_strings:
        string_offsets.append(cursor)
        cursor += len(item)

    string_count = len(strings)
    string_header_size = 28
    strings_start = string_header_size + string_count * 4
    string_chunk_size = strings_start + cursor
    string_pool = (
        struct.pack("<HHI", 0x0001, string_header_size, string_chunk_size)
        + struct.pack("<IIIII", string_count, 0, 0x100, strings_start, 0)
        + struct.pack("<" + "I" * string_count, *string_offsets)
        + b"".join(encoded_strings)
    )

    no_index = 0xFFFFFFFF
    attribute_start = 20
    attribute_size = 20
    attribute_count = 2
    node_header = struct.pack("<II", 1, no_index)
    attribute_extension = struct.pack(
        "<IIHHHHHH",
        no_index,       # namespace
        0,              # element name: manifest
        attribute_start,
        attribute_size,
        attribute_count,
        0, 0, 0,
    )

    # package attribute: raw string and TYPE_STRING typed value.
    package_attribute = struct.pack(
        "<IIIHBBI",
        no_index,
        1,              # name: package
        3,              # raw string: package name
        8, 0, 0x03, 3, # Res_value(TYPE_STRING, string index)
    )
    # versionCode attribute: TYPE_INT_DEC, typed data.
    version_attribute = struct.pack(
        "<IIIHBBI",
        no_index,
        2,              # name: versionCode
        no_index,
        8, 0, 0x10, version_code,
    )
    element_body = node_header + attribute_extension + package_attribute + version_attribute
    element_chunk = struct.pack("<HHI", 0x0102, 16, 8 + len(element_body)) + element_body

    xml_size = 8 + len(string_pool) + len(element_chunk)
    xml_header = struct.pack("<HHI", 0x0003, 8, xml_size)
    return xml_header + string_pool + element_chunk


def make_apk(path: Path, *, abi: str = "armeabi-v7a", elf_class: int = 1,
             machine: int = 40, manifest: bytes | None = None) -> None:
    if manifest is None:
        manifest = make_text_manifest()
    with zipfile.ZipFile(path, "w") as apk:
        apk.writestr("AndroidManifest.xml", manifest)
        apk.writestr(f"lib/{abi}/libPVZ2.so", make_elf(elf_class, machine))


class ElfHeaderTests(unittest.TestCase):
    def test_accepts_arm32_shared_library(self) -> None:
        result = parse_elf_header(make_elf(1, 40))
        self.assertEqual(result["architecture"], "ARM32")
        self.assertEqual(result["elf_class"], 32)

    def test_accepts_arm64_shared_library(self) -> None:
        result = parse_elf_header(make_elf(2, 183))
        self.assertEqual(result["architecture"], "ARM64")
        self.assertEqual(result["elf_class"], 64)

    def test_rejects_wrong_machine(self) -> None:
        with self.assertRaises(PackageInspectionError):
            parse_elf_header(make_elf(2, 40))

    def test_rejects_big_endian(self) -> None:
        with self.assertRaises(PackageInspectionError):
            parse_elf_header(make_elf(1, 40, endian=2))

    def test_rejects_non_shared_elf(self) -> None:
        with self.assertRaises(PackageInspectionError):
            parse_elf_header(make_elf(1, 40, elf_type=2))

    def test_rejects_truncated_header(self) -> None:
        with self.assertRaises(PackageInspectionError):
            parse_elf_header(b"\x7fELF\x01\x01")


class AndroidManifestTests(unittest.TestCase):
    def test_parses_text_manifest_package_and_version(self) -> None:
        result = parse_android_manifest(make_text_manifest())
        self.assertEqual(result["package_name"], PACKAGE)
        self.assertEqual(result["version_code"], VERSION_CODE)
        self.assertIsNone(result["version_code_major"])

    def test_parses_binary_android_xml_manifest(self) -> None:
        result = parse_android_manifest(make_binary_manifest())
        self.assertEqual(result["package_name"], PACKAGE)
        self.assertEqual(result["version_code"], VERSION_CODE)

    def test_rejects_truncated_binary_manifest(self) -> None:
        with self.assertRaises(ManifestParseError):
            parse_android_manifest(b"\x03\x00\x08\x00\x10\x00\x00\x00")

    def test_rejects_manifest_without_version_code(self) -> None:
        bad = (
            '<manifest xmlns:android="http://schemas.android.com/apk/res/android" '
            f'package="{PACKAGE}"></manifest>'
        ).encode("utf-8")
        with self.assertRaises(ManifestParseError):
            parse_android_manifest(bad)

    def test_parses_decimal_version_code_with_leading_zeroes(self) -> None:
        xml = (
            '<manifest xmlns:android="http://schemas.android.com/apk/res/android" '
            f'package="{PACKAGE}" android:versionCode="00042"></manifest>'
        ).encode("utf-8")
        self.assertEqual(parse_android_manifest(xml)["version_code"], 42)


class ApkTests(unittest.TestCase):
    def test_detects_arm64_library_without_extracting(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            apk_path = Path(tmp) / "sample.apk"
            make_apk(apk_path, abi="arm64-v8a", elf_class=2, machine=183)
            report = inspect_apk(apk_path)
            self.assertEqual(report["native_libraries"][0]["architecture"], "ARM64")
            self.assertEqual(report["android_manifest"]["package_name"], PACKAGE)
            self.assertFalse((Path(tmp) / "libPVZ2.so").exists())

    def test_rejects_library_in_wrong_abi_folder(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            apk_path = Path(tmp) / "sample.apk"
            make_apk(apk_path, abi="armeabi-v7a", elf_class=2, machine=183)
            with self.assertRaises(PackageInspectionError):
                inspect_apk(apk_path)

    def test_requires_android_manifest(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            apk_path = Path(tmp) / "sample.apk"
            with zipfile.ZipFile(apk_path, "w") as apk:
                apk.writestr("lib/armeabi-v7a/libPVZ2.so", make_elf(1, 40))
            with self.assertRaises(PackageInspectionError):
                inspect_apk(apk_path)

    def test_reports_expected_obb_name_but_not_verified_pairing(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            apk_path = Path(tmp) / "sample.apk"
            obb_path = Path(tmp) / f"main.{VERSION_CODE}.{PACKAGE}.obb"
            make_apk(apk_path)
            obb_path.write_bytes(b"test-only obb placeholder")
            report = build_report(apk_path, obb_path)
            self.assertEqual(report["obb"]["expected_main_obb_filename"], obb_path.name)
            self.assertTrue(report["obb"]["filename_matches_apk_metadata"])
            self.assertFalse(report["obb"]["pairing_verified"])
            self.assertFalse(report["extraction_performed"])

    def test_flags_obb_filename_mismatch(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            apk_path = Path(tmp) / "sample.apk"
            obb_path = Path(tmp) / "main.999.other.package.obb"
            make_apk(apk_path)
            obb_path.write_bytes(b"test-only obb placeholder")
            report = build_report(apk_path, obb_path)
            self.assertFalse(report["obb"]["filename_matches_apk_metadata"])
            self.assertFalse(report["obb"]["pairing_verified"])

    def test_does_not_guess_obb_filename_with_version_code_major(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            apk_path = Path(tmp) / "sample.apk"
            obb_path = Path(tmp) / f"main.{VERSION_CODE}.{PACKAGE}.obb"
            manifest = (
                '<manifest xmlns:android="http://schemas.android.com/apk/res/android" '
                f'package="{PACKAGE}" android:versionCode="{VERSION_CODE}" '
                'android:versionCodeMajor="1"></manifest>'
            ).encode("utf-8")
            make_apk(apk_path, manifest=manifest)
            obb_path.write_bytes(b"test-only obb placeholder")
            report = build_report(apk_path, obb_path)
            self.assertIsNone(report["obb"]["expected_main_obb_filename"])
            self.assertIsNone(report["obb"]["filename_matches_apk_metadata"])
            self.assertFalse(report["obb"]["pairing_verified"])


if __name__ == "__main__":
    unittest.main()
