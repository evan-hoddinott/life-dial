-- Looping Balatro-style paint swirl for the round 240x240 GC9A01, drawn at
-- 120x120 native (2x on device). One sprite per mana theme; all share the
-- same structure, so firmware may also just remap ramp indices.
local ROOT = app.params.root
local P = dofile(ROOT .. "/scripts/palette.lua")

local S, FRAMES, FRAME_MS = 120, 24, 100
local R = S / 2
local TAU = math.pi * 2

local BAYER = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } }

-- Warped spiral arms in [0,1]. Angular terms use integer multiples of a (so
-- the seam at a = +-pi is continuous) and t only appears as a phase, so the
-- last frame wraps into the first; the 3 arms advance a third of a turn.
local function field(u, v, t)
  local r = math.sqrt(u * u + v * v)
  local a = math.atan(v, u)
  local warp = 0.9 * math.sin(4.0 * r + a + t) + 0.5 * math.sin(2 * a - 6.0 * r + t)
  local arms = math.sin(3 * a + 6.5 * r - t + warp)
  local blob = math.sin(a - 3.0 * r + t + 0.6 * arms)
  return (arms * 0.7 + blob * 0.3 + 1) / 2
end

local function render(theme)
  local h = P.ramp[theme]
  -- dark neutral -> hue ramp, so the number always sits on enough contrast
  local steps = { P.OUTLINE, P.DARK, h[1], h[2], h[3], h[4] }
  local spr = P.newSprite(S, S)
  spr.layers[1].name = "swirl"
  local rim = spr:newLayer(); rim.name = "rim"

  for f = 1, FRAMES do
    if f > 1 then spr:newEmptyFrame() end
    spr.frames[f].duration = FRAME_MS / 1000
    local t = TAU * (f - 1) / FRAMES
    local img = Image(S, S, ColorMode.INDEXED)
    for y = 0, S - 1 do
      for x = 0, S - 1 do
        local u, v = (x + 0.5 - R) / R, (y + 0.5 - R) / R
        local r = math.sqrt(u * u + v * v)
        if r <= 1 then
          local val = field(u, v, t)
                    - math.max(0, r - 0.7) * 1.4             -- edge vignette
                    - 0.28 * math.exp(-(r / 0.42) ^ 2)       -- calm pocket behind the number
          local d = (BAYER[y % 4 + 1][x % 4 + 1] + 0.5) / 16 - 0.5
          local lvl = math.floor(val * (#steps - 1) + d * 0.9 + 0.5)
          lvl = math.max(0, math.min(#steps - 1, lvl))
          img:drawPixel(x, y, steps[lvl + 1])
        end
      end
    end
    spr:newCel(spr.layers[1], f, img)
  end

  -- static bezel: dark outer lip with a 1px inner hue line
  local ring = Image(S, S, ColorMode.INDEXED)
  for y = 0, S - 1 do
    for x = 0, S - 1 do
      local d = math.sqrt((x + 0.5 - R) ^ 2 + (y + 0.5 - R) ^ 2)
      if d <= R and d > R - 3 then ring:drawPixel(x, y, P.SHADOW)
      elseif d <= R - 3 and d > R - 4 then ring:drawPixel(x, y, h[2]) end
    end
  end
  for f = 1, FRAMES do spr:newCel(rim, f, ring) end
  local tag = spr:newTag(1, FRAMES); tag.name = "loop"

  spr:saveAs(ROOT .. "/sprites/bg_" .. theme .. ".aseprite")
  app.command.ExportSpriteSheet{
    ui = false, type = SpriteSheetType.ROWS, columns = 6,
    textureFilename = ROOT .. "/export/bg_" .. theme .. "_sheet.png",
    dataFilename = ROOT .. "/export/bg_" .. theme .. "_sheet.json",
    dataFormat = SpriteSheetDataFormat.JSON_ARRAY, listTags = true,
  }
  spr:saveCopyAs(ROOT .. "/export/bg_" .. theme .. ".gif")
  spr:close()
end

for _, theme in ipairs({ "R", "U", "G", "W", "B" }) do render(theme) end
print("bg ok")
