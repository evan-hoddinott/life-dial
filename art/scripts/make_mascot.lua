-- Sol, the tutorial guide: a chunky gold ring with a face, seen from slightly
-- above so the front of the band is thick enough to carry the eyes.
-- Writes sprites/mascot.aseprite and export/mascot.{png,json}, one tag per pose, plus the
-- tutorial's pointing finger, the mana pips and Sol's intro card.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local P = L.P
local F = dofile(app.params.root .. "/scripts/font.lua")
local GOLD = P.ramp.W
local W, H = 28, 28

local function sparkle(img, x, y, big)
  local c = P.CREAM
  img:drawPixel(x, y, c)
  for _, d in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do img:drawPixel(x + d[1], y + d[2], big and c or GOLD[4]) end
  if big then for _, d in ipairs({ { 2, 0 }, { -2, 0 }, { 0, 2 }, { 0, -2 } }) do img:drawPixel(x + d[1], y + d[2], GOLD[4]) end end
end

-- opts: dy (bob), eyes = open|blink|happy|side, mouth = none|open|smile|flat, sparkles
local function sol(opts)
  local img = L.image(W, H)
  local cx, cy = 14, 14.5 + (opts.dy or 0)
  local A, B = 12.5, 8.5                        -- outer edge
  local hx, hy, a, b = cx, cy - 2.4, 8.6, 4.3   -- the hole: a thin band, so it reads as a ring
  for y = 0, H - 1 do for x = 0, W - 1 do
    local px, py = x + 0.5, y + 0.5
    local o = ((px - cx) / A) ^ 2 + ((py - cy) / B) ^ 2
    local i = ((px - hx) / a) ^ 2 + ((py - hy) / b) ^ 2
    if o <= 1 and i > 1 then
      local c
      if py < hy + 0.5 then
        -- back band: lit outer rim, shadowed inner wall
        c = i < 1.7 and GOLD[2] or (o > 0.8 and GOLD[4] or GOLD[3])
        if i < 1.7 and px > hx + 3 then c = GOLD[1] end
      else
        -- front band, polished metal: bright top lip, dark horizon, warm bounce light at the bottom
        local top = hy + b * math.sqrt(math.max(0, 1 - ((px - hx) / a) ^ 2))
        local t = (py - top) / math.max(1, cy + B * math.sqrt(math.max(0, 1 - ((px - cx) / A) ^ 2)) - top)
        if t < 0.18 and math.abs(px - hx) < a then c = GOLD[5]
        elseif t < 0.45 then c = GOLD[4]
        elseif t < 0.62 then c = GOLD[3]
        elseif t < 0.85 then c = GOLD[2]
        else c = GOLD[3] end
        if math.abs(px - cx) > A * 0.82 and c ~= GOLD[5] then c = GOLD[2] end
      end
      img:drawPixel(x, y, c)
    end
  end end
  -- glint on the front band and the back rim
  for _, p in ipairs({ { -5, -7 }, { -4, -7 }, { 6, -7 } }) do
    img:drawPixel(math.floor(cx + p[1]), math.floor(cy + p[2]), P.CREAM)
  end

  local ey = math.floor(cy + 3)
  local exs = { math.floor(cx - 5), math.floor(cx + 3) }
  for _, ex in ipairs(exs) do
    local e = opts.eyes or "open"
    if e == "open" or e == "side" then
      for yy = 0, 2 do for xx = 0, 1 do img:drawPixel(ex + xx, ey + yy, P.SHADOW) end end
      img:drawPixel(e == "side" and ex + 1 or ex, ey, P.CREAM)
    elseif e == "blink" then
      img:drawPixel(ex, ey + 2, P.SHADOW); img:drawPixel(ex + 1, ey + 2, P.SHADOW)
    elseif e == "happy" then
      img:drawPixel(ex - 1, ey + 2, P.SHADOW); img:drawPixel(ex, ey + 1, P.SHADOW)
      img:drawPixel(ex + 1, ey + 1, P.SHADOW); img:drawPixel(ex + 2, ey + 2, P.SHADOW)
    end
  end
  local my, mx = ey + 3, math.floor(cx) - 1
  local m = opts.mouth or "none"
  if m == "open" then
    for yy = 0, 1 do for xx = 0, 1 do img:drawPixel(mx + xx, my + yy, P.SHADOW) end end
  elseif m == "smile" then
    img:drawPixel(mx - 1, my, P.SHADOW); img:drawPixel(mx, my + 1, P.SHADOW)
    img:drawPixel(mx + 1, my + 1, P.SHADOW); img:drawPixel(mx + 2, my, P.SHADOW)
  elseif m == "flat" then
    img:drawPixel(mx, my + 1, P.SHADOW); img:drawPixel(mx + 1, my + 1, P.SHADOW)
  end

  if opts.tapped then  -- turned 90 degrees clockwise, the most Magic thing a permanent can do
    local rot = L.image(W, H)
    for y = 0, H - 1 do for x = 0, W - 1 do
      local c = img:getPixel(x, y)
      if c ~= 0 then rot:drawPixel(H - 1 - y, x, c) end
    end end
    img = rot
  end
  L.shadow(L.outline(img))
  if opts.sparkles then sparkle(img, 3, 4, true); sparkle(img, 24, 3, false); sparkle(img, 25, 21, false) end
  return img
