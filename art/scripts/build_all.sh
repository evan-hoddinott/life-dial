#!/usr/bin/env bash
# Regenerate every sprite and export from the Lua sources.
set -euo pipefail
cd "$(dirname "$0")/.."
for s in palette digits bg icons font fx screens callouts extras mascot dial cards gloves; do
  aseprite -b --script-param root="$PWD" --script "scripts/make_${s}.lua"
done
cp export/card_art.png export/card_art.json ../firmware/web/demo/  # the demo game's card faces
aseprite -b --script-param root="$PWD" --script-param scale=3 --script-param name=digits_md --script scripts/make_digits.lua
scripts/preview.sh 20 >/dev/null
aseprite -b --script-param root="$PWD" --script-param out="$PWD/../firmware/src/assets_gen.h" --script scripts/export_firmware.lua
