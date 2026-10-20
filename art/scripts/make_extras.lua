-- Extra art for v2.1 juice:
--   * summary_card: 60x86 Balatro-style stat card for the end-of-game run
--     summary. The title band is drawn in the red ramp; firmware remaps it.
--   * cracks: two levels of "battle scar" overlays for seat chips that have
--     taken heavy commander damage (permanence).
local L = dofile(app.params.root .. "/scripts/lib.lua")
local P, K = L.P, L.KEY

-- Summary card ----------------------------------------------------------------------
do
  local W, H = 60, 86
  local img = L.image(W, H)
  local function inside(x, y, inset, r)
    local x0, y0, x1, y1 = inset, inset, W - 1 - inset, H - 1 - inset
    if x < x0 or x > x1 or y < y0 or y > y1 then return false end
    local cx = math.max(x0 + r - x, 0, x - (x1 - r))
    local cy = math.max(y0 + r - y, 0, y - (y1 - r))
    return cx * cx + cy * cy <= r * r
  end
  for y = 0, H - 1 do for x = 0, W - 1 do
    if inside(x, y, 0, 5) then
      local c = K.w                                         -- cream border
      if x >= W - 2 or y >= H - 2 then c = K.e end          -- border shade
      if inside(x, y, 3, 3) then
        c = P.DARK                                          -- inner panel
        if y < 16 then c = (y >= 14) and 10 or 11 end       -- title band (red ramp, remapped)
        if y >= 16 and (x + y) % 29 < 2 then c = P.MID end  -- foil glint stripes
      end
      img:drawPixel(x, y, c)
    end
  end end
  -- corner pips, like a playing card
  for _, p in ipairs({ { 6, 19 }, { W - 8, 19 }, { 6, H - 9 }, { W - 8, H - 9 } }) do
    for dy = 0, 2 do for dx = 0, 2 do
      if dx == 1 or dy == 1 then img:drawPixel(p[1] + dx, p[2] + dy, K.y) end
    end end
  end
  L.outline(img)
  local card = L.image(W + 2, H + 4)
  L.blit(card, img, 1, 1)
  L.shadow(L.outline(card), 2)
  L.sheet("summary_card", { { name = "card", img = card } })
end

-- Cracks (20x20 overlays, centred on a seat chip) ------------------------------------
do
  local levels = {
    { "....................", "....................", "........o...........", ".........o..........",
      ".........oo.........", "..........o.........", "..........o.........", ".........o..........",
      "........oo..........", "........o...........", ".......o............", "......o.............",
      "....................", "....................", "....................", "....................",
      "....................", "....................", "....................", "...................." },
    { "....................", "....................", "........o...........", ".........o.....o....",
      ".........oo..oo.....", "..........ooo.......", "..........o.........", ".........o..........",
      "....o...oo..........", ".....o..o...........", "......oo............", "......o.o...........",
      ".....o...o..........", "..........oo........", "............o.......", ".............o......",
      "....................", "....................", "....................", "...................." },
  }
  local frames = {}
  for i, rows in ipairs(levels) do
    local img = L.ascii(rows)
    -- a 1px light lip on the lower-right of each crack sells the depth
    local lip = {}
    for y = 0, 18 do for x = 0, 18 do
      if img:getPixel(x, y) == P.OUTLINE and img:getPixel(x + 1, y + 1) == 0 then lip[#lip + 1] = { x + 1, y + 1 } end
    end end
    for _, p in ipairs(lip) do img:drawPixel(p[1], p[2], P.GRAY) end
    frames[i] = { name = "crack" .. i, img = img }
  end
  L.sheet("cracks", frames)
end
print("extras ok")
