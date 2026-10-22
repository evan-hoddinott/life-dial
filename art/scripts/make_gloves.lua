-- The demo game's gloves (docs/DEMO_GAME.md §3 "The gloves"): Rayman-style floating cartoon
-- gloves, white, three fingers and a thumb, a rolled cuff and a dark outline, posed by a small
-- rig (palm, two-segment fingers, thumb) and rasterised from rounded shapes at card scale.
-- There's one size of art: when a glove reaches up to the Dial the page scales these pixels
-- up (a perspective change, not more detail).
--
-- The cuff is drawn in the R ramp; the page swaps it for the seat's ramp (firmware SEAT_RAMP
-- 0..3 = R, U, G, W).
--
-- Local frame: fingers point +x, the cuff is at -x, the thumb is on the -y side (a right hand
-- from the back). The page mirrors y for the left-hand seats and stands gestures upright.
--
-- Writes firmware/web/demo/gloves.{png,json} (one row per pose, with each frame's hotspot)
-- and sprites/gloves.aseprite (one tag per pose).
--   aseprite -b --script-param root="$PWD" --script scripts/make_gloves.lua
local L = dofile(app.params.root .. "/scripts/lib.lua")
local P = L.P
local CUFF = P.ramp.R
local K = 1 / 3                 -- art px per rig unit (the page's glove units)
local LIGHT = { -0.45, -0.89 }  -- from the top left, in art space
local rad = math.rad

-- ------------------------------------------------------------------ shapes (signed distance)
local function cap(px, py, ax, ay, bx, by, r)
  local pax, pay, bax, bay = px - ax, py - ay, bx - ax, by - ay
  local h = math.max(0, math.min(1, (pax * bax + pay * bay) / math.max(1e-6, bax * bax + bay * bay)))
  local dx, dy = pax - bax * h, pay - bay * h
  return math.sqrt(dx * dx + dy * dy) - r
end
local function ell(px, py, cx, cy, rx, ry)
  local x, y = (px - cx), (py - cy)
  local k0 = math.sqrt((x / rx) ^ 2 + (y / ry) ^ 2)
  local k1 = math.sqrt((x / (rx * rx)) ^ 2 + (y / (ry * ry)) ^ 2)
  if k1 < 1e-6 then return -math.min(rx, ry) end
  return k0 * (k0 - 1) / k1
end
local function box(px, py, cx, cy, hx, hy, rr)
  local qx, qy = math.abs(px - cx) - hx + rr, math.abs(py - cy) - hy + rr
  return math.sqrt(math.max(qx, 0) ^ 2 + math.max(qy, 0) ^ 2) + math.min(math.max(qx, qy), 0) - rr
end

-- ------------------------------------------------------------------ the rig
-- A pose is a table of numbers; build() turns it into shapes in hand space (wrist at 0, 0).
--   rot: the hand about the wrist (deg), the cuff stays put
--   palm = { x, rx, ry }, view = back | palm | side
--   f = three fingers (index, middle, ring) { a = angle, b = bend at the knuckle, l1, l2, curl }
--   t = thumb { a, b, l1, l2, over = drawn over the fingers }
local R = 4.6      -- finger radius: fat cartoon fingers
local ROWS = { -8.6, 0, 8.6 }

local function relaxed()
  return {
    rot = 0, view = "back", palm = { x = 12.5, rx = 13, ry = 14 },
    f = { { a = -9, b = 6, l1 = 11, l2 = 10, curl = 0 }, { a = 0, b = 6, l1 = 12, l2 = 10, curl = 0 },
          { a = 9, b = 6, l1 = 10.5, l2 = 9.5, curl = 0 } },
    t = { a = -60, b = 18, l1 = 9.5, l2 = 9, over = false },
  }
end
local function dir(deg) return math.cos(rad(deg)), math.sin(rad(deg)) end

-- Shapes: { sdf = fn(hx, hy), z, world = the cuff (not rotated with the hand) }; tips for hotspots
local function build(p)
  local S, tips = {}, {}
  local pm = p.palm
  S[#S + 1] = { z = 2, sdf = function(x, y) return ell(x, y, pm.x, 0, pm.rx, pm.ry) end }
  for i, f in ipairs(p.f) do
    local bx, by = pm.x + pm.rx * 0.55, ROWS[i] * pm.ry / 14
    if p.view == "side" then
      -- side view (thumbs up): the curled fingers are rolls across the front of the fist
      local x = pm.x - 7 + (i - 1) * 6.2
      S[#S + 1] = { z = 3, sdf = function(px, py) return cap(px, py, x, pm.ry * 0.05, x, pm.ry * 0.75, 3.6) end }
    else
      local curl = f.curl or 0
      local l1, l2 = f.l1 * (1 - 0.5 * curl), f.l2 * math.max(0, 1 - 1.4 * curl)
      local c1, s1 = dir(f.a)
      local jx, jy = bx + c1 * l1, by + s1 * l1
      local c2, s2 = dir(f.a + f.b)
      local tx, ty = jx + c2 * l2, jy + s2 * l2
      local r1, r2 = R + (f.fat or 0) * 0.5, R + 0.6 + (f.fat or 0)
      S[#S + 1] = { z = 3, sdf = function(px, py) return cap(px, py, bx, by, jx, jy, r1) end }
      if l2 > 0.5 then S[#S + 1] = { z = 3, sdf = function(px, py) return cap(px, py, jx, jy, tx, ty, r2) end } end
      tips[i] = { tx + c2 * r2, ty + s2 * r2 }
    end
  end
  local t = p.t
  local bx, by = pm.x - 3 + (t.dx or 0), -pm.ry * 0.62 + (t.dy or 0)
  local c1, s1 = dir(t.a)
  local jx, jy = bx + c1 * t.l1, by + s1 * t.l1
  local c2, s2 = dir(t.a + t.b)
  local tx, ty = jx + c2 * t.l2, jy + s2 * t.l2
  local z = t.over and 4 or 1
  S[#S + 1] = { z = z, sdf = function(px, py) return cap(px, py, bx, by, jx, jy, R + 0.4) end }
  S[#S + 1] = { z = z, sdf = function(px, py) return cap(px, py, jx, jy, tx, ty, R + 0.6) end }
  tips.thumb = { tx + c2 * (R + 0.6), ty + s2 * (R + 0.6) }
  -- the rolled cuff, flaring toward the wrist end
  S[#S + 1] = { cuff = true, z = 5, world = true, sdf = function(x, y)
    local flare = math.max(0, math.min(1, (-x - 1) / 11))
    return box(x, y, -6.5, 0, 7, 11.5 + 2.4 * flare, 5.5)
  end }
  return S, tips
end

-- ------------------------------------------------------------------ rasterising
-- Draw pose p into a w x h image with the wrist at (ox, oy).
local function render(p, w, h, ox, oy)
  local shapes = build(p)
  local cr, sr = math.cos(rad(-p.rot)), math.sin(rad(-p.rot))
  local function toHand(px, py, world)
    local x, y = (px - ox) / K, (py - oy) / K
    if world then return x, y end
    return x * cr - y * sr, x * sr + y * cr
  end
  local img = L.image(w, h)
  for y = 0, h - 1 do for x = 0, w - 1 do
    local px, py = x + 0.5, y + 0.5
    local best, bd
    for _, s in ipairs(shapes) do
      local hx, hy = toHand(px, py, s.world)
      local d = s.sdf(hx, hy)
      if d < 0 and (not best or s.z > best.z) then best, bd = s, d end
    end
    if best then
      -- shade from the shape's normal: light from the top left, in art space
      local e = 0.5
      local ax, ay = toHand(px - e, py, best.world)
      local bx, by = toHand(px + e, py, best.world)
      local cx, cy = toHand(px, py - e, best.world)
      local dx, dy = toHand(px, py + e, best.world)
      local nx, ny = best.sdf(bx, by) - best.sdf(ax, ay), best.sdf(dx, dy) - best.sdf(cx, cy)
      local nl = math.sqrt(nx * nx + ny * ny)
      if nl > 1e-6 then nx, ny = nx / nl, ny / nl end
      local lit = -(nx * LIGHT[1] + ny * LIGHT[2])  -- +1 facing the light
      local depth = -bd * K                        -- px from the edge
      local c
      if best.cuff then
        c = CUFF[3]
        if lit < -0.3 and depth < 2.6 then c = CUFF[2] end
        if lit > 0.45 and depth < 2.2 then c = CUFF[4] end
      else
        c = (lit < -0.25 and depth < 1.4) and P.PALE or P.CREAM
      end
      img:drawPixel(x, y, c)
    end
  end end
  L.outline(img, P.OUTLINE)
  for _, f in ipairs(p.after or {}) do f(img, ox, oy) end
  return img
end

-- ------------------------------------------------------------------ the pose set
local POSES, ORDER = {}, {}
-- name, frames, steps (24 fps steps each frame is shown), loop from (nil = one-shot), hot = what
-- the page anchors (index tip, middle tip, pinch, or ref: the idle index tip for the
-- gestures, so swapping poses doesn't jump)
local function pose(name, frames, opts)
  POSES[name] = { frames = frames, steps = opts.steps, loop = opts.loop, hot = opts.hot }
  ORDER[#ORDER + 1] = name
end
local function eachFrame(n, fn) local t = {} for k = 0, n - 1 do t[#t + 1] = fn(k, k / n) end return t end
local function wave(t, lag) return math.sin((t - (lag or 0)) * math.pi * 2) end

-- idle bounce: the palm breathes, the fingers follow two frames behind
pose("idle", eachFrame(6, function(k, t)
  local p = relaxed()
  p.palm.ry = 14 + 0.8 * wave(t)
  p.palm.rx = 13 - 0.6 * wave(t)
  p.rot = 2 * wave(t, 0.1)
  for i, f in ipairs(p.f) do f.b = 6 + 9 * wave(t, 2 / 6 + i * 0.05) end
  p.t.b = 14 + 6 * wave(t, 2 / 6)
  return p
end), { steps = 2, loop = 0, hot = "ref" })

-- point: middle and ring fold, the index shoots out and overshoots
local function pointing(ext)
  local p = relaxed()
  p.f[1].a, p.f[1].b, p.f[1].l1, p.f[1].l2 = -4, 0, 12 + ext, 11 + ext
  p.f[2].curl, p.f[3].curl = 1, 1
  p.f[2].a, p.f[3].a = 4, 12
  p.t.a, p.t.b, p.t.l1, p.t.l2, p.t.dx = -24, 22, 9, 7, 3
  return p
end
pose("point", {
  (function() local p = relaxed(); p.f[2].curl, p.f[3].curl = 0.5, 0.5; p.t.a = -20; p.f[1].a = -6; return p end)(),
  (function() local p = pointing(-1); p.f[2].curl, p.f[3].curl = 0.8, 0.8; p.t.a = 0; return p end)(),
  pointing(1.5), pointing(0),
}, { steps = 1, hot = "index" })

-- tap: the fingertip squashes onto the glass, then springs back
pose("tap", eachFrame(4, function(k)
  local p = pointing(0)
  local sq = ({ 0.4, 1, 0.6, -0.3 })[k + 1]
  p.f[1].l2 = 11 - 4 * sq
  p.f[1].l1 = 12 - 1.5 * sq
  p.f[1].fat = 1.4 * math.max(0, sq)
  p.f[1].b = -10 * sq
  p.palm.rx, p.palm.ry = 13 - sq, 14 + 0.8 * sq
  return p
end), { steps = 1, hot = "index" })

-- press: a flat hand, fingers together, pushing the bezel; squash, then a little rebound
local function flat(sq)
  local p = relaxed()
  for i, f in ipairs(p.f) do f.a, f.b, f.l1, f.l2 = (i - 2) * 3 * (1 + sq), 0, 12 - 2 * sq, 10 - 2.5 * sq end
  p.f[3].l1, p.f[3].l2 = 11 - 2 * sq, 9 - 2.5 * sq
  p.palm.rx, p.palm.ry = 13 - 1.6 * sq, 14 + 1.4 * sq
  p.t.a, p.t.b, p.t.l1 = -22, 6, 8
  return p
end
pose("press", { flat(0), flat(0.6), flat(1), flat(-0.25) }, { steps = 1, hot = "middle" })

-- hold: press in, then the fingers drum while it waits
pose("hold", eachFrame(6, function(k)
  if k < 2 then return flat(k == 0 and 0.6 or 1) end
  local p = flat(1)
  for i, f in ipairs(p.f) do f.b = 9 * wave((k - 2) / 4, i * 0.25) end
  p.rot = 1.5 * wave((k - 2) / 4)
  return p
end), { steps = 2, loop = 2, hot = "middle" })

-- grip-turn: thumb and index pinch the knurl; one frame per detent (grip0..3), the wrist rolls
pose("grip", eachFrame(4, function(k, t)
  local p = relaxed()
  local s, c = math.sin(t * math.pi * 2), math.cos(t * math.pi * 2)
  p.rot = 3 * s
  p.f[1].a, p.f[1].b, p.f[1].l1, p.f[1].l2 = -22, 52 + 4 * s, 11, 8
  p.f[2].curl, p.f[3].curl = 0.85 + 0.15 * c, 1 - 0.15 * c
  p.f[2].a, p.f[3].a = 8, 14
  p.t.a, p.t.b, p.t.l1, p.t.l2, p.t.dx, p.t.over = 22 + 3 * c, -12, 11, 9, 5, true
  return p
end), { steps = 1, hot = "pinch" })

-- thumbs up (side view of a fist; upright on the page): the thumb pops, overshoots, a sparkle
local function sparkle(x, y, big)
  return function(img, ox, oy)
    local G = P.ramp.W
    local cx, cy = math.floor(ox + x * K), math.floor(oy + y * K)
    img:drawPixel(cx, cy, P.CREAM)
    for _, d in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do img:drawPixel(cx + d[1], cy + d[2], big and P.CREAM or G[4]) end
    if big then for _, d in ipairs({ { 2, 0 }, { -2, 0 }, { 0, 2 }, { 0, -2 } }) do img:drawPixel(cx + d[1], cy + d[2], G[4]) end end
  end
end
local function fistSide(thumb)
  local p = relaxed()
  p.view = "side"
  p.palm = { x = 13, rx = 12, ry = 11.5 }
  p.t.a, p.t.b, p.t.over = -90 + 90 * thumb, -8 * thumb, true
  p.t.l1, p.t.l2, p.t.dx, p.t.dy = 7 + 2 * thumb, 2 + 7 * thumb, 9 - 2 * thumb, 3
  return p
end
pose("thumbs", {
  fistSide(0), fistSide(0.5),
  (function() local p = fistSide(1.15); p.palm.ry = 10.8; p.palm.rx = 12.6; return p end)(),
  fistSide(1),
  (function() local p = fistSide(1); p.after = { sparkle(40, -10, true) }; return p end)(),
  (function() local p = fistSide(1); p.after = { sparkle(42, -13, false), sparkle(30, -17, false) }; return p end)(),
}, { steps = 2, hot = "ref" })

-- fist shake (back of a fist, upright): it rattles side to side with little anger ticks
local function anger(x, y)
  return function(img, ox, oy)
    local O = P.ramp.O
    local cx, cy = ox + x * K, oy + y * K
    for _, a in ipairs({ -40, 0, 40 }) do
      local c, s = math.cos(rad(a)), math.sin(rad(a))
      for u = 2, 4.5, 0.5 do
        img:drawPixel(math.floor(cx + c * u * K * 1.2), math.floor(cy + s * u * K * 1.2), u < 3 and O[3] or O[4])
      end
    end
  end
end
pose("fist", eachFrame(6, function(k)
  local p = relaxed()
  for i, f in ipairs(p.f) do f.curl, f.a = 1, (i - 2) * 5 end
  p.t.a, p.t.b, p.t.l1, p.t.l2, p.t.over, p.t.dx, p.t.dy = 70, 18, 8, 7, true, 11, 0
  p.palm.rx = 12.5
  p.rot = ({ -12, 10, -9, 12, -10, 9 })[k + 1]
  p.after = { anger(35, k % 2 == 1 and -17 or 17) }
  return p
end), { steps = 1, loop = 0, hot = "ref" })

-- wave (palm toward us, upright): the hand rocks on the wrist and the fingers trail behind
pose("wave", eachFrame(6, function(k, t)
  local p = relaxed()
  p.view = "palm"
  p.rot = 18 * wave(t)
  for i, f in ipairs(p.f) do f.a, f.b = (i - 2) * 13, -14 * wave(t, 0.33 + i * 0.04) end
  p.t.a, p.t.b, p.t.l1 = -78, 12, 9
  return p
end), { steps = 2, loop = 0, hot = "ref" })

-- ------------------------------------------------------------------ hotspots + packing
local function rot(p, x, y)
  local c, s = math.cos(rad(p.rot)), math.sin(rad(p.rot))
  return x * c - y * s, x * s + y * c
end
local REF = (function()
  local p = POSES.idle.frames[1]
  local _, tips = build(p)
  return { rot(p, tips[1][1], tips[1][2]) }
end)()
local function hotspot(name, p)
  local _, tips = build(p)
  local kind = POSES[name].hot
  if kind == "index" then return { rot(p, tips[1][1], tips[1][2]) } end
  if kind == "middle" then return { rot(p, tips[2][1], tips[2][2]) } end
  if kind == "pinch" then
    local ax, ay = rot(p, tips[1][1], tips[1][2])
    local bx, by = rot(p, tips.thumb[1], tips.thumb[2])
    return { (ax + bx) / 2, (ay + by) / 2 }
  end
  return REF
end

-- Render into a roomy canvas, then crop every frame to the union of what's drawn.
local W, H = math.ceil(110 * K) + 4, math.ceil(100 * K) + 4
local OX, OY = math.floor(26 * K) + 2, math.floor(50 * K) + 2
local rows, x0, y0, x1, y1 = {}, 1e9, 1e9, -1, -1
for _, name in ipairs(ORDER) do
  local row = { name = name, frames = {} }
  for f, p in ipairs(POSES[name].frames) do
    local img = render(p, W, H, OX, OY)
    for y = 0, H - 1 do for x = 0, W - 1 do
      if img:getPixel(x, y) ~= 0 then x0, y0, x1, y1 = math.min(x0, x), math.min(y0, y), math.max(x1, x), math.max(y1, y) end
    end end
    local hx, hy = table.unpack(hotspot(name, p))
    row.frames[f] = { img = img, hot = { OX + hx * K, OY + hy * K } }
  end
  rows[#rows + 1] = row
end
local cw, ch = x1 - x0 + 1, y1 - y0 + 1

local cols = 0
for _, row in ipairs(rows) do cols = math.max(cols, #row.frames) end
local atlas = L.image(cols * cw, #rows * ch)
local json = {}
local function num(v) return (string.format("%.2f", v):gsub("0+$", ""):gsub("%.$", "")) end
for r, row in ipairs(rows) do
  local hots = {}
  for f, fr in ipairs(row.frames) do
    L.blit(atlas, fr.img, (f - 1) * cw - x0, (r - 1) * ch - y0)
    hots[f] = "[" .. num(fr.hot[1] - x0) .. "," .. num(fr.hot[2] - y0) .. "]"
  end
  local p = POSES[row.name]
  json[#json + 1] = string.format('  "%s": { "y": %d, "n": %d, "steps": %d, "loop": %s, "hot": [%s] }', row.name, (r - 1) * ch,
    #row.frames, p.steps, p.loop and tostring(p.loop) or "null", table.concat(hots, ","))
end

local function hexes(ramp)
  local o = {}
  for _, i in ipairs(ramp) do o[#o + 1] = '"#' .. P.hex[i] .. '"' end
  return "[" .. table.concat(o, ",") .. "]"
end
local seats = {}
for s = 1, 4 do seats[s] = hexes(P.ramp[P.SEATS[s]]) end
local OUT = app.params.root .. "/../firmware/web/demo/gloves"
atlas:saveAs{ filename = OUT .. ".png", palette = P.build() }
local fh = io.open(OUT .. ".json", "w")
fh:write("{\n")
fh:write('"_": "made by art/scripts/make_gloves.lua; one row per pose; hot = the hotspot in cell px",\n')
fh:write(string.format('"cell": { "w": %d, "h": %d, "scale": %d },\n', cw, ch, math.floor(1 / K + 0.5)))
fh:write('"cuff": ' .. hexes(CUFF) .. ',\n')
fh:write('"seats": [' .. table.concat(seats, ", ") .. '],\n')
fh:write('"poses": {\n' .. table.concat(json, ",\n") .. "\n}\n}\n")
fh:close()

-- The same frames as an .aseprite, one tag per pose, timed at 24 fps, for the editor.
local spr = P.newSprite(cw, ch)
spr.layers[1].name = "glove"
local n = 0
for _, row in ipairs(rows) do
  local first = n + 1
  for _, fr in ipairs(row.frames) do
    n = n + 1
    if n > 1 then spr:newEmptyFrame() end
    spr.frames[n].duration = POSES[row.name].steps / 24
    spr:newCel(spr.layers[1], n, fr.img, Point(-x0, -y0))
  end
  local tag = spr:newTag(first, n); tag.name = row.name
end
spr:saveAs(app.params.root .. "/sprites/gloves.aseprite")
spr:close()
print(string.format("gloves: %d poses, %d frames, %dx%d cells, atlas %dx%d", #rows, n, cw, ch, atlas.width, atlas.height))
