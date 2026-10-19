# Life counter art

Pixel art for the M5Stack Dial (GC9A01, 240×240 round). Everything is drawn at
**120×120 native and scaled 2× on device**, in **indexed color** with one locked
32-color palette, so firmware can re-theme by remapping palette indices.

Regenerate (requires `aseprite` on PATH, built from source in `~/dev/ops/aseprite`):

```bash
aseprite -b --script-param root="$PWD" --script scripts/make_palette.lua
aseprite -b --script-param root="$PWD" --script scripts/make_digits.lua
aseprite -b --script-param root="$PWD" --script scripts/make_bg.lua
scripts/preview.sh 20        # composite preview, all themes
```

| Asset | Source | Export | Notes |
|---|---|---|---|
| Palette | `scripts/palette.lua` | `palette/lifecounter.gpl` | idx 0 transparent; 1–8 neutrals; 5-step ramps R U G W B |
| Digits | `sprites/digits.aseprite` | `export/digits_strip.png` + json | 0–9, minus, plus; 34×48 cells, draw with 33px advance; layers fill / outline / shadow |
| Background | `sprites/bg_<T>.aseprite` | `export/bg_<T>_sheet.png` (6 cols) + gif | 24 frames × 100 ms seamless loop; layers swirl / rim |

Recoloring the digit fill: it only uses indices 6, 7, 8 (light, pale, cream);
map them onto a ramp's top three steps for damage/gain flashes.
