#!/usr/bin/env bash
# Build the browser Dial: the unmodified firmware sources + web stubs -> dist/.
set -euo pipefail
cd "$(dirname "$0")"
if ! command -v em++ >/dev/null; then
  source "${EMSDK:-$HOME/dev/ops/emsdk}/emsdk_env.sh" >/dev/null 2>&1
fi
mkdir -p dist
em++ -std=c++17 -O2 -Wall -Wno-format-truncation -Wno-missing-field-initializers -Wno-missing-braces \
  -I stubs -I ../src platform.cpp ../src/{main,audio,game,gfx,ui,tour}.cpp \
  -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_web_turn,_web_button,_web_touch,_web_serial,_web_screen,_web_brightness,_web_audio,_web_reboot,_web_warp,_web_table \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU16,HEAP32,HEAPF32,stringToNewUTF8 \
  -sINITIAL_MEMORY=33554432 -sENVIRONMENT=web \
  -o dist/dial.js
sha=$(git rev-parse --short HEAD 2>/dev/null || echo dev)
git diff --quiet HEAD -- .. 2>/dev/null || sha="$sha-dev"
sed "s/__BUILD__/$sha/g" index.html > dist/index.html
cp -r manifest.webmanifest sw.js music.js music icons demo dist/
# version.json: this build + recent commits for the page's "what's new"
git log -12 --format='%h%x1f%cs%x1f%s' 2>/dev/null | python3 -c '
import json, sys
sha, built = sys.argv[1:3]
changes = [dict(zip(("sha", "date", "subject"), l.rstrip("\n").split("\x1f"))) for l in sys.stdin if l.strip()]
json.dump({"sha": sha, "built": built, "changes": changes}, open("dist/version.json", "w"), indent=1)
' "$sha" "$(date -u +%FT%TZ)"
echo "built $(du -sh dist | cut -f1) in web/dist ($sha)"
