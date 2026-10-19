#!/usr/bin/env bash
# Regenerate every sprite and export from the Lua sources.
set -euo pipefail
cd "$(dirname "$0")/.."
for s in palette digits bg icons font fx screens; do
  aseprite -b --script-param root="$PWD" --script "scripts/make_${s}.lua"
done
scripts/preview.sh 20 >/dev/null
aseprite -b --script-param root="$PWD" --script-param out="$PWD/../firmware/src/assets_gen.h" --script scripts/export_firmware.lua
