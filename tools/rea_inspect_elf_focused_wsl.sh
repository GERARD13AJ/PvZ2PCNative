#!/usr/bin/env bash
set -euo pipefail
export PATH="$HOME/tools/node-v26.13.0/bin:$PATH"
export JAVA_HOME="/usr/lib/jvm/java-25-openjdk-amd64"
export GHIDRA_INSTALL_DIR="$HOME/tools/ghidra_12.1.4/ghidra_12.1.4_PUBLIC"
export REA_GHIDRA_STARTUP_TIMEOUT_MS=900000
export REA_GHIDRA_DISABLED_ANALYZERS="Decompiler Switch Analysis,Call-Fixup Installer,Non-Returning Functions - Discovered"
REA="$HOME/tools/rea/node_modules/.bin/rea"
TARGET="$HOME/pvz2-analysis/input/libPVZ2-13.5.2.so"
OUT="$HOME/pvz2-analysis/reports/rea-inspect-libpvz2-focused-v3.toon"
echo "=== FOCUSED REA/GHIDRA INSPECTION V3 ==="
echo "Timeout ms: $REA_GHIDRA_STARTUP_TIMEOUT_MS"
echo "Disabled analyzers: $REA_GHIDRA_DISABLED_ANALYZERS"
sha256sum "$TARGET"
"$REA" inspect "$TARGET" --provider ghidra --format toon --token-limit 8000 > "$OUT"
status=$?
echo "INSPECT_EXIT=$status"
echo "REPORT=$OUT"
wc -l "$OUT"
sed -n '1,220p' "$OUT"
exit "$status"
