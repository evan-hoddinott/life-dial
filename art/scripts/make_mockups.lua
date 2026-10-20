-- UX mockups for the v2 flow (turnless overview, player screen, two-step
-- commander damage, back pill, control hints), drawn with the real assets.
-- Writes 240x240 PNGs to ../docs/mockups/.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local F = dofile(app.params.root .. "/scripts/font.lua")
local P, K = L.P, L.KEY
local OUT = app.params.root .. "/../docs/mockups/"
local S, R = 120, 60

-- assets -------------------------------------------------------------------------
local function frames(name)
  local spr = app.open(L.ROOT .. "/sprites/" .. name .. ".aseprite")
  local byTag, list = {}, {}
  for i, fr in ipairs(spr.frames) do
    local img = Image(spr.spec); img:clear(0); img:drawSprite(spr, fr)
    list[i] = img
  end
  for _, tag in ipairs(spr.tags) do byTag[tag.name] = list[tag.fromFrame.frameNumber] end
  spr:close()
  return byTag, list
end
local ICON = frames("icons")
local _, DIG = frames("digits_md")
local _, DIGBIG = frames("digits")

-- new glyphs (cream, outlined) ------------------------------------------------------
local function glyph(rows, key)
  local img = L.ascii(rows)
  if key then
    for y = 0, img.height - 1 do for x = 0, img.width - 1 do
      if img:getPixel(x, y) ~= 0 then img:drawPixel(x, y, key) end end end
  end
  local out = L.image(img.width + 2, img.height + 3)
  L.blit(out, img, 1, 1)
  return L.shadow(L.outline(out))
end
local G = {
  knob = { "....www....", ".w.wwwww.w.", "ww.wwwww.ww", ".w.wwwww.w.", "....www...." },
  press = { "...w...", "...w...", ".wwwww.", "..www..", "...w...", ".......", "..www..", ".wwwww.", "..www.." },
  tap = { "..w....", ".www...", ".www...", ".wwwww.", ".wwwwww", "wwwwwww", "wwwwwww", ".wwwww.", "..www.." },
  back = { "....w.......", "...ww.......", "..wwwwwwwww.", ".wwwwwwwwwww", "..wwwwwwwww.", "...ww.......", "....w......." },
  rewind = { "....w.....w..", "...ww....ww..", "..www...www..", ".wwww..wwww..", "..www...www..", "...ww....ww..", "....w.....w.." },
  arrow = { "..w..", "..ww.", "wwwww", "..ww.", "..w.." },
}

