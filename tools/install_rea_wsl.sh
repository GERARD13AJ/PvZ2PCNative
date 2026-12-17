#!/usr/bin/env bash
set -euo pipefail
export PATH="$HOME/tools/node-v26.13.0/bin:$PATH"
mkdir -p "$HOME/tools/rea" "$HOME/pvz2-analysis/input" "$HOME/pvz2-analysis/work"
cd "$HOME/tools/rea"
if [ ! -f package.json ]; then
  npm init -y >/dev/null
fi
npm install --save-exact --no-audit --no-fund --ignore-scripts rea-agents@6.8.0
node --version
npm --version
./node_modules/.bin/rea --help >/tmp/rea-help.txt
echo "REA_CLI_EXIT=$?"
./node_modules/.bin/rea doctor --json
