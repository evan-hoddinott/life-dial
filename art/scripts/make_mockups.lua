-- UX mockups for the v2 flow, drawn with the real assets, plus a layout
-- checker: every element registers its box, and the script reports anything
-- that leaves the bezel or overlaps another element. Writes 240x240 PNGs to
-- ../docs/mockups/.
--
-- Layout rules (see docs/UX_V2.md):
--   * Seats/ring chips live on the LEFT and RIGHT arcs only.
--   * TOP cap = the subject (whose screen this is). BOTTOM cap = the one big
--     button (BACK / NEXT / DEAL).
--   * Centre = one big number + at most one line.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local F = dofile(app.params.root .. "/scripts/font.lua")
local P = L.P
local OUT = app.params.root .. "/../docs/mockups/"
local S, R = 120, 60
local BEZEL = 55.5    -- usable radius inside the bezel
local RING = 43       -- seat ring radius (overview, who-hit)
local MENU_RING = 42  -- ring menus and the player screen's bottom arc
local CAP = 36        -- half-angle (deg) of the reserved top and bottom caps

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

local function outlined(rows, color, scale)
  local img = L.ascii(rows, scale)
  if color then
    for y = 0, img.height - 1 do for x = 0, img.width - 1 do
      if img:getPixel(x, y) ~= 0 then img:drawPixel(x, y, color) end end end
  end
  local out = L.image(img.width + 2, img.height + 3)
  L.blit(out, img, 1, 1)
  return L.shadow(L.outline(out))
end
local G = {
  back = { "...w......", "..ww......", ".wwwwwwww.", "wwwwwwwwww", ".wwwwwwww.", "..ww......", "...w......" },
  rewind = { "....w.....w..", "...ww....ww..", "..www...www..", ".wwww..wwww..", "..www...www..", "...ww....ww..", "....w.....w.." },
  arrow = { "..w..", "..ww.", "wwwww", "..ww.", "..w.." },
  left = { "..w", ".ww", "www", ".ww", "..w" },
  right = { "w..", "ww.", "www", "ww.", "w.." },
  more = { "ww.ww.ww.", "ww.ww.ww." },
}