end

local poses = {
  { "idle", { eyes = "open" }, 400 },
  { "bob", { eyes = "open", dy = -1 }, 400 },
  { "blink", { eyes = "blink" }, 120 },
  { "talk", { eyes = "open", mouth = "open" }, 120 },
  { "talk2", { eyes = "open", mouth = "flat", dy = -1 }, 120 },
  { "point", { eyes = "side", mouth = "smile" }, 300 },
  { "nope", { eyes = "blink", mouth = "flat" }, 300 },
  { "cheer", { eyes = "happy", mouth = "smile", dy = -1, sparkles = true }, 300 },
  { "tap", { eyes = "happy", mouth = "open", tapped = true }, 300 },
}
-- The ring with a face is the art on Sol's big intro card (and on his little one, below).
local frames = {}
for i, p in ipairs(poses) do frames[i] = { name = p[1], img = sol(p[2]), ms = p[3] } end
L.sheet("sol_ring", frames)

-- Mana pips: "c" is colorless (what Sol taps for), "one" is the {1} on his card.
local function pip(sym)
  local img = L.image(11, 11)
  for y = 0, 10 do for x = 0, 10 do
    local d = math.sqrt((x - 5) ^ 2 + (y - 5) ^ 2)
    if d <= 4.6 then img:drawPixel(x, y, (x + y > 12 and d > 2.5) and P.GRAY or P.LIGHT) end
  end end
  if sym == "c" then
    for _, p in ipairs({ { 5, 2 }, { 4, 3 }, { 6, 3 }, { 3, 4 }, { 7, 4 }, { 3, 5 }, { 7, 5 }, { 4, 6 }, { 6, 6 }, { 5, 7 } }) do
      img:drawPixel(p[1], p[2] + 0, P.SHADOW)
    end
  else
    F.glyph(img, "1", 3, 2, 1, P.SHADOW, P.SHADOW)
  end
  img:drawPixel(3, 2, P.CREAM)
  return L.shadow(L.outline(img))
end
L.sheet("mana", { { name = "c", img = pip("c") }, { name = "one", img = pip("one") } })

-- Sol's card for the tour intro: name bar with the {1}, a sunburst art box (Sol is drawn over
-- it at runtime so he can animate, centred at (33, 31)), ARTIFACT type line, and an empty text
-- box for the prompts.
do
  local CW, CH = 66, 88
  local img = L.image(CW, CH)
  local function box(x0, y0, x1, y1, fill, border)
    for y = y0, y1 do for x = x0, x1 do
      local corner = (x == x0 or x == x1) and (y == y0 or y == y1)
      if not corner then img:drawPixel(x, y, (x == x0 or x == x1 or y == y0 or y == y1) and (border or P.OUTLINE) or fill) end
    end end
  end
  box(0, 0, CW - 1, CH - 1, P.GRAY)
  for y = 1, CH - 2 do for x = 1, CW - 2 do  -- brushed artifact frame
    if (x * 3 + y) % 7 == 0 then img:drawPixel(x, y, P.MID) elseif (x + y * 5) % 11 == 0 then img:drawPixel(x, y, P.LIGHT) end
  end end
  box(3, 3, CW - 4, 13, P.PALE)
  local name = "SOL RING"
  for i = 1, #name do F.glyph(img, name:sub(i, i), 4 + (i - 1) * 6, 5, 1, P.DARK, P.MID) end
  L.blit(img, pip("one"), CW - 15, 2)
  box(4, 15, CW - 5, 46, P.SHADOW)
  for y = 16, 45 do for x = 5, CW - 6 do  -- sunburst behind Sol
    local a = math.atan(y - 31, x - 32.5)
    local d = math.sqrt((x - 32.5) ^ 2 + (y - 31) ^ 2)
    local ray = math.floor((a + math.pi) / (2 * math.pi) * 16) % 2 == 0
    local v = (ray and 0.75 or 0.45) - d / 40 + L.dither(x, y) * 0.25
    img:drawPixel(x, y, v > 0.62 and GOLD[3] or v > 0.4 and GOLD[2] or v > 0.2 and GOLD[1] or P.DARK)
  end end
  box(3, 48, CW - 4, 57, P.PALE)
  local ty = "ARTIFACT"
  for i = 1, #ty do F.glyph(img, ty:sub(i, i), 5 + (i - 1) * 6, 49, 1, P.DARK, P.MID) end
  box(4, 59, CW - 5, CH - 4, P.CREAM)  -- prompts: a keycap line at y 61, a text line at y 75
  L.sheet("sol_card", { { name = "card", img = img } })
