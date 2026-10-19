-- Life-total glyphs: 8x11 bitmaps scaled 3x, with a 1px outline and a 2px
-- drop shadow, one glyph per frame. Exports a horizontal strip + JSON.
local ROOT = app.params.root
local P = dofile(ROOT .. "/scripts/palette.lua")

-- --script-param scale=3 name=digits_md for the smaller arena set
local SCALE, OUTLINE, SHADOW_DY = tonumber(app.params.scale or 4), 1, 2
local NAME = app.params.name or "digits"

local GLYPHS = {
  { "0", { "..####..", ".######.", "###..###", "##....##", "##....##", "##....##",
           "##....##", "##....##", "###..###", ".######.", "..####.." } },
  { "1", { "...###..", "..####..", ".#####..", "...###..", "...###..", "...###..",
           "...###..", "...###..", "...###..", ".#######", ".#######" } },
  { "2", { ".######.", "########", "##....##", "......##", ".....###", "...####.",
           "..###...", ".###....", "###.....", "########", "########" } },
  { "3", { ".######.", "########", "##....##", "......##", "...####.", "...####.",
           "......##", "......##", "##....##", "########", ".######." } },
  { "4", { ".....###", "....####", "...#####", "..###.##", ".###..##", "###...##",
           "########", "########", "......##", "......##", "......##" } },
  { "5", { "########", "########", "##......", "##......", "#######.", "########",
           "......##", "......##", "##....##", "########", ".######." } },
  { "6", { "..#####.", ".######.", "###.....", "##......", "#######.", "########",
           "##....##", "##....##", "##....##", "########", ".######." } },
  { "7", { "########", "########", "......##", ".....###", "....###.", "...###..",
           "..###...", "..##....", "..##....", "..##....", "..##...." } },
  { "8", { ".######.", "########", "##....##", "##....##", ".######.", ".######.",
           "##....##", "##....##", "##....##", "########", ".######." } },
  { "9", { ".######.", "########", "##....##", "##....##", "##....##", "########",
           ".#######", "......##", ".....###", ".######.", ".#####.." } },
  { "minus", { "........", "........", "........", "........", ".######.", ".######.",
               "........", "........", "........", "........", "........" } },
  { "plus", { "........", "........", "...##...", "...##...", ".######.", ".######.",
              "...##...", "...##...", "........", "........", "........" } },
}

local GW, GH = 8 * SCALE, 11 * SCALE
local CW, CH = GW + 2 * OUTLINE, GH + 2 * OUTLINE + SHADOW_DY

-- Rasterize a glyph into a CW x CH boolean mask (fill area only).
local function mask(rows)
  local m = {}
  for y = 0, CH - 1 do m[y] = {} end
  for gy, row in ipairs(rows) do
    for gx = 1, #row do
      if row:sub(gx, gx) == "#" then
        for sy = 0, SCALE - 1 do
          for sx = 0, SCALE - 1 do
            m[OUTLINE + (gy - 1) * SCALE + sy][OUTLINE + (gx - 1) * SCALE + sx] = true
          end
        end
      end
    end
  end
  return m
end

local function at(m, x, y) return y >= 0 and y < CH and x >= 0 and x < CW and m[y][x] end

local spr = P.newSprite(CW, CH)
local fillL = spr.layers[1]
fillL.name = "fill"
local lineL = spr:newLayer(); lineL.name = "outline"
local shadL = spr:newLayer(); shadL.name = "shadow"
-- bottom-to-top stack: shadow, outline, fill
shadL.stackIndex = 1
lineL.stackIndex = 2
fillL.stackIndex = 3

for i, g in ipairs(GLYPHS) do
  if i > 1 then spr:newEmptyFrame() end
  local m = mask(g[2])
  local fill, line, shad = Image(CW, CH, ColorMode.INDEXED), Image(CW, CH, ColorMode.INDEXED),
                           Image(CW, CH, ColorMode.INDEXED)
  for y = 0, CH - 1 do
    for x = 0, CW - 1 do
      if m[y][x] then
        -- cream body; lower third and bottom edges a step darker for weight
        local c = P.CREAM
        if y >= OUTLINE + GH * 2 // 3 then c = P.PALE end
        if not at(m, x, y + 1) then c = P.LIGHT end
        fill:drawPixel(x, y, c)
      else
        local near = false
        for dy = -OUTLINE, OUTLINE do
          for dx = -OUTLINE, OUTLINE do
            if at(m, x + dx, y + dy) then near = true end
          end
        end
        if near then line:drawPixel(x, y, P.OUTLINE) end
      end
    end
  end
  -- shadow: outline+fill silhouette pushed down
  for y = 0, CH - 1 do
    for x = 0, CW - 1 do
      if fill:getPixel(x, y) ~= 0 or line:getPixel(x, y) ~= 0 then
        if y + SHADOW_DY < CH then shad:drawPixel(x, y + SHADOW_DY, P.SHADOW) end
      end
    end
  end
  spr:newCel(fillL, i, fill)
  spr:newCel(lineL, i, line)
  spr:newCel(shadL, i, shad)
  local t = spr:newTag(i, i); t.name = g[1]
end

spr:saveAs(ROOT .. "/sprites/" .. NAME .. ".aseprite")
app.command.ExportSpriteSheet{
  ui = false, type = SpriteSheetType.HORIZONTAL,
  textureFilename = ROOT .. "/export/" .. NAME .. "_strip.png",
  dataFilename = ROOT .. "/export/" .. NAME .. "_strip.json", dataFormat = SpriteSheetDataFormat.JSON_ARRAY,
  listTags = true,
}
print(string.format(NAME .. " ok: %d glyphs, cell %dx%d", #GLYPHS, CW, CH))
