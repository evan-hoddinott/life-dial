-- Writes the palette as .gpl (for Aseprite/GIMP) and a swatch PNG.
local ROOT = app.params.root
local P = dofile(ROOT .. "/scripts/palette.lua")

P.build():saveAs(ROOT .. "/palette/lifecounter.gpl")

local spr = P.newSprite(8, 6)
local img = spr.cels[1].image
for i = 0, P.N - 1 do img:drawPixel(i % 8, i // 8, i) end
spr:saveAs(ROOT .. "/sprites/palette.aseprite")
spr:saveCopyAs(ROOT .. "/export/palette_swatch.png")
print("palette ok")
