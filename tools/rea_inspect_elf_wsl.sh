#!/usr/bin/env bash
set -euo pipefail
export PATH="$HOME/tools/node-v26.13.0/bin:$PATH"
export JAVA_HOME="/usr/lib/jvm/java-25-openjdk-amd64"
export GHIDRA_INSTALL_DIR="$HOME/tools/ghidra_12.1.4/ghidra_12.1.4_PUBLIC"
REA="$HOME/tools/rea/node_modules/.bin/rea"
TARGET="$HOME/pvz2-analysis/input/libPVZ2-13.5.2.so"
OUT="$HOME/pvz2-analysis/reports/rea-inspect-libpvz2.toon"
echo "Starting REA/Ghidra inspection of verified ELF32 ARM binary..."
"$REA" inspect "$TARGET" --provider ghidra --format toon --token-limit 10000 > "$OUT"
echo "INSPECT_EXIT=$?"
echo "REPORT=$OUT"
wc -l "$OUT"
sed -n '1,240p' "$OUT"
