#!/usr/bin/env bash
set -euo pipefail
export PATH="$HOME/tools/node-v26.13.0/bin:$PATH"
export JAVA_HOME="/usr/lib/jvm/java-25-openjdk-amd64"
export GHIDRA_INSTALL_DIR="$HOME/tools/ghidra_12.1.4/ghidra_12.1.4_PUBLIC"
REA="$HOME/tools/rea/node_modules/.bin/rea"
"$REA" doctor --json > "$HOME/pvz2-analysis/reports/rea-doctor-ghidra.json" || true
python3 - <<'PY'
import json, pathlib
p=pathlib.Path.home()/"pvz2-analysis/reports/rea-doctor-ghidra.json"
d=json.loads(p.read_text())
print("healthy:",d.get("healthy"),"environment_healthy:",d.get("environment_healthy"))
for x in d.get("checks",[]):
    if x.get("name") in {"node","host","ghidra"}:
        print(x.get("name"),"ok=",x.get("ok"),"classification=",x.get("classification"),"detail=",x.get("detail"))
for x in d.get("providerInspections",[]):
    if x.get("id")=="ghidra":
        print("provider configured=",x.get("configured"),"available=",x.get("available"),"version=",x.get("providerVersion"))
        for c in x.get("checks",[]):
            print(" ",c.get("name"),c.get("ok"),c.get("code"),c.get("detail"))
PY
echo "=== PROVIDERS ==="
"$REA" providers --format toon
echo "=== FUNCTION COMMAND ==="
"$REA" function --help
echo "=== DECOMPILE COMMAND ==="
"$REA" decompile --help
