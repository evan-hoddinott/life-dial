-- Balatro-style callout stickers ("Nope!", "Again!" in Balatro): chunky
-- 4x6 glyphs at 2x with a gradient fill, outline and drop shadow, on a
-- burst or pill backing. One frame per callout, tagged by name.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local P = L.P

local G = {
  O = { ".##.", "#..#", "#..#", "#..#", "#..#", ".##." },
  U = { "#..#", "#..#", "#..#", "#..#", "#..#", ".##." },
  C = { ".###", "#...", "#...", "#...", "#...", ".###" },
  H = { "#..#", "#..#", "####", "#..#", "#..#", "#..#" },
  L = { "#...", "#...", "#...", "#...", "#...", "####" },
  E = { "####", "#...", "###.", "#...", "#...", "####" },
  T = { "####", ".##.", ".##.", ".##.", ".##.", ".##." },
  A = { ".##.", "#..#", "#..#", "####", "#..#", "#..#" },
  S = { ".###", "#...", ".##.", "...#", "...#", "###." },
  V = { "#..#", "#..#", "#..#", "#..#", ".##.", ".##." },
  D = { "###.", "#..#", "#..#", "#..#", "#..#", "###." },
  R = { "###.", "#..#", "###.", "#.#.", "#..#", "#..#" },
  W = { "#..#", "#..#", "#..#", "####", "####", "#..#" },
  N = { "#..#", "##.#", "####", "#.##", "#..#", "#..#" },
  F = { "####", "#...", "###.", "#...", "#...", "#..." },
  ["2"] = { ".##.", "#..#", "..#.", ".#..", "#...", "####" },
  ["0"] = { ".##.", "#..#", "#.##", "##.#", "#..#", ".##." },
  ["!"] = { "#", "#", "#", "#", ".", "#" },
  [" "] = { "..", "..", "..", "..", "..", ".." },
}

-- name, text, letter ramp (top..bottom), backing ramp, backing style
-- Letters stay near-white (cream -> tint) so they always read; the colour
-- lives on the backing, like Balatro's white-on-colour popups.
local CREAMY = function(tint) return { P.CREAM, P.CREAM, P.PALE, tint } end
local CALLOUTS = {
  { "ouch",   "OUCH!",  CREAMY(13), P.ramp.R, "burst" },
  { "lethal", "LETHAL", { 28, 28, 27, 26 }, { 1, 9, 10, 11, 12 }, "burst" },
  { "saved",  "SAVED!", CREAMY(23), P.ramp.G, "pill" },
  { "crown",  "CROWN!", CREAMY(28), P.ramp.W, "pill" },
  { "nat20",  "NAT 20", CREAMY(28), P.ramp.W, "burst" },
  { "oof",    "OOF!",   CREAMY(7),  P.ramp.B, "pill" },
}

local W, H = 72, 30
local SCALE = 2

local function word(text, ramp)
  local w = 0
  for i = 1, #text do w = w + (#G[text:sub(i, i)][1] + 1) * SCALE end
  local img = L.image(w - SCALE + 4, 6 * SCALE + 6)
  local x = 2
  for i = 1, #text do
    local g = G[text:sub(i, i)]
    for gy, row in ipairs(g) do
      for gx = 1, #row do
        if row:sub(gx, gx) == "#" then
          for sy = 0, SCALE - 1 do for sx = 0, SCALE - 1 do
            local py = (gy - 1) * SCALE + sy
            -- vertical gradient: 4 bands down the 12px letter height
            img:drawPixel(x + (gx - 1) * SCALE + sx, 2 + py, ramp[math.min(4, py // 3 + 1)])
          end end
        end
      end
    end
    x = x + (#g[1] + 1) * SCALE
  end
  return L.shadow(L.outline(L.outline(img, P.OUTLINE), P.SHADOW), 1)
end

local function backing(img, ramp, style, tw)
  local cx, cy = W / 2, H / 2 - 1
  if style == "burst" then
    -- jagged comic burst: radius alternates between spikes and valleys
    local rx, ry = tw / 2 + 7, 13
    for y = 0, H - 1 do for x = 0, W - 1 do
      local dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
      local a = math.atan(dy, dx)
      local spike = 0.84 + 0.16 * (math.floor((a + math.pi) / (L.TAU / 18)) % 2)
      local d = math.sqrt(dx * dx + dy * dy)
      if d <= spike then
        img:drawPixel(x, y, d > spike - 0.14 and ramp[2] or ramp[3])
      end
    end end
  else
    local x0, x1, y0, y1 = math.floor(cx - tw / 2 - 5), math.ceil(cx + tw / 2 + 4), 5, H - 7
    for y = y0, y1 do for x = x0, x1 do
      local corner = (x - x0 < 2 or x1 - x < 2) and (y - y0 < 2 or y1 - y < 2)
      if not corner then img:drawPixel(x, y, (y >= y1 - 1) and ramp[2] or ramp[3]) end
    end end
  end
end

local frames = {}
for _, c in ipairs(CALLOUTS) do
  local img = L.image(W, H)
  local t = word(c[2], c[3])
  backing(img, c[4], c[5], t.width)
  L.outline(img)
  L.blit(img, t, (W - t.width) // 2, (H - t.height) // 2)
  frames[#frames + 1] = { name = c[1], img = img }
end
L.sheet("callouts", frames, { columns = 2 })
print("callouts ok: " .. #frames)
