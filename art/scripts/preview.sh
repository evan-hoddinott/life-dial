#!/usr/bin/env bash
# Composite a life total over frame N of each theme's background at device
# scale (240x240). Usage: scripts/preview.sh <number> [frame] [out.png]
set -euo pipefail
cd "$(dirname "$0")/.."
NUM=${1:-20} FRAME=${2:-0} OUT=${3:-export/preview_life${1:-20}.png}
CW=34 CH=48 ADV=33 S=120 COLS=6   # cell size, advance (outlines overlap 1px), bg size, sheet columns
W=$(( ${#NUM} * ADV + 1 ))
X0=$(( (S - W) / 2 )) Y0=$(( (S - CH) / 2 ))
BX=$(( FRAME % COLS * S )) BY=$(( FRAME / COLS * S ))

tiles=()
for T in R U G W B; do
  args=( \( "export/bg_${T}_sheet.png" -crop ${S}x${S}+${BX}+${BY} +repage -background black -flatten \) )
  for (( i = 0; i < ${#NUM}; i++ )); do
    d=${NUM:i:1}
    args+=( \( export/digits_strip.png -crop ${CW}x${CH}+$(( d * CW ))+0 +repage \)
            -geometry +$(( X0 + i * ADV ))+${Y0} -composite )
  done
  tmp=$(mktemp --suffix=.png); tiles+=("$tmp")
  magick "${args[@]}" -filter point -resize 200% "$tmp"
done
magick "${tiles[@]}" +append "$OUT"
rm -f "${tiles[@]}"
echo "$OUT"
