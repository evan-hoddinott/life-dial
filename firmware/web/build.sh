#!/usr/bin/env bash
# Build the browser Dial: the unmodified firmware sources + web stubs -> dist/.
set -euo pipefail
cd "$(dirname "$0")"
source "${EMSDK:-$HOME/dev/ops/emsdk}/emsdk_env.sh" >/dev/null 2>&1
mkdir -p dist
em++ -std=c++17 -O2 -Wall -Wno-format-truncation -Wno-missing-field-initializers -Wno-missing-braces \
  -I stubs -I ../src platform.cpp ../src/{main,audio,game,gfx,ui,tour}.cpp \
  -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_web_turn,_web_button,_web_touch,_web_serial,_web_screen,_web_brightness,_web_audio \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU16,HEAPF32,stringToNewUTF8 \
  -sALLOW_MEMORY_GROWTH=0 -sINITIAL_MEMORY=33554432 -sENVIRONMENT=web \
  -o dist/dial.js
cp index.html dist/
echo "built $(du -sh dist | cut -f1) in web/dist"