-- layout registry + checker --------------------------------------------------------
local boxes, issues = {}, {}
local function reg(name, x, y, w, h)
  boxes[#boxes + 1] = { name = name, x0 = x, y0 = y, x1 = x + w - 1, y1 = y + h - 1 }
end
local function regCircle(name, cx, cy, r)  -- chips are round; check them as circles
  boxes[#boxes + 1] = { name = name, circle = true, cx = cx + 0.5, cy = cy + 0.5, r = r + 0.5,
                        x0 = cx - r, y0 = cy - r, x1 = cx + r, y1 = cy + r }
end
local function farthest(b)  -- distance from the dial centre to the shape's farthest point
  if b.circle then return math.sqrt((b.cx - R) ^ 2 + (b.cy - R) ^ 2) + b.r end
  local d = 0
  for _, c in ipairs({ { b.x0, b.y0 }, { b.x1 + 1, b.y0 }, { b.x0, b.y1 + 1 }, { b.x1 + 1, b.y1 + 1 } }) do
    d = math.max(d, math.sqrt((c[1] - R) ^ 2 + (c[2] - R) ^ 2))
  end
  return d
end
local function overlaps(a, b)
  if a.circle and b.circle then
    return math.sqrt((a.cx - b.cx) ^ 2 + (a.cy - b.cy) ^ 2) < a.r + b.r
  end
  if b.circle then a, b = b, a end
  if a.circle then
    local nx = math.max(b.x0, math.min(a.cx, b.x1 + 1))
    local ny = math.max(b.y0, math.min(a.cy, b.y1 + 1))
    return (a.cx - nx) ^ 2 + (a.cy - ny) ^ 2 < a.r * a.r
  end
  return a.x0 <= b.x1 and b.x0 <= a.x1 and a.y0 <= b.y1 and b.y0 <= a.y1
end
local function check(scene)
  for _, b in ipairs(boxes) do
    local d = farthest(b)
    if d > BEZEL then issues[#issues + 1] = ("%s: %s clips the bezel (%.1f)"):format(scene, b.name, d) end
  end
  for i = 1, #boxes do for j = i + 1, #boxes do
    if overlaps(boxes[i], boxes[j]) then
      issues[#issues + 1] = ("%s: %s overlaps %s"):format(scene, boxes[i].name, boxes[j].name)
    end
  end end
  boxes = {}
end

-- drawing ------------------------------------------------------------------------
local function canvas() return L.image(S, S) end
local function put(dst, src, x, y, name)
  L.blit(dst, src, x, y)
  if name then reg(name, x, y, src.width, src.height) end
end
local function putC(dst, src, cx, y, name) put(dst, src, cx - src.width // 2, y, name) end
local function text(str, top, bottom) return F.text(L, str, 1, top or P.CREAM, bottom or P.PALE) end

local function bg(img, ramp, accent)
  local steps = { P.OUTLINE, P.DARK, ramp[1], ramp[2], ramp[3], ramp[4] }
  for y = 0, S - 1 do for x = 0, S - 1 do
    local u, v = (x + 0.5 - R) / R, (y + 0.5 - R) / R
    local r = math.sqrt(u * u + v * v)
    if r <= 1 then
      local val = L.field(u, v, 1.3) - math.max(0, r - 0.7) * 1.4 - 0.32 * math.exp(-(r / 0.45) ^ 2)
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

-- Raised chip = tappable. Flat chip = information / unavailable.
local function chip(img, cx, cy, r, ramp, name, opts)
  opts = opts or {}
  if not opts.flat then circle(img, cx, cy + 2, r + 1, P.SHADOW) end
  if opts.gold then circle(img, cx, cy, r + 2, 27) end
  circle(img, cx, cy, r + 1, P.OUTLINE)
  circle(img, cx, cy, r, opts.flat and P.MID or ramp[2])
  circle(img, cx - 1, cy - 1, r - 3, opts.flat and P.GRAY or ramp[3])
  regCircle(name, cx, cy + (opts.flat and 0 or 1), r + 2)
end

local function pill(img, cx, cy, w, h, fill, shade, name, opts)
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
  reg(name, x0 - 1, y0 - 1, w + 2, h + 2 + (opts.flat and 0 or 2))
end

-- Bottom-cap button: an icon/label pill. Pressing the knob does the same thing.
local function button(img, label, fill, shade, iconRows)
  local t = text(label)
  local ic = iconRows and outlined(iconRows) or nil
  local w = t.width + 6 + (ic and ic.width + 1 or 0)
  local cy = 97
  pill(img, 60, cy, w, 13, fill, shade, label .. " button")
  local x = 60 - w // 2 + 3
  if ic then L.blit(img, ic, x - 1, cy - 6); x = x + ic.width end
  L.blit(img, t, x, cy - 5)
end
-- BACK is always an orange round chip with an arrow at 6 o'clock.
local function backButton(img)
  chip(img, 60, 100, 9, P.ramp.O, "BACK chip")
  L.blit(img, outlined(G.back), 54, 95)
end

-- Top cap: the subject of the screen.
local function subject(img, str, ramp)
  putC(img, text(str, ramp and ramp[4], ramp and ramp[3]), 60, 11, "subject")
end

-- Big number; with chevrons when the knob changes it.
local function number(img, v, y, remapRamp, knob)
  local s = tostring(v)
  local w = #s * 25 + 1
  local x0 = 60 - w // 2
  for i = 1, #s do
    local ch = s:sub(i, i)
    local cell = DIG[(ch == "-") and 11 or (tonumber(ch) + 1)]
    if remapRamp then
      cell = cell:clone()
      for yy = 0, cell.height - 1 do for xx = 0, cell.width - 1 do
        local c = cell:getPixel(xx, yy)
        if c == 6 then cell:drawPixel(xx, yy, remapRamp[3]) elseif c == 7 then cell:drawPixel(xx, yy, remapRamp[4])
        elseif c == 8 then cell:drawPixel(xx, yy, remapRamp[5]) end
      end end
    end
    L.blit(img, cell, x0 + (i - 1) * 25, y)
  end
  reg("number", x0, y, w, 37)
  if knob then
    local l, r = outlined(G.left, 27), outlined(G.right, 27)
    put(img, l, x0 - l.width - 1, y + 14, "chevron L")
    put(img, r, x0 + w + 1, y + 14, "chevron R")
  end
end

-- Keycap prompt ("[TURN] PICK"): flat, light border = a label, never a button.
local function keycap(word)
  local t = text(word, P.CREAM, P.LIGHT)
  local img = L.image(t.width + 4, 13)
  for y = 0, 11 do for x = 0, img.width - 1 do
    local edge = x == 0 or y == 0 or x == img.width - 1 or y == 11
    local corner = (x == 0 or x == img.width - 1) and (y == 0 or y == 11)
    if not corner then img:drawPixel(x, y, edge and P.GRAY or P.SHADOW) end
  end end
  L.blit(img, t, 2, 1)
  return img
end
local function hint(img, key, word, y)
  local k, t = keycap(key), text(word)
  local w = k.width + 2 + t.width
  L.blit(img, k, 60 - w // 2, y)
  L.blit(img, t, 60 - w // 2 + k.width + 2, y + 1)
  reg("hint " .. key, 60 - w // 2, y, w, 13)
end

-- Side-arc slots: n positions on the left/right arcs, skipping the caps.
-- Clockwise from the top right, so seat order still goes around the table.
local function slot(i, n)
  local arc = 180 - 2 * CAP
  local step = 2 * arc / n
  local pos = (i - 0.5) * step
  local deg = pos < arc and (-90 + CAP + pos) or (90 + CAP + pos - arc)
  local a = math.rad(deg)
  return math.floor(R + math.cos(a) * RING + 0.5), math.floor(R + math.sin(a) * RING + 0.5), a
end
-- the selected chip lifts toward the centre, never out into the bezel
local function lifted(i, n, lift)
  local x, y, a = slot(i, n)
  if lift then x, y = math.floor(x - math.cos(a) * 2 + 0.5), math.floor(y - math.sin(a) * 2 + 0.5) end
  return x, y
end
local function chipR(n) return n >= 7 and 8 or 9 end

local function seat(img, i, n, label, opts)
  opts = opts or {}
  local x, y = lifted(i, n, opts.lift)
  local ramp = P.ramp[P.SEATS[i]]
  chip(img, x, y, chipR(n), ramp, "seat " .. i, opts)
  local t = text(label, opts.flat and P.LIGHT or P.CREAM, opts.flat and P.GRAY or P.PALE)
  L.blit(img, t, x - t.width // 2, y - 4)
end

local function save(img, name)
  check(name)
  local spr = P.newSprite(S, S)
  spr.cels[1].image = img
  spr:resize(S * 2, S * 2)
  spr:saveCopyAs(OUT .. name .. ".png")
  spr:close()
end

local RED, GOLD, GREEN, N = P.ramp.R, P.ramp.W, P.ramp.G, P.ramp.N

-- Full-ring slot (seats): half a step off the top so 12 and 6 o'clock stay
-- clear; clockwise from the top right.
local function ringPos(i, n, radius, lift)
  local a = -math.pi / 2 + (i - 0.5) * 2 * math.pi / n
  local r = (radius or RING) - (lift and 2 or 0)
  return math.floor(R + math.cos(a) * r + 0.5), math.floor(R + math.sin(a) * r + 0.5)
end
-- Bottom arc ("hand of cards"): 7 slots from 3 o'clock round to 9 o'clock.
local function handPos(i, lift)
  local a = math.rad(90 + (i - 4) * 30)
  local r = MENU_RING - (lift and 2 or 0)
  return math.floor(R + math.cos(a) * r + 0.5), math.floor(R + math.sin(a) * r + 0.5)
end

local function seatAt(img, i, n, label, opts)
  opts = opts or {}
  local x, y = ringPos(i, n, RING)  -- selection = gold ring + an in-place bounce (no lift)
  chip(img, x, y, chipR(n), P.ramp[P.SEATS[i]], "seat " .. i, opts)
  local t = text(label, opts.flat and P.LIGHT or P.CREAM, opts.flat and P.GRAY or P.PALE)
  L.blit(img, t, x - t.width // 2, y - 4)
end

-- Label line above the big number: "P3", or a short result toast.
local function labelLine(img, parts, y)
  local w = 0
  for _, part in ipairs(parts) do w = w + part.width end
  local x = 60 - w // 2
  for _, part in ipairs(parts) do
    L.blit(img, part, x, y + (part.height > 12 and -3 or 0)); x = x + part.width
  end
  reg("label", 60 - w // 2, y - 3, w, 16)
end

-- 1. Overview -----------------------------------------------------------------------
local function overview(n, lives, cur, name, opts)
  opts = opts or {}
  local img = canvas()
  local ramp = P.ramp[P.SEATS[cur]]
  bg(img, ramp)
  for i = 1, n do seatAt(img, i, n, tostring(lives[i]), { gold = i == cur, lift = i == cur }) end
  if opts.toast then
    -- result: the attacker's seat wears the sword for a moment; no words needed
    local x, y = ringPos(opts.toast, n, RING)
    L.blit(img, ICON.cmd_damage, x - 8, y - 8)
  end
  putC(img, text("P" .. cur, ramp[4], ramp[3]), 60, 30, "label")
  number(img, lives[cur], 43, opts.toast and RED or nil)
  if opts.tip then
    -- first-time tooltip: dims the screen, explains this screen once, then never again
    for y = 0, S - 1 do for x = 0, S - 1 do
      local c = img:getPixel(x, y)
      if c ~= 0 and (x + y) % 2 == 0 then img:drawPixel(x, y, P.SHADOW) end
    end end
    boxes = {}
    pill(img, 60, 60, 74, 44, P.DARK, P.OUTLINE, "tip", { flat = true })
    local rows = { { "TURN", "PICK" }, { "PRESS", "OPEN" }, { "TAP", "A SEAT" } }
    for k, row in ipairs(rows) do
      local kc, t = keycap(row[1]), text(row[2])
      L.blit(img, kc, 26, 41 + (k - 1) * 13); L.blit(img, t, 26 + kc.width + 3, 42 + (k - 1) * 13)
    end
  end
  save(img, name)
end

overview(4, { 34, 40, 27, 40 }, 3, "1_overview")
overview(8, { 34, 40, 27, 40, 22, 40, 18, 40 }, 3, "1b_overview_8p")
overview(4, { 34, 40, 27, 40 }, 3, "1c_first_time_tip", { tip = true })

-- 2. Player screen: buttons along the bottom like a hand of cards -------------------
do
  local img = canvas()
  bg(img, GREEN)
  subject(img, "P3", GREEN)
  local hand = { "life", "cmd_damage", "poison", "back", "monarch", "initiative", "more" }
  for i, it in ipairs(hand) do
    local focus = it == "life"
    local x, y = handPos(i, focus)
    if it == "back" then
      chip(img, x, y, 8, P.ramp.O, "BACK chip")
      L.blit(img, outlined(G.back), x - 6, y - 5)
    else
      chip(img, x, y, 8, focus and GOLD or N, "chip " .. it, { gold = focus })
      if it == "more" then L.blit(img, outlined(G.more), x - 5, y - 3)
      else L.blit(img, ICON[it], x - 8, y - 8) end
    end
  end
  number(img, 27, 22, nil, true)
  save(img, "2_player")
end

-- 3. Commander damage 1/2: how much? -------------------------------------------------
local function victimCap(img, y)
  local sw, t = ICON.cmd_damage, text("P3", GREEN[4], GREEN[3])
  local w = sw.width + t.width
  L.blit(img, sw, 60 - w // 2, y)
  L.blit(img, t, 60 - w // 2 + sw.width, y + 3)
  reg("subject", 60 - w // 2, y, w, 16)
end

local function lineArrow(img, a, b, y, name)
  local ar = outlined(G.arrow)
  local w = a.width + ar.width + b.width + 2
  local x = 60 - w // 2
  L.blit(img, a, x, y); L.blit(img, ar, x + a.width + 1, y + 1); L.blit(img, b, x + a.width + ar.width + 2, y)
  reg(name, x, y, w, 10)
end

do
  local img = canvas()
  bg(img, RED, RED[2])
  victimCap(img, 10)
  number(img, 7, 32, RED, true)
  lineArrow(img, text("27", GREEN[4], GREEN[3]), text("20", RED[4], RED[3]), 74, "preview")
  button(img, "NEXT", GREEN[3], GREEN[2])
  save(img, "3_cmdr_amount")
end

-- 4. Commander damage 2/2: who dealt it? Seats name WHO; centre says HOW MUCH --------
local function whoHit(n, name)
  local img = canvas()
  bg(img, RED, RED[2])
  for i = 1, n do
    if i == 3 then seatAt(img, i, n, "P3", { flat = true })    -- the victim: flat = can't pick
    else seatAt(img, i, n, "P" .. i, { gold = i == 1, lift = i == 1 }) end
  end
  -- the answer, big, in the attacker's colour: changes as you turn
  putC(img, F.text(L, "P1", 2, RED[4], RED[3]), 60, 37, "attacker")
  lineArrow(img, text("12", P.CREAM), text("19/21", RED[4], RED[3]), 58, "running total")
  pill(img, 60, 77, 31, 13, RED[3], RED[2], "DEAL button")
  putC(img, text("DEAL"), 60, 73)
  save(img, name)
end
whoHit(4, "4_cmdr_source")
whoHit(8, "4b_cmdr_source_8p")

-- 5. Result: the attacker's seat bounced, the label line says what happened ---------
overview(4, { 34, 40, 20, 40 }, 3, "5_cmdr_done", { toast = 1 })

-- 6. Table menu: full ring, BACK at 6 o'clock, icon + label in the centre -------------
do
  local img = canvas()
  bg(img, P.ramp.B, 29)
  local items = { "d20", "coin", "experience", "day", "back", "rewind", "settings", "timer" }
  for i, it in ipairs(items) do
    local a = -math.pi / 2 + (i - 1) * 2 * math.pi / #items
    local sel = it == "rewind"
    local r = MENU_RING - (sel and 2 or 0)
    local x, y = math.floor(R + math.cos(a) * r + 0.5), math.floor(R + math.sin(a) * r + 0.5)
    if it == "back" then
      chip(img, x, y, 9, P.ramp.O, "BACK chip")
      L.blit(img, outlined(G.back), x - 6, y - 5)
    else
      chip(img, x, y, 9, sel and GOLD or N, "chip " .. it, { gold = sel })
      if it == "rewind" then L.blit(img, outlined(G.rewind), x - 7, y - 5)
      else L.blit(img, ICON[it], x - 8, y - 8) end
    end
  end
  putC(img, outlined(G.rewind, nil, 2), 60, 36, "big icon")
  putC(img, text("UNDO"), 60, 58, "label")
  putC(img, text("P3 -7", RED[4], RED[3]), 60, 70, "preview")
  save(img, "6_table_menu")
end

-- 7. Controls card ---------------------------------------------------------------------
do
  local img = canvas()
  bg(img, N, N[3])
  subject(img, "CONTROLS", GOLD)
  local rows = { { "TURN", "CHANGE" }, { "PRESS", "OK" }, { "HOLD", "MENU" }, { "HOLD+TURN", "X5" }, { "TAP", "BUTTONS" } }
  for i, r in ipairs(rows) do hint(img, r[1], r[2], 24 + (i - 1) * 13) end
  button(img, "GOT IT", 35, 34)
  save(img, "7_controls")
end

if #issues == 0 then print("layout: no issues")
else for _, s in ipairs(issues) do print("LAYOUT " .. s) end end
print("mockups ok")
