#!/usr/bin/env bash
set -euo pipefail
export PATH="$HOME/tools/node-v26.13.0/bin:$PATH"
export JAVA_HOME="/usr/lib/jvm/java-25-openjdk-amd64"
export GHIDRA_INSTALL_DIR="$HOME/tools/ghidra_12.2/ghidra_12.2_PUBLIC"
REA="$HOME/tools/rea/node_modules/.bin/rea"
GAME="/mnt/c/Users/mark1/AppData/Local/PVZ2PCNative/GameVersions/cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b"
RUNTIME="/mnt/c/Users/mark1/Desktop/pvz 2 = pc/PRUEBAS_USUARIO_PVZ2PC/Runtime/M0812"
mkdir -p "$HOME/pvz2-analysis/input" "$HOME/pvz2-analysis/work" "$HOME/pvz2-analysis/reports"
cp -f "$GAME/libPVZ2.so" "$HOME/pvz2-analysis/input/libPVZ2-13.5.2.so"
cp -f "$RUNTIME/nullmem.stdout.log" "$HOME/pvz2-analysis/input/M0812-nullmem.stdout.log"
echo "=== SHA256 INPUT LIBRARY ==="
sha256sum "$HOME/pvz2-analysis/input/libPVZ2-13.5.2.so"
echo "=== JAVA / NODE / GHIDRA ==="
java -version
node --version
"$GHIDRA_INSTALL_DIR/support/analyzeHeadless" -help >/tmp/analyzeHeadless-help.txt 2>&1 || true
head -20 /tmp/analyzeHeadless-help.txt
echo "=== REA DOCTOR ==="
"$REA" doctor --json > "$HOME/pvz2-analysis/reports/rea-doctor.json" || true
python3 - <<'PY'
import json, pathlib
p=pathlib.Path.home()/"pvz2-analysis/reports/rea-doctor.json"
d=json.loads(p.read_text())
print("healthy:",d.get("healthy"))
for x in d.get("checks",[]):
    if x.get("name") in {"node","host","ghidra"}:
        print(x.get("name"),x.get("ok"),x.get("classification"),x.get("detail"))
for x in d.get("providerInspections",[]):
    if x.get("id")=="ghidra":
        print("ghidra provider:",x)
PY
echo "=== REA HELP ==="
"$REA" function --help | head -40
