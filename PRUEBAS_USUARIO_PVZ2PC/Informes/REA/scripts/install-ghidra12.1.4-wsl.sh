#!/usr/bin/env bash
set -euo pipefail

TOOLS="$HOME/.local/opt"
DL="$HOME/Downloads/rea-toolchain"
mkdir -p "$TOOLS" "$DL"
cd "$DL"

FILE="ghidra_12.1.4_PUBLIC_20260921.zip"
URL="https://github.com/NationalSecurityAgency/ghidra/releases/download/Ghidra_12.1.4_build/$FILE"
EXPECTED="ddac49f903da9d5bac833e5cc79395098b9c33cfd3279be5f31bd00387d2d4db"

echo "=== Download official Ghidra 12.1.4 ==="
curl -fL --retry 3 --retry-delay 2 -o "$FILE" "$URL"
printf '%s  %s\n' "$EXPECTED" "$FILE" | sha256sum -c -

echo "=== Extract to isolated user tools directory ==="
STAGE="$TOOLS/ghidra-stage-12.1.4"
TARGET="$TOOLS/ghidra_12.1.4_PUBLIC"
if [ -e "$TARGET" ]; then
  echo "Refusing to overwrite existing $TARGET" >&2
  exit 2
fi
mkdir -p "$STAGE"
python3 - "$FILE" "$STAGE" <<'PY'
import sys
import zipfile
archive, destination = sys.argv[1:3]
with zipfile.ZipFile(archive) as zf:
    bad = zf.testzip()
    if bad:
        raise SystemExit(f"ZIP CRC failure: {bad}")
    zf.extractall(destination)
print("ZIP CRC verified and extracted")
PY

FOUND="$STAGE/ghidra_12.1.4_PUBLIC"
if [ ! -d "$FOUND" ]; then
  echo "Expected Ghidra directory missing after extraction" >&2
  find "$STAGE" -maxdepth 2 -type d -print | head -30
  exit 3
fi
mv "$FOUND" "$TARGET"
rmdir "$STAGE"
test -x "$TARGET/support/analyzeHeadless"
test -f "$TARGET/Ghidra/Features/Decompiler/os/linux_x86_64/decompile"
echo "GHIDRA_INSTALL_DIR=$TARGET"
grep -E 'application.java.min|application.java.max' "$TARGET/Ghidra/application.properties" || true
