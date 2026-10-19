-- Full-screen 120x120 artwork: title (fanned hand over the swirl), victory
-- (spinning sunburst + crown) and defeat (ashen swirl + skull).
-- Title text is a param: --script-param title="LIFE DIAL"
local L = dofile(app.params.root .. "/scripts/lib.lua")
local F = dofile(app.params.root .. "/scripts/font.lua")
local P, K = L.P, L.KEY

local S, R = 120, 60
local TITLE = app.params.title or "LIFE DIAL"

local function inCircle(x, y, r) return (x + 0.5 - R) ^ 2 + (y + 0.5 - R) ^ 2 <= (r or R) ^ 2 end

local function bezel(img, accent)
  for y = 0, S - 1 do
    for x = 0, S - 1 do
      local d = math.sqrt((x + 0.5 - R) ^ 2 + (y + 0.5 - R) ^ 2)
      if d > R then img:drawPixel(x, y, 0)
      elseif d > R - 3 then img:drawPixel(x, y, P.SHADOW)
      elseif d > R - 4 then img:drawPixel(x, y, accent) end
    end
  end
end

local function swirl(img, t, steps, pocket)
  for y = 0, S - 1 do
    for x = 0, S - 1 do
      if inCircle(x, y) then
        local u, v = (x + 0.5 - R) / R, (y + 0.5 - R) / R
        local r = math.sqrt(u * u + v * v)
        local val = L.field(u, v, t) - math.max(0, r - 0.7) * 1.4 - (pocket or 0) * math.exp(-(r / 0.42) ^ 2)
        img:drawPixel(x, y, L.quant(val, steps, x, y))
      end
    end
  end
end

-- Nearest-neighbour upscale of an icon interior from make_icons' ASCII.
local function bigIcon(rows, s) return L.ascii(rows, s) end

local CROWN = { "Y.....Y.....Y", "YY...YJY...YY", "YYY.YYYYY.YYY", "YJYYYYYYYYYYY",
                "YYRYYYBYYYGYY", "YYYYYYYYYYYYY", "yyyyyyyyyyyyy", "jjjjjjjjjjjjj" }
local SKULL = { "...wwwwwww...", "..wwwwwwwwwe.", ".wwwwwwwwwwwe", ".wwoowwwoowwe",
                ".wwoowwwoowwe", ".wwwwwowwwwee", "..wwwwowwwwe.", "...wwwwwwwe..",
                "...wewewewe..", "...e.e.e.e..." }

local PIP = {
  W = { "...#...", ".#.#.#.", "..###..", "#######", "..###..", ".#.#.#.", "...#..." },
  U = { "...#...", "..###..", "..###..", ".#####.", ".#####.", ".#####.", "..###.." },
  B = { ".#####.", "#######", "#.###.#", "#######", ".##.##.", ".#####.", ".#.#.#." },
  R = { "...#...", "..##...", ".###.#.", ".#####.", "###.###", "##...##", ".#####." },
  G = { "..###..", ".#####.", "#######", ".#####.", "..###..", "...#...", "..###.." },
}

-- A card rendered analytically at angle th around pivot (px, py): every output
-- pixel is inverse-rotated into card space, so edges stay single-pixel clean.
local CW, CH, ARM = 26, 36, 36
local function card(theme, th, px, py)
  local h = P.ramp[theme]
  local img = L.image(S, S)
  local c, s = math.cos(th), math.sin(th)
  for y = 0, S - 1 do
    for x = 0, S - 1 do
      local dx, dy = x + 0.5 - px, y + 0.5 - py
      local lx = dx * c + dy * s + CW / 2
      local ly = -dx * s + dy * c + ARM + CH / 2
      if lx >= 0 and lx < CW and ly >= 0 and ly < CH then
        -- rounded corners
        local cx = math.max(0, math.max(3 - lx, lx - (CW - 3)))
        local cy = math.max(0, math.max(3 - ly, ly - (CH - 3)))
        if cx * cx + cy * cy <= 9 then
          local col
          if lx < 2 or lx >= CW - 2 or ly < 2 or ly >= CH - 2 then
            col = (ly >= CH - 2 or lx >= CW - 2) and K.e or K.w -- cream border
          else
            local g = 1 - (ly - 2) / (CH - 4)                  -- light at top
            if (lx + ly) % 23 < 3 then g = g + 0.35 end        -- foil glint stripe
            col = L.quant(g, { h[1], h[2], h[3], h[4] }, x, y, 0.8)
            local gx = math.floor((lx - 3) / 2) -- corner pip, visible in a fan
            local gy = math.floor((ly - 3) / 2)
            if gx >= 0 and gx < 7 and gy >= 0 and gy < 7 and PIP[theme][gy + 1]:sub(gx + 1, gx + 1) == "#" then
              col = K.w
            end
          end
          img:drawPixel(x, y, col)
        end
      end
    end
  end
  return L.shadow(L.outline(img), 2)
