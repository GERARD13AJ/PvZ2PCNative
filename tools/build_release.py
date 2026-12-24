"""Assemble the PvZ2 PC Native release package (no publishing).

  python tools/build_release.py <version> <previous version> <PUBLICAR dir> <launcher exe> <engine exe> <novedades.txt> [path in the package=file]...

Copies the previous package's fixed files (licences, runtime DLLs, tools), puts in
the new engine and launcher, rewrites the version texts, the SHA-256 manifest and
the zip. Refuses to run if the target exists or a game file slipped in.
"""
from __future__ import annotations

import datetime
import hashlib
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

FORBIDDEN = re.compile(r"\.(apk|xapk|obb|so|rsb|rton|wem|bnk|pam|ptx|dat)$|^Datos/", re.I)


def sha(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def replace_once(text: str, pattern: str, new: str) -> str:
    text, n = re.subn(pattern, lambda _: new, text, count=1, flags=re.S | re.M)
    if n != 1:
        raise SystemExit(f"pattern not found: {pattern}")
    return text


def main() -> int:
    if len(sys.argv) < 7 or any("=" not in a for a in sys.argv[7:]):
        print(__doc__)
        return 2
    version, previous = sys.argv[1], sys.argv[2]
    out, launcher, engine, news = map(Path, sys.argv[3:7])
    old, new = out / f"PvZ2PCNative_{previous}-alfa", out / f"PvZ2PCNative_{version}-alfa"
    archive = out / f"{new.name}.zip"
    if new.exists() or archive.exists():
        raise SystemExit(f"already exists: {new} / {archive}")
    identity = re.search(rb"\b(M\d+\.\d+\.\d+) \(build (m\d+)\)", engine.read_bytes())
    if not identity:
        raise SystemExit("the engine carries no identity string")
    motor, build = (g.decode() for g in identity.groups())

    shutil.copytree(old, new)
    shutil.copyfile(engine, new / "JUGAR/pvz2native.exe")
    shutil.copyfile(launcher, new / "Launcher/PVZ2 PC Native Launcher.exe")
    for name, source in (a.split("=", 1) for a in sys.argv[7:]):   # new or newer files, as the world's builder
        shutil.copyfile(source, new / name)
    for tool in (new / "herramientas").glob("*.py"):
        shutil.copyfile(Path(__file__).parent / tool.name, tool)

    def edit(name: str, *changes: tuple[str, str]) -> None:
        path = new / name
        text = path.read_bytes().decode("utf-8")
        nl = "\r\n" if "\r\n" in text else "\n"
        text = text.replace("\r\n", "\n")
        for pattern, value in changes:
            text = replace_once(text, pattern, value)
        path.write_bytes(text.replace("\n", nl).encode("utf-8"))

    edit("JUGAR/VERSION.txt",
         (r"^Version del producto: .*?$", f"Version del producto: {version} Alfa"),
         (r"^Motor: .*?$", f"Motor: {motor} (build {build})"))
    if "emulate_iap" in (new / "JUGAR/config.ini").read_text(encoding="utf-8"):
        # Text left over from upstream; the engine has not had this option for a long time.
        edit("JUGAR/config.ini", (r"^; Emulated in-app purchases:.*?^emulate_iap = \d\n", ""),
             (r" The store does NOT need this -- it is emulated locally\.", ""))
    edit("LEEME.txt",
         (r"versión \d+\.\d+\.\d+ ALFA", f"versión {version} ALFA"),
         (r"^Novedades de esta distribución.*?\n\nRequisitos",
          f"Novedades de esta distribución {version}-alfa (Motor {motor})\n" + "-" * 57 + "\n" +
          news.read_text(encoding="utf-8").strip() + "\n\nRequisitos"),
         (r"Instalar_PvZ2PCNative_\d+\.\d+\.\d+-alfa\.exe", f"Instalar_PvZ2PCNative_{version}-alfa.exe"))
    info = json.loads((new / "paquete.json").read_text(encoding="utf-8-sig"))
    info.update(version=version, engine=motor,
                buildDateUtc=datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"))
    (new / "paquete.json").write_text(json.dumps(info, indent=4, ensure_ascii=False), encoding="utf-8")

    manifest = new / "MANIFIESTO_SHA256.json"
    manifest.unlink()
    files = sorted(p.relative_to(new).as_posix() for p in new.rglob("*") if p.is_file())
    bad = [f for f in files if FORBIDDEN.search(f)]
    if bad:
        raise SystemExit(f"game or user files in the package: {bad}")
    manifest.write_text(json.dumps({f: sha(new / f) for f in files}, indent=2, ensure_ascii=False), encoding="utf-8")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name in files + [manifest.name]:
            z.write(new / name, name)  # files at the root: the installer needs it that way
    print(f"{archive} {archive.stat().st_size} B sha256={sha(archive)} files={len(files) + 1} engine={motor}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