-- drawing helpers ------------------------------------------------------------------
local function canvas() return L.image(S, S) end
local function put(dst, src, x, y) L.blit(dst, src, x, y) end
local function putC(dst, src, cx, y) L.blit(dst, src, cx - src.width // 2, y) end
local function text(str, top, bottom) return F.text(L, str, 1, top or P.CREAM, bottom or P.PALE) end

local function bg(img, ramp, accent)
  local steps = { P.OUTLINE, P.DARK, ramp[1], ramp[2], ramp[3], ramp[4] }
  for y = 0, S - 1 do for x = 0, S - 1 do
    local u, v = (x + 0.5 - R) / R, (y + 0.5 - R) / R
    local r = math.sqrt(u * u + v * v)
    if r <= 1 then
      local val = L.field(u, v, 1.3) - math.max(0, r - 0.7) * 1.4 - 0.28 * math.exp(-(r / 0.42) ^ 2)
      local c = L.quant(val, steps, x, y)
      local d = r * R
      if d > R - 3 then c = P.SHADOW elseif d > R - 4 then c = accent or ramp[2] end
      img:drawPixel(x, y, c)
    end
  end end
end

local function circle(img, cx, cy, r, c)
  for y = -r, r do for x = -r, r do
    if x * x + y * y <= r * r + r then
      local px, py = cx + x, cy + y
      if px >= 0 and py >= 0 and px < S and py < S then img:drawPixel(px, py, c) end
    end end end
end

-- Raised chip = tappable: drop shadow, dark outline, bevel highlight.
local function chip(img, cx, cy, r, ramp, opts)
  opts = opts or {}
  if not opts.flat then circle(img, cx, cy + 2, r + 1, P.SHADOW) end
  if opts.gold then circle(img, cx, cy, r + 3, P.OUTLINE); circle(img, cx, cy, r + 2, 27) end
  circle(img, cx, cy, r + 1, P.OUTLINE)
  circle(img, cx, cy, r, opts.flat and P.MID or ramp[2])
  circle(img, cx - 1, cy - 1, r - 3, opts.flat and P.GRAY or ramp[3])
end

local function pill(img, cx, cy, w, h, fill, shade, opts)
  opts = opts or {}
  local x0, y0 = cx - w // 2, cy - h // 2
  local function rect(dx, dy, ww, hh, c)
    for y = dy, dy + hh - 1 do for x = dx, dx + ww - 1 do
      local corner = (x == dx or x == dx + ww - 1) and (y == dy or y == dy + hh - 1)
      if not corner and x >= 0 and y >= 0 and x < S and y < S then img:drawPixel(x, y, c) end
    end end
  end
  if not opts.flat then rect(x0, y0 + 2, w, h, P.SHADOW) end
  rect(x0 - 1, y0 - 1, w + 2, h + 2, P.OUTLINE)
  rect(x0, y0, w, h, fill)
  rect(x0, y0 + h - 2, w, 2, shade)
end

local function number(img, v, cx, y, big, remapRamp)
  local s = tostring(v)
  local cells, adv = big and DIGBIG or DIG, big and 33 or 25
  local w = #s * adv + 1
  for i = 1, #s do
    local ch = s:sub(i, i)
    local g = (ch == "-") and 11 or (tonumber(ch) + 1)
    local cell = cells[g]
    if remapRamp then
      cell = cell:clone()
      for yy = 0, cell.height - 1 do for xx = 0, cell.width - 1 do
        local c = cell:getPixel(xx, yy)
        if c == 6 then cell:drawPixel(xx, yy, remapRamp[3]) elseif c == 7 then cell:drawPixel(xx, yy, remapRamp[4])
        elseif c == 8 then cell:drawPixel(xx, yy, remapRamp[5]) end
      end end
    end
    put(img, cell, cx - w // 2 + (i - 1) * adv, y)
  end
  return cx + w // 2
end

-- Button prompt, like a console "[A] Jump": a flat keycap naming the physical
-- control, then what it does. Flat + light border = a label, never a button.
local function keycap(word, red)
  local t = text(word, red and P.ramp.R[5] or P.CREAM, red and P.ramp.R[4] or P.LIGHT)
  local img = L.image(t.width + 4, 13)
  for y = 0, 11 do for x = 0, img.width - 1 do
    local edge = x == 0 or y == 0 or x == img.width - 1 or y == 11
    local corner = (x == 0 or x == img.width - 1) and (y == 0 or y == 11)
    if not corner then img:drawPixel(x, y, edge and (red and P.ramp.R[3] or P.GRAY) or P.SHADOW) end
  end end
  L.blit(img, t, 2, 1)
  return img
end

local function hint(img, key, word, cx, y, red)
  local k = keycap(key, red)
  local t = text(word)
  local w = k.width + 2 + t.width
  put(img, k, cx - w // 2, y)
  put(img, t, cx - w // 2 + k.width + 2, y + 1)
end

local function seatLife(img, i, n, life, opts)
  opts = opts or {}
  local a = -math.pi / 2 + (i - 1) * 2 * math.pi / n
  local d = 46 - (opts.lift and 3 or 0)
  local x, y = math.floor(R + math.cos(a) * d + 0.5), math.floor(R + math.sin(a) * d + 0.5)
  local ramp = P.ramp[P.SEATS[i]]
  chip(img, x, y, 10, ramp, opts)
  if opts.icon then put(img, ICON[opts.icon], x - 8, y - 8)
  elseif life then putC(img, text(tostring(life)), x, y - 4) end
  return x, y
end

local function save(img, name)
  local spr = P.newSprite(S, S)
  spr.cels[1].image = img
  spr:resize(S * 2, S * 2)
  spr:saveCopyAs(OUT .. name .. ".png")
  spr:close()
end

local CREAM_RAMP = { 2, 3, 6, 7, 8 }
local RED, GOLD, GREEN = P.ramp.R, P.ramp.W, P.ramp.G
local LIVES = { 34, 40, 27, 40 }

-- 1. Overview: knob moves the cursor, nothing changes until you open a player --------
do
  local img = canvas()
  bg(img, P.ramp.G, nil)
  for i = 1, 4 do seatLife(img, i, 4, LIVES[i], { gold = i == 3, lift = i == 3 }) end
  putC(img, text("P3", P.ramp.G[4], P.ramp.G[3]), 60, 27)
  number(img, 27, 60, 38)
  hint(img, "PRESS", "OPEN P3", 60, 77)  -- one line: the next useful action
  save(img, "1_overview")
end

-- 2. Player screen: knob edits LIFE (gold ring + knob badge), chips are tappable ----
local function playerRing(img, focus)
  local items = { "life", "cmd_damage", "poison", "energy", "experience", false, "rad", "monarch", "initiative",
                  "city_blessing" }
  for i, name in ipairs(items) do
    local a = -math.pi / 2 + (i - 1) * 2 * math.pi / #items
    local x, y = math.floor(R + math.cos(a) * 47 + 0.5), math.floor(R + math.sin(a) * 47 + 0.5)
    if name then
      local isFocus = name == focus
      chip(img, x, y - (isFocus and 2 or 0), 9, isFocus and GOLD or P.ramp.N, { gold = isFocus })
      local ic = ICON[name]
      put(img, ic, x - 8, y - 8 - (isFocus and 2 or 0))
    else
      -- BACK lives in the same place on every screen: bottom, orange
      pill(img, x, y - 1, 30, 13, 35, 34)
      local b = glyph(G.back)
      put(img, b, x - 13, y - 7)
      put(img, text("BACK"), x - 1, y - 6)
    end
  end
end

do
  local img = canvas()
  bg(img, P.ramp.G)
  playerRing(img, "life")
  putC(img, text("P3", P.ramp.G[4], P.ramp.G[3]), 60, 25)
  number(img, 27, 60, 34)
  hint(img, "TURN", "LIFE", 60, 74)
  save(img, "2_player")
end

-- 3. Commander damage, step 1 of 2: how much? -----------------------------------
local function stepDots(img, step)
  for i = 1, 2 do circle(img, 54 + (i - 1) * 12, 10, 2, i == step and 27 or P.MID) end
end

do
  local img = canvas()
  bg(img, P.ramp.R, P.ramp.R[2])
  stepDots(img, 1)
  -- the sentence, left to right: [sword] hits [P3 chip]
  put(img, ICON.cmd_damage, 36, 17)
  put(img, glyph(G.arrow, P.ramp.R[4]), 54, 21)
  chip(img, 75, 25, 9, P.ramp.G)
  putC(img, text("P3", P.CREAM), 75, 21)
  number(img, 7, 60, 37, false, RED)
  -- preview: what will happen to P3's life
  local from, to = text("27", P.ramp.G[4], P.ramp.G[3]), text("20", P.ramp.R[4], P.ramp.R[3])
  put(img, from, 37, 77)
  put(img, glyph(G.arrow, P.CREAM), 55, 79)
  put(img, to, 69, 77)
  hint(img, "TURN", "AMOUNT", 60, 88)
  pill(img, 60, 105, 34, 13, 21, 20)
  putC(img, text("NEXT"), 60, 101)
  save(img, "3_cmdr_amount")
end

-- 4. Step 2 of 2: who dealt it? Opponents ring with their running totals ----------
do
  local img = canvas()
  bg(img, P.ramp.R, P.ramp.R[2])
  stepDots(img, 2)
  for i = 1, 4 do
    if i == 3 then
      local x, y = seatLife(img, i, 4, nil, { flat = true })  -- the victim: flat = not pickable
      putC(img, text("P3", P.LIGHT, P.GRAY), x, y - 4)
    else
      local x, y = seatLife(img, i, 4, nil, { gold = i == 1, lift = i == 1 })
      putC(img, text("P" .. i), x, y - 4 - (i == 1 and 3 or 0))
    end
  end
  putC(img, text("WHO HIT P3?"), 60, 28)
  -- selected source: P1, 12 -> 19 of 21, with a meter
  putC(img, text("P1", P.ramp.R[4], P.ramp.R[3]), 60, 41)
  local from, to = text("12", P.CREAM), text("19", P.ramp.R[4], P.ramp.R[3])
  put(img, from, 37, 53); put(img, glyph(G.arrow, P.CREAM), 55, 55); put(img, to, 69, 53)
  -- 21-point meter: filled = before, red = this hit
  for i = 0, 20 do
    local x = 39 + i * 2
    local c = i < 12 and P.LIGHT or (i < 19 and P.ramp.R[3] or P.DARK)
    for yy = 66, 69 do img:drawPixel(x, yy, c) end
    img:drawPixel(x, 65, P.OUTLINE); img:drawPixel(x, 70, P.OUTLINE)
  end
  put(img, text("21"), 82, 63)
  hint(img, "TURN", "PICK", 60, 74)
  pill(img, 60, 92, 42, 13, P.ramp.R[3], P.ramp.R[2])
  putC(img, text("DEAL 7"), 60, 88)
  save(img, "4_cmdr_source")
end

-- 5. Result toast back on the overview --------------------------------------------
do
  local img = canvas()
  bg(img, P.ramp.G)
  local lives = { 34, 40, 20, 40 }
  for i = 1, 4 do seatLife(img, i, 4, lives[i], { gold = i == 3, lift = i == 3 }) end
  putC(img, text("P3", P.ramp.G[4], P.ramp.G[3]), 60, 27)
  number(img, 20, 60, 38, false, RED)
  -- toast: P1 [sword] P3  -7
  pill(img, 60, 84, 64, 13, P.DARK, P.OUTLINE, { flat = true })
  put(img, text("P1", P.ramp.R[4], P.ramp.R[3]), 31, 80)
  put(img, ICON.cmd_damage, 44, 76)
  put(img, text("P3", P.ramp.G[4], P.ramp.G[3]), 59, 80)
  put(img, text("-7", P.ramp.R[4], P.ramp.R[3]), 77, 80)
  save(img, "5_cmdr_done")
end

-- 6. Table menu with the new BACK pill and a rewind icon for undo -------------------
do
  local img = canvas()
  bg(img, P.ramp.B, 29)
  local items = { "d20", "coin", "experience", "day", false, "rewind", "settings", "timer" }
  for i, name in ipairs(items) do
    local a = -math.pi / 2 + (i - 1) * 2 * math.pi / #items
    local x, y = math.floor(R + math.cos(a) * 46 + 0.5), math.floor(R + math.sin(a) * 46 + 0.5)
    if name then
      local isSel = i == 6
      chip(img, x, y - (isSel and 2 or 0), 10, isSel and GOLD or P.ramp.N, { gold = isSel })
      if name == "rewind" then put(img, glyph(G.rewind), x - 7, y - 6 - (isSel and 2 or 0))
      else put(img, ICON[name], x - 8, y - 8 - (isSel and 2 or 0)) end
    else
      pill(img, x, y - 1, 30, 13, 35, 34)
      put(img, glyph(G.back), x - 13, y - 7)
      put(img, text("BACK"), x - 1, y - 6)
    end
  end
  local rw = L.ascii(G.rewind, 2)
  putC(img, (function() local o = L.image(rw.width + 2, rw.height + 3); L.blit(o, rw, 1, 1); return L.shadow(L.outline(o)) end)(), 60, 32)
  putC(img, text("UNDO"), 60, 56)
  putC(img, text("P3 -7", P.ramp.R[4], P.ramp.R[3]), 60, 66)  -- feedforward: what undo will revert
  hint(img, "PRESS", "UNDO", 60, 76)
  save(img, "6_table_menu")
end

-- 7. Controls card (Settings > Controls, and shown once on first boot) ---------------
do
  local img = canvas()
  bg(img, P.ramp.N, P.ramp.N[3])
  putC(img, text("CONTROLS", 27, 26), 60, 14)
  local rows = {
    { "TURN", "CHANGE" },
    { "PRESS", "OK" },
    { "HOLD", "MENU" },
    { "HOLD+TURN", "X5", true },
    { "TAP", "BUTTONS" },
  }
  for i, r in ipairs(rows) do hint(img, r[1], r[2], 60, 26 + (i - 1) * 14, r[3]) end
  pill(img, 60, 102, 30, 13, 35, 34)
  putC(img, text("GOT IT"), 60, 98)
  save(img, "7_controls")
end

print("mockups ok")
