from pathlib import Path
from zipfile import ZipFile

root = Path.home() / "tools/ghidra_12.1.4/ghidra_12.1.4_PUBLIC/Ghidra"
terms = [b"Decompiler Switch Analysis", b"DecompilerSwitchAnalyzer"]
for jar in root.rglob("*.jar"):
    try:
        with ZipFile(jar) as archive:
            for name in archive.namelist():
                if not name.endswith(".class"):
                    continue
                try:
                    data = archive.read(name)
                except Exception:
                    continue
                if terms[0] in data or terms[1] in data:
                    print("FOUND", jar, name,
                          "name_string=", terms[0] in data,
                          "class_string=", terms[1] in data)
    except Exception:
        continue
