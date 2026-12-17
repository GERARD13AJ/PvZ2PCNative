#!/usr/bin/env python3
from pathlib import Path
import os
import stat
import zipfile

archive = Path.home() / "Downloads" / "rea-toolchain" / "ghidra_12.1.4_PUBLIC_20260921.zip"
root = Path.home() / ".local" / "opt" / "ghidra_12.1.4_PUBLIC"
if not archive.is_file() or not root.is_dir():
    raise SystemExit("Ghidra archive or extracted installation is missing")

changed = 0
with zipfile.ZipFile(archive) as zf:
    for entry in zf.infolist():
        path = root / entry.filename
        if not path.exists() or entry.is_dir():
            continue
        mode = (entry.external_attr >> 16) & 0o777
        if mode & 0o111:
            os.chmod(path, mode)
            changed += 1

print(f"Restored executable bits on {changed} Ghidra files")
for rel in (
    "support/analyzeHeadless",
    "support/launch.sh",
    "Ghidra/Features/Decompiler/os/linux_x86_64/decompile",
):
    p = root / rel
    print(f"{rel}: exists={p.exists()} executable={bool(p.exists() and os.access(p, os.X_OK))}")
