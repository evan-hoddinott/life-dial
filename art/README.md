# Life counter art

Pixel art for the M5Stack Dial (GC9A01, 240×240 round). Everything is drawn at
**120×120 native and scaled 2× on device**, in **indexed color** with one locked
32-color palette, so firmware can re-theme by remapping palette indices.

Regenerate (requires `aseprite` on PATH, built from source in `~/dev/ops/aseprite`):

```bash
scripts/build_all.sh         # everything (~5 s)
scripts/preview.sh 20        # composite a life total over all themes
```

`export/art_board.png` shows every asset at a glance.

| Asset | Source | Export | Notes |
|---|---|---|---|
| Palette | `scripts/palette.lua` | `palette/lifecounter.gpl` | idx 0 transparent; 1–8 neutrals; 5-step ramps R U G W B |
| Digits | `sprites/digits.aseprite` | `export/digits_strip.png` + json | 0–9, minus, plus; 34×48 cells, draw with 33px advance; layers fill / outline / shadow |
| Icons | `scripts/make_icons.lua` | `export/icons.png` (8 cols) + json | 16×16; tags = names (life, poison, cmd_damage, energy, experience, rad, monarch, initiative, city_blessing, day, night, defeated, d20, d6, coin, timer, undo, settings, player, history, pip_W/U/B/R/G/C) |
| Font | `scripts/font.lua` | `export/font5x7.png` (16 cols) + json | 5×7 caps, digits, `!?-+/:.` and space; 7×10 cells, 6px advance; frame order = `font.CHARS` |
| Damage FX | `sprites/fx_damage.aseprite` | `export/fx_damage.png` + gif | 32×32, 7 × 50 ms one-shot burst |
| Heal FX | `sprites/fx_heal.aseprite` | `export/fx_heal.png` + gif | 32×32, 8 × 80 ms seamless loop |
| Coin flip | `sprites/fx_coin.aseprite` | `export/fx_coin.png` + json | 16×16; tags `spin` (12 × 45 ms), `heads`, `tails` |
| Title / Victory / Defeat | `scripts/make_screens.lua` | `export/screen_*_sheet.png` + gif | 120×120 full screens, layers bg + art; title text via `--script-param title=...` |
| Background | `sprites/bg_<T>.aseprite` | `export/bg_<T>_sheet.png` (6 cols) + gif | 24 frames × 100 ms seamless loop; layers swirl / rim |
| Card faces | `scripts/make_cards.lua` | `export/card_art.png` + json (copied to `firmware/web/demo/`) | demo game: 16×22 face per card in `firmware/web/demo/cards.json` + 24×16 zoom art; cost as 1-px dots, never mana symbols; `card_art_board.png` is a 5× review board |
| Demo gloves | `scripts/make_gloves.lua` | `../firmware/web/demo/gloves.png` + json | 23×23 cells at card scale (1 px = 3 glove units), one row per pose; per-frame hotspot; cuff in the R ramp, swapped per seat by the page, which scales the same pixels up at the Dial |

Recoloring the digit fill: it only uses indices 6, 7, 8 (light, pale, cream);
map them onto a ramp's top three steps for damage/gain flashes.
