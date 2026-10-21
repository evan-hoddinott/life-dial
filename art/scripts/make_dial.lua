-- The Dial itself, top-down like the product photo: knurled gray grip, orange bezel with the
-- M5 button mark at the bottom, round black screen with a thin rainbow ring.
-- The tour's first act ("meet the dial") draws it and animates it at runtime.
-- Frames: grip0..grip3 step the knurl a quarter ridge clockwise each,
-- press = button pushed: the face drops a pixel and the button mark lights gold.
-- Writes sprites/dial.aseprite and export/dial.{png,json}.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local P = L.P
local O, GOLD = P.ramp.O, P.ramp.W
local S, C = 64, 31.5          -- cell, centre (the screen sits at (32, 31) in sprite space)
local R_GRIP, R_BEZEL, R_SCREEN = 30.5, 26, 15.5
local RIDGES = 32

local function dial(phase, pressed)
  local img = L.image(S, S)
  local drop = pressed and 1 or 0
  for y = 0, S - 1 do for x = 0, S - 1 do
    local dx, dy = x + 0.5 - C, y + 0.5 - C
    local r, a = math.sqrt(dx * dx + dy * dy), math.atan(dy, dx)
    local fy = dy - drop                         -- face coordinates (the part that drops)
    local fr = math.sqrt(dx * dx + fy * fy)
    local c
    if fr <= R_BEZEL then
      if fr <= R_SCREEN then
        c = P.SHADOW
        if fr > R_SCREEN - 1.6 then  -- the rainbow ring from the product shot, in seat colors
          local seat = math.floor((math.atan(fy, dx) + math.pi) / L.TAU * 8 + 0.5) % 8
          c = P.ramp[P.SEATS[seat + 1]][3]
        end
      else
        -- orange bezel, lit from the top left; a darker lip where it meets the screen
        local lit = (-dx - fy) / (R_BEZEL * 1.4) + L.dither(x, y) * 0.35
        c = fr < R_SCREEN + 1.2 and O[1] or lit > 0.35 and O[5] or lit > -0.25 and O[4] or O[3]
        if fr > R_BEZEL - 1 then c = O[2] end
      end
    elseif r <= R_GRIP then
      -- knurled grip: ridges around the rim, lit on their leading face
      local t = ((a / L.TAU) * RIDGES - phase / 4) % 1  -- higher phase = turned clockwise
      c = t < 0.45 and P.GRAY or t < 0.7 and P.MID or P.DARK
      if r > R_GRIP - 1 then c = P.DARK end
      if r < R_BEZEL + 1.2 and c == P.GRAY then c = P.MID end
    end
    if c then img:drawPixel(x, y, c) end
  end end
  -- the ^ notch at the top of the bezel and the button mark at the bottom
  for i, p in ipairs({ { 0, 0 }, { -1, 1 }, { 1, 1 }, { -2, 2 }, { 2, 2 } }) do
    img:drawPixel(31 + p[1], 7 + p[2] + drop, O[2])
  end
  local by = 52 + drop
  local mark = pressed and GOLD[5] or O[2]
  for x = 28, 35 do img:drawPixel(x, by, mark); img:drawPixel(x, by + 1, mark) end
  for _, p in ipairs({ { 28, by }, { 35, by }, { 28, by + 1 }, { 35, by + 1 } }) do  -- rounded ends
    img:drawPixel(p[1], p[2], pressed and GOLD[4] or O[3])
  end
  if pressed then  -- glow around the mark
    for x = 27, 36 do
      for _, yy in ipairs({ by - 1, by + 2 }) do
        if img:getPixel(x, yy) ~= 0 then img:drawPixel(x, yy, GOLD[3]) end
      end
    end
  end
  return L.shadow(L.outline(img), 2)
end

local frames = {}
for f = 0, 3 do frames[#frames + 1] = { name = "grip" .. f, img = dial(f, false), ms = 90 } end
frames[#frames + 1] = { name = "press", img = dial(0, true), ms = 300 }
L.sheet("dial", frames, { gif = true })
print("dial ok")
