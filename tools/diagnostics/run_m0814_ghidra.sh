#!/usr/bin/env bash
set -uo pipefail
export JAVA_HOME=/usr/lib/jvm/java-25-openjdk-amd64
GH=/home/gerard/tools/ghidra_12.1.4/ghidra_12.1.4_PUBLIC
TARGET=/home/gerard/pvz2-analysis/input/libPVZ2-13.5.2.so
OUT=/home/gerard/pvz2-analysis/reports/m0814-targeted-noanalysis.log
"$GH/support/analyzeHeadless" /home/gerard/pvz2-analysis/ghidra-m0814 PvzM0814 \
  -import "$TARGET" -noanalysis \
  -scriptPath /home/gerard/pvz2-analysis/scripts \
  -postScript PvzTargeted.java \
  0x2334234:thumb:0x100 \
  0x750b1c:arm:0x120 \
  0x85568c:arm:0x120 \
  -deleteProject > "$OUT" 2>&1
RC=$?
echo "HEADLESS_EXIT=$RC"
echo "REPORT=$OUT"
tail -n 180 "$OUT"
exit "$RC"
