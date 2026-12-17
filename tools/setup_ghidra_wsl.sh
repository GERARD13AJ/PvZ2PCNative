#!/usr/bin/env bash
set -euo pipefail

echo "=== Java 25 ==="
java -version
javac -version

echo "=== Node.js 26.13.0 private ==="
mkdir -p "$HOME/tools" "$HOME/pvz2-analysis/input" "$HOME/pvz2-analysis/work"
cd /tmp
curl -fL --retry 3 -o node-v26.13.0-linux-x64.tar.xz https://nodejs.org/dist/v26.13.0/node-v26.13.0-linux-x64.tar.xz
curl -fL --retry 3 -o SHASUMS256.txt https://nodejs.org/dist/v26.13.0/SHASUMS256.txt
grep " node-v26.13.0-linux-x64.tar.xz$" SHASUMS256.txt > node.sha256
sha256sum -c node.sha256
mkdir -p "$HOME/tools/node-v26.13.0"
tar -xJf node-v26.13.0-linux-x64.tar.xz --strip-components=1 -C "$HOME/tools/node-v26.13.0"
export PATH="$HOME/tools/node-v26.13.0/bin:$PATH"
node --version
npm --version

echo "=== Official Ghidra 12.2 ==="
cd /tmp
curl -fL --retry 3 -o ghidra_12.2_PUBLIC_20261016.zip https://github.com/NationalSecurityAgency/ghidra/releases/download/Ghidra_12.2_build/ghidra_12.2_PUBLIC_20261016.zip
echo "2c2cd776db3c1f6a097ba418922378ac3649cadd5e844a6f5f088ae628a7be67  ghidra_12.2_PUBLIC_20261016.zip" > ghidra.sha256
sha256sum -c ghidra.sha256
mkdir -p "$HOME/tools/ghidra_12.2"
unzip -q ghidra_12.2_PUBLIC_20261016.zip -d "$HOME/tools/ghidra_12.2"

echo "=== Ghidra layout ==="
find "$HOME/tools/ghidra_12.2" -maxdepth 5 \( -type f -name analyzeHeadless -o -type f -name ghidraRun \) -print | head -10
echo "=== INSTALL COMPLETE ==="