end

-- Sol himself is a little Sol Ring card: gray artifact frame, SOL and the {1} in the name strip,
-- the ring over a sunburst as the art with his face on its front band, and {T}: add two colorless
-- in the bottom strip. 24x32 in a 34x34 cell so "tap" (the whole card turned 90 degrees clockwise,
-- the way you tap a real card) shares the anchor. One frame per pose, same names as the ring.
do
  local CW, CH, CELL = 24, 32, 34
  -- 3x5 caps for the name strip; the 5x7 font doesn't fit
  local MICRO = {
    S = { "###", "#..", "###", "..#", "###" },
    O = { "###", "#.#", "#.#", "#.#", "###" },
    L = { "#..", "#..", "#..", "#..", "###" },
  }
  local function card(opts)
    local img = L.image(CW, CH)
    for y = 0, CH - 1 do for x = 0, CW - 1 do
      local corner = (x == 0 or x == CW - 1) and (y == 0 or y == CH - 1)
      if not corner then
        local c
        if x == 0 or y == 0 or x == CW - 1 or y == CH - 1 then c = P.OUTLINE
        elseif x == 1 or y == 1 or x == CW - 2 or y == CH - 2 then c = (x + y) % 5 == 0 and P.PALE or P.LIGHT
        elseif y <= 7 or y >= CH - 8 then c = P.SHADOW  -- name strip, text strip
        else
          local a = math.atan(y + 0.5 - 15, x + 0.5 - CW / 2)
          local d = math.sqrt((x + 0.5 - CW / 2) ^ 2 + (y + 0.5 - 15) ^ 2)
          local ray = math.floor((a + math.pi) / (2 * math.pi) * 12) % 2 == 0
          local v = (ray and 1.0 or 0.62) - d / 22 + L.dither(x, y) * 0.25
          c = v > 0.78 and GOLD[4] or v > 0.55 and GOLD[3] or v > 0.32 and GOLD[2] or GOLD[1]
        end
        img:drawPixel(x, y, c)
      end
    end end
    for i, ch in ipairs({ "S", "O", "L" }) do
      for y, row in ipairs(MICRO[ch]) do for x = 1, 3 do
        if row:sub(x, x) == "#" then img:drawPixel(3 + (i - 1) * 4 + x - 1, 2 + y, P.CREAM) end
      end end
    end
    for y = 0, 4 do for x = 0, 4 do  -- the {1}
      if (x - 2) ^ 2 + (y - 2) ^ 2 <= 5 then img:drawPixel(CW - 8 + x, 2 + y, P.LIGHT) end
    end end
    for _, p in ipairs({ { 2, 1 }, { 2, 2 }, { 2, 3 }, { 1, 1 } }) do img:drawPixel(CW - 8 + p[1], 2 + p[2], P.SHADOW) end
    for _, dx in ipairs({ 7, 13 }) do  -- {C}{C}
      for _, p in ipairs({ { 1, 0 }, { 0, 1 }, { 2, 1 }, { 1, 2 } }) do img:drawPixel(dx + p[1], CH - 6 + p[2], P.LIGHT) end
      img:drawPixel(dx + 1, CH - 5, P.GRAY)
    end
    -- the ring, the face on its front band
    local rx, ry = CW / 2, 16.5
    for y = 8, CH - 9 do for x = 2, CW - 3 do
      local px, py = x + 0.5, y + 0.5
      local o = ((px - rx) / 9) ^ 2 + ((py - ry) / 6.6) ^ 2
      local i = ((px - rx) / 5.6) ^ 2 + ((py - ry + 2.6) / 2.4) ^ 2
      if o <= 1 and i > 1 then
        local c = py < ry - 2.6 and (o > 0.7 and GOLD[4] or GOLD[2])
            or (py < ry + 0.5 and GOLD[5] or py < ry + 3.5 and GOLD[4] or GOLD[3])
        img:drawPixel(x, y, c)
      elseif o <= 1.3 then img:drawPixel(x, y, P.OUTLINE)
      end
      if i <= 1 then img:drawPixel(x, y, P.SHADOW) end
    end end
    local ey, e = 17, opts.eyes or "open"
    for _, ex in ipairs({ 8, 14 }) do
      if e == "open" or e == "side" then
        img:drawPixel(ex, ey, P.SHADOW); img:drawPixel(ex + 1, ey, P.SHADOW)
        img:drawPixel(ex, ey + 1, P.SHADOW); img:drawPixel(ex + 1, ey + 1, P.SHADOW)
        img:drawPixel(e == "side" and ex + 1 or ex, ey, P.CREAM)
      elseif e == "blink" then
        img:drawPixel(ex, ey + 1, P.SHADOW); img:drawPixel(ex + 1, ey + 1, P.SHADOW)
      elseif e == "happy" then
        img:drawPixel(ex - 1, ey + 1, P.SHADOW); img:drawPixel(ex, ey, P.SHADOW)
        img:drawPixel(ex + 1, ey, P.SHADOW); img:drawPixel(ex + 2, ey + 1, P.SHADOW)
      end
    end
    local m, my = opts.mouth or "none", 20
    if m == "open" then
      for _, p in ipairs({ { 11, 0 }, { 12, 0 }, { 11, 1 }, { 12, 1 } }) do img:drawPixel(p[1], my + p[2], P.SHADOW) end
    elseif m == "smile" then
      for _, p in ipairs({ { 10, 0 }, { 11, 1 }, { 12, 1 }, { 13, 0 } }) do img:drawPixel(p[1], my + p[2], P.SHADOW) end
    elseif m == "flat" then
      img:drawPixel(11, my + 1, P.SHADOW); img:drawPixel(12, my + 1, P.SHADOW)
    end
    if opts.tapped then
      local rot = L.image(CH, CW)
      for y = 0, CH - 1 do for x = 0, CW - 1 do
        local c = img:getPixel(x, y)
        if c ~= 0 then rot:drawPixel(CH - 1 - y, x, c) end
      end end
      img = rot
    end
    local out = L.image(CELL, CELL)
    L.blit(out, img, (CELL - img.width) // 2, (CELL - img.height) // 2 - 1 + (opts.dy or 0))
    L.shadow(out, 1)
    if opts.sparkles then sparkle(out, 2, 4, true); sparkle(out, 31, 3, false); sparkle(out, 31, 26, false) end
    return out
  end
  local cards = {}
  for i, p in ipairs(poses) do cards[i] = { name = p[1], img = card(p[2]), ms = p[3] } end
  L.sheet("mascot", cards, { gif = true })
end

-- The tutorial's pointing finger. Tip is the top of the index finger, 4 px in from the
-- left of the 16x20 cell; "press" squashes the finger a pixel so the tap reads.
local FINGER = {
  "...ww........",
  "..wwww.......",
  "..wwww.......",
  "..wwww.......",
  "..wwwwww.....",
  "..wwwwlwwww..",
  "..wwwwwwlwwww",
  "wwwwwwwwwwlww",
  "wwwwwwwwwwwww",
  ".wwwwwwwwwwwe",
  "..wwwwwwwwwwe",
  "..wwwwwwwwwe.",
  "...wwwwwwwee.",
  "....wwwwwee..",
  "....lllllll..",
  "....lllllll..",
}
local pressed = {}
for i, row in ipairs(FINGER) do if i ~= 3 then pressed[#pressed + 1] = row end end
L.sheet("finger", {
  { name = "point", img = L.stamp(L.ascii(FINGER), 16, 20) },
  { name = "press", img = L.stamp(L.ascii(pressed), 16, 20) },
})
print("mascot ok")
