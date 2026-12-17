#!/usr/bin/env bash
set -euo pipefail

TOOLS="$HOME/.local/opt"
BIN="$HOME/.local/bin"
DL="$HOME/Downloads/rea-toolchain"
mkdir -p "$TOOLS" "$BIN" "$DL"
export PATH="$BIN:$PATH"
cd "$DL"

echo "=== Resolve official Temurin JDK 25 binary ==="
curl -fsSL "https://api.adoptium.net/v3/assets/latest/25/hotspot?architecture=x64&image_type=jdk&os=linux&vendor=eclipse" -o temurin25.json
python3 - temurin25.json > temurin25.env <<'PY'
import json
import sys
package = json.load(open(sys.argv[1], encoding="utf-8"))[0]["binary"]["package"]
print("JDK_NAME=" + package["name"])
print("JDK_URL=" + package["link"])
print("JDK_SHA256=" + package["checksum"])
PY
source temurin25.env
printf 'Asset: %s\nSHA-256: %s\n' "$JDK_NAME" "$JDK_SHA256"

echo "=== Download and verify Temurin JDK ==="
curl -fL --retry 3 --retry-delay 2 -o "$JDK_NAME" "$JDK_URL"
printf '%s  %s\n' "$JDK_SHA256" "$JDK_NAME" | sha256sum -c -

JDK_DIR="$TOOLS/temurin-25"
mkdir -p "$JDK_DIR"
tar -xzf "$JDK_NAME" -C "$JDK_DIR" --strip-components=1
ln -sfn "$JDK_DIR" "$TOOLS/jdk-25"
export JAVA_HOME="$TOOLS/jdk-25"
export PATH="$JAVA_HOME/bin:$BIN:$PATH"

echo "=== Verify JDK ==="
java -version
javac -version
test -x "$JAVA_HOME/bin/java"
test -x "$JAVA_HOME/bin/javac"
echo "JDK_HOME=$JAVA_HOME"
