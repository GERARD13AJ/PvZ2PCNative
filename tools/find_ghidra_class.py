from pathlib import Path
from zipfile import ZipFile
import sys

needle = sys.argv[1].encode("ascii")
root = Path.home() / "tools/ghidra_12.1.4/ghidra_12.1.4_PUBLIC/Ghidra"
for jar in root.rglob("*.jar"):
    try:
        with ZipFile(jar) as archive:
            for name in archive.namelist():
                if name.endswith(".class") and needle in archive.read(name):
                    print(jar, name)
    except Exception:
        pass
