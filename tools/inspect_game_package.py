#!/usr/bin/env python3
"""Inspect a user-supplied PvZ2 APK/OBB without extracting or modifying game files.

Only Python's standard library is used. The tool reports native library ABI,
ELF metadata, and SHA-256 hashes. It does not claim that an OBB matches an APK:
that requires validating the Android package/version metadata and game release.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
import zipfile
from pathlib import Path
from typing import BinaryIO, Any

try:
    from .android_manifest import parse_android_manifest
except ImportError:  # direct execution: python tools\\inspect_game_package.py
    from android_manifest import parse_android_manifest

APK_LIBRARIES = {
    "lib/armeabi-v7a/libPVZ2.so": ("ARM32", 1, 40),
    "lib/arm64-v8a/libPVZ2.so": ("ARM64", 2, 183),
}
ELF_MAGIC = b"\x7fELF"


class PackageInspectionError(Exception):
    """Raised when an APK, ELF library, or OBB cannot be inspected safely."""


def sha256_stream(stream: BinaryIO) -> str:
    digest = hashlib.sha256()
    while True:
        chunk = stream.read(1024 * 1024)
        if not chunk:
            break
        digest.update(chunk)
    return digest.hexdigest()


def sha256_file(path: Path) -> str:
    try:
        with path.open("rb") as stream:
            return sha256_stream(stream)
    except OSError as exc:
        raise PackageInspectionError(f"No se puede leer {path}: {exc}") from exc


def parse_elf_header(data: bytes) -> dict[str, Any]:
    """Validate the ELF identification and machine type for PvZ2 ARM libraries."""
    if len(data) < 20:
        raise PackageInspectionError("Cabecera ELF truncada: se necesitan al menos 20 bytes.")
    if data[:4] != ELF_MAGIC:
        raise PackageInspectionError("El archivo no tiene la firma ELF.")

    elf_class = data[4]
    data_encoding = data[5]
    ident_version = data[6]
    if data_encoding != 1:
        raise PackageInspectionError("Solo se admite ELF little-endian.")
    if ident_version != 1:
        raise PackageInspectionError(f"Versión ELF EI_VERSION no admitida: {ident_version}.")

    if elf_class == 1:
        architecture = "ARM32"
        expected_machine = 40  # EM_ARM
        header_size = 52
    elif elf_class == 2:
        architecture = "ARM64"
        expected_machine = 183  # EM_AARCH64
        header_size = 64
    else:
        raise PackageInspectionError(f"Clase ELF desconocida: {elf_class}.")

    if len(data) < header_size:
        raise PackageInspectionError(
            f"Cabecera ELF{32 if elf_class == 1 else 64} truncada: "
            f"se necesitan {header_size} bytes."
        )

    e_type, machine = struct.unpack_from("<HH", data, 16)
    if e_type != 3:  # ET_DYN
        raise PackageInspectionError(f"Tipo ELF {e_type}; se esperaba ET_DYN (biblioteca compartida).")
    if machine != expected_machine:
        raise PackageInspectionError(
            f"Arquitectura incompatible: ELF indica e_machine={machine}; "
            f"{architecture} requiere {expected_machine}."
        )

    return {
        "architecture": architecture,
        "elf_class": 32 if elf_class == 1 else 64,
        "endianness": "little",
        "elf_type": "ET_DYN",
        "machine": machine,
        "header_size": header_size,
    }


def inspect_apk(apk_path: Path) -> dict[str, Any]:
    if not apk_path.is_file():
        raise PackageInspectionError(f"No existe el APK: {apk_path}")

    libraries: list[dict[str, Any]] = []
    try:
        with zipfile.ZipFile(apk_path, "r") as apk:
            names = set(apk.namelist())
            if "AndroidManifest.xml" not in names:
                raise PackageInspectionError("El APK no contiene AndroidManifest.xml.")
            manifest_info = apk.getinfo("AndroidManifest.xml")
            manifest_limit = 16 * 1024 * 1024
            if manifest_info.file_size > manifest_limit:
                raise PackageInspectionError("AndroidManifest.xml supera el límite de 16 MiB.")
            try:
                with apk.open("AndroidManifest.xml", "r") as manifest_stream:
                    manifest_data = manifest_stream.read(manifest_limit + 1)
                if len(manifest_data) > manifest_limit:
                    raise PackageInspectionError("AndroidManifest.xml descomprimido supera 16 MiB.")
                manifest = parse_android_manifest(manifest_data)
            except (ValueError, TypeError, KeyError) as exc:
                raise PackageInspectionError(f"No se puede analizar AndroidManifest.xml: {exc}") from exc

            for member, (expected_arch, _, _) in APK_LIBRARIES.items():
                if member not in names:
                    continue
                try:
                    with apk.open(member, "r") as stream:
                        header = stream.read(64)
                        elf = parse_elf_header(header)
                        # Hash the decompressed library directly from the APK; no extraction.
                        digest = hashlib.sha256()
                        digest.update(header)
                        while True:
                            chunk = stream.read(1024 * 1024)
                            if not chunk:
                                break
                            digest.update(chunk)
                except (OSError, zipfile.BadZipFile, RuntimeError) as exc:
                    raise PackageInspectionError(f"No se pudo leer {member}: {exc}") from exc

                if elf["architecture"] != expected_arch:
                    raise PackageInspectionError(
                        f"{member}: la ruta declara {expected_arch}, "
                        f"pero la cabecera ELF indica {elf['architecture']}."
                    )
                libraries.append({
                    "apk_member": member,
                    **elf,
                    "sha256": digest.hexdigest(),
                })
    except zipfile.BadZipFile as exc:
        raise PackageInspectionError(f"El APK no es un ZIP válido: {exc}") from exc
    except OSError as exc:
        raise PackageInspectionError(f"No se puede abrir el APK: {exc}") from exc

    if not libraries:
        raise PackageInspectionError(
            "No se ha encontrado libPVZ2.so en lib/armeabi-v7a/ ni lib/arm64-v8a/."
        )

    return {
        "apk": str(apk_path.resolve()),
        "apk_sha256": sha256_file(apk_path),
        "android_manifest": manifest,
        "native_libraries": libraries,
    }


def build_report(apk_path: Path, obb_path: Path | None) -> dict[str, Any]:
    apk_result = inspect_apk(apk_path)
    obb_result: dict[str, Any] | None = None
    if obb_path is not None:
        if not obb_path.is_file():
            raise PackageInspectionError(f"No existe el OBB indicado: {obb_path}")
        manifest = apk_result["android_manifest"]
        expected_name = None
        filename_matches = None
        if manifest["version_code_major"] in (None, 0):
            expected_name = f"main.{manifest['version_code']}.{manifest['package_name']}.obb"
            filename_matches = obb_path.name.casefold() == expected_name.casefold()
        obb_result = {
            "path": str(obb_path.resolve()),
            "filename": obb_path.name,
            "size_bytes": obb_path.stat().st_size,
            "sha256": sha256_file(obb_path),
            "expected_main_obb_filename": expected_name,
            "filename_matches_apk_metadata": filename_matches,
            "pairing_verified": False,
            "pairing_note": (
                "El nombre del OBB coincide con el patrón main.<versionCode>.<package>.obb; "
                "esto solo valida la nomenclatura, no el contenido ni la versión interna."
                if filename_matches is True else
                "El nombre del OBB no coincide con el patrón main.<versionCode>.<package>.obb."
                if filename_matches is False else
                "El APK usa versionCodeMajor; la nomenclatura OBB no se infiere automáticamente."
            ) + " La pareja APK/OBB requiere comprobar además el contenido y la versión del juego."
        }

    return {
        "schema_version": 1,
        "tool": "PVZ2 PC Native package inspector",
        "apk": apk_result,
        "obb": obb_result,
        "extraction_performed": False,
        "game_files_modified": False,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Inspecciona package/versionCode y ABI/ELF del APK sin extraerlo."
    )
    parser.add_argument("--apk", required=True, type=Path, help="Ruta al APK original del usuario.")
    parser.add_argument("--obb", type=Path, help="Ruta al OBB que se desea comprobar.")
    parser.add_argument("--report", type=Path, help="Guarda el informe JSON en esta ruta.")
    args = parser.parse_args(argv)

    try:
        report = build_report(args.apk, args.obb)
    except (PackageInspectionError, OSError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    rendered = json.dumps(report, indent=2, ensure_ascii=False)
    if args.report:
        try:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(rendered + "\n", encoding="utf-8")
        except OSError as exc:
            print(f"ERROR al guardar el informe: {exc}", file=sys.stderr)
            return 2
    print(rendered)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
