#!/usr/bin/env bash
set -euo pipefail
mkdir -p "$HOME/tools/ghidra_12.1.4"
cd /tmp
curl -fL --retry 3 -o ghidra_12.1.4_PUBLIC_20260921.zip https://github.com/NationalSecurityAgency/ghidra/releases/download/Ghidra_12.1.4_build/ghidra_12.1.4_PUBLIC_20260921.zip
echo "ddac49f903da9d5bac833e5cc79395098b9c33cfd3279be5f31bd00387d2d4db  ghidra_12.1.4_PUBLIC_20260921.zip" > ghidra-12.1.4.sha256
sha256sum -c ghidra-12.1.4.sha256
unzip -q ghidra_12.1.4_PUBLIC_20260921.zip -d "$HOME/tools/ghidra_12.1.4"
find "$HOME/tools/ghidra_12.1.4" -maxdepth 5 \( -type f -name analyzeHeadless -o -type f -name ghidraRun \) -print | head -10