end

local function sprite(name, frames, layers, ms)
  local spr = P.newSprite(S, S)
  spr.layers[1].name = layers[1]
  for i = 2, #layers do local l = spr:newLayer(); l.name = layers[i] end
  for f = 1, #frames do
    if f > 1 then spr:newEmptyFrame() end
    spr.frames[f].duration = ms / 1000
    for li, img in ipairs(frames[f]) do spr:newCel(spr.layers[li], f, img) end
  end
  local tag = spr:newTag(1, #frames); tag.name = "loop"
  spr:saveAs(L.ROOT .. "/sprites/" .. name .. ".aseprite")
  app.command.ExportSpriteSheet{
    ui = false, type = SpriteSheetType.ROWS, columns = 6, mergeDuplicates = true,
    textureFilename = L.ROOT .. "/export/" .. name .. "_sheet.png",
    dataFilename = L.ROOT .. "/export/" .. name .. "_sheet.json",
    dataFormat = SpriteSheetDataFormat.JSON_ARRAY, listTags = true,
  }
  spr:saveCopyAs(L.ROOT .. "/export/" .. name .. ".gif")
  spr:close()
end

-- Title ----------------------------------------------------------------------
do
  local fg = L.image(S, S)
  local order = { { "W", -0.62 }, { "U", -0.31 }, { "B", 0 }, { "R", 0.31 }, { "G", 0.62 } }
  for _, o in ipairs(order) do L.blit(fg, card(o[1], o[2], 60, 106), 0, 0) end
  local words = {}
  for w in TITLE:gmatch("%S+") do words[#words + 1] = w end
  for i, w in ipairs(words) do
    local t = F.text(L, w, 2, K.Y, K.y)
    L.blit(fg, t, (S - t.width) // 2, 12 + (i - 1) * 17)
  end
  bezel(fg, P.ramp.B[2])
  local frames = {}
  for f = 1, 24 do
    local bg = L.image(S, S)
    swirl(bg, L.TAU * (f - 1) / 24, { P.SHADOW, P.OUTLINE, P.DARK, 29, 30, 31 })
    frames[f] = { bg, fg }
  end
  sprite("screen_title", frames, { "swirl", "art" }, 100)
end

-- Victory --------------------------------------------------------------------
do
  local fg = L.image(S, S)
  local crown = L.outline(bigIcon(CROWN, 4))
  L.blit(fg, L.shadow(crown, 2), (S - crown.width) // 2, 22)
  local t = F.text(L, "VICTORY", 2, K.w, K.e)
  L.blit(fg, t, (S - t.width) // 2, 76)
  bezel(fg, K.y)
  local frames = {}
  for f = 1, 12 do
    local bg = L.image(S, S)
    local rot = (f - 1) / 12 * (L.TAU / 12)
    for y = 0, S - 1 do
      for x = 0, S - 1 do
        if inCircle(x, y) then
          local dx, dy = x + 0.5 - R, y + 0.5 - R
          local r = math.sqrt(dx * dx + dy * dy) / R
          local wedge = math.floor((math.atan(dy, dx) + math.pi + rot) / (L.TAU / 24)) % 2
          local v = (wedge == 0 and 0.75 or 0.45) - r * 0.55 + 0.35 * math.exp(-(r / 0.35) ^ 2)
          bg:drawPixel(x, y, L.quant(v, { P.OUTLINE, 24, 25, 26, 27, 28 }, x, y))
        end
      end
    end
    frames[f] = { bg, fg }
  end
  sprite("screen_victory", frames, { "rays", "art" }, 80)
end

-- Defeat ---------------------------------------------------------------------
do
  local fg = L.image(S, S)
  local skull = L.outline(bigIcon(SKULL, 4))
  L.blit(fg, L.shadow(skull, 2), (S - skull.width) // 2, 18)
  local t = F.text(L, "DEFEATED", 2, K.R, K.r)
  L.blit(fg, t, (S - t.width) // 2, 76)
  bezel(fg, K.q)
  local frames = {}
  for f = 1, 24 do
    local bg = L.image(S, S)
    swirl(bg, L.TAU * (f - 1) / 24, { P.SHADOW, P.OUTLINE, P.DARK, 9, P.MID, 10 }, 0.2)
    frames[f] = { bg, fg }
  end
  sprite("screen_defeat", frames, { "swirl", "art" }, 120)
end

print("screens ok")
