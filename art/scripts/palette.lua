-- Shared 47-color palette for the life counter. Indexed sprites use these
-- indices directly, so the firmware can re-theme by swapping ramps.
-- Index 0 is the transparent key.

local P = {}

P.hex = {
  [0]  = "000000", -- transparent
  -- neutrals: shadow, outline, UI grays, cream text
  "0d0a14", "1a1426", "2e2340", "4a3a5e", "6e5f80", "a397b0", "d9d0dc", "f4f0e6",
  -- red (R)
  "3d0f1a", "7a1c2a", "c8323c", "ff5a4e", "ff9a7a",
  -- blue (U)
  "0e1f3d", "1a4a80", "2a7fd4", "4cb8ff", "a8e4ff",
  -- green (G)
  "0d2b1e", "1d5a35", "2f9a4a", "6ad45a", "c0f08a",
  -- gold (W)
  "4a2e0a", "9a5f12", "e8a020", "ffd24a", "fff2b0",
  -- violet (B)
  "3a1450", "7a2fa0", "c070e0",
  -- extra seat colors: orange, teal, pink
  "3d1a08", "8a3a0c", "e0701a", "ff9a3a", "ffd08a",
  "0a2d2e", "15605c", "1fa39a", "4fe0d0", "b0fff4",
  "3d0f2e", "7a1f5c", "c8409a", "ff70c8", "ffb8e6",
}
P.N = #P.hex + 1

P.SHADOW, P.OUTLINE, P.DARK, P.MID, P.GRAY, P.LIGHT, P.PALE, P.CREAM = 1, 2, 3, 4, 5, 6, 7, 8

-- Dark-to-light 5-step ramps per mana color.
P.ramp = {
  R = { 9, 10, 11, 12, 13 },
  U = { 14, 15, 16, 17, 18 },
  G = { 19, 20, 21, 22, 23 },
  W = { 24, 25, 26, 27, 28 },
  B = { 1, 29, 30, 31, 7 },
  N = { 2, 3, 4, 5, 6 },
  O = { 32, 33, 34, 35, 36 },
  C = { 37, 38, 39, 40, 41 },
  K = { 42, 43, 44, 45, 46 },
}

-- Seat colors for players 1..8, in order.
P.SEATS = { "R", "U", "G", "W", "B", "O", "C", "K" }

function P.build()
  local pal = Palette(P.N)
  for i = 0, P.N - 1 do
    local h = P.hex[i]
    pal:setColor(i, Color{ r = tonumber(h:sub(1, 2), 16), g = tonumber(h:sub(3, 4), 16),
                           b = tonumber(h:sub(5, 6), 16), a = (i == 0) and 0 or 255 })
  end
  return pal
end

function P.newSprite(w, h)
  local spr = Sprite(w, h, ColorMode.INDEXED)
  spr:setPalette(P.build())
  spr.transparentColor = 0
  return spr
end

return P
