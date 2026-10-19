-- Small label font: 5x7 glyphs, outlined + shadowed in 7x10 cells, drawn
-- with a 6px advance (outlines overlap). Frame order = font.CHARS.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local F = dofile(app.params.root .. "/scripts/font.lua")
local P = L.P

local NAMES = { ["!"] = "bang", ["?"] = "question", ["-"] = "minus", ["+"] = "plus",
                ["/"] = "slash", [":"] = "colon", ["."] = "dot", [" "] = "space" }

local frames = {}
for i = 1, #F.CHARS do
  local ch = F.CHARS:sub(i, i)
  local img = L.image(7, 10)
  F.glyph(img, ch, 1, 1, 1, P.CREAM, P.PALE)
  frames[#frames + 1] = { name = NAMES[ch] or ch, img = L.shadow(L.outline(img)) }
end
L.sheet("font5x7", frames, { columns = 16 })

-- specimen for review
local spec = L.image(120, 44)
for i, line in ipairs({ "LIFE 40  POISON 3", "CMDR DMG: 21", "MONARCH  DAY/NIGHT", "ROLL D20? +5 -2" }) do
  L.blit(spec, F.text(L, line, 1, P.CREAM, P.PALE), 1, (i - 1) * 11)
end
local s = P.newSprite(120, 44); s.cels[1].image = spec
s:saveCopyAs(L.ROOT .. "/export/font5x7_specimen.png"); s:close()
print("font ok: " .. #frames)
