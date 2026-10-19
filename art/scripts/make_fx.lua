-- Effect animations: damage burst (one-shot), heal sparkle (loop), coin flip.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local K = L.KEY

local function easeOut(p) return 1 - (1 - p) ^ 3 end

local function disc(img, cx, cy, r, c)
  for y = math.floor(cy - r), math.ceil(cy + r) do
    for x = math.floor(cx - r), math.ceil(cx + r) do
      if (x + 0.5 - cx) ^ 2 + (y + 0.5 - cy) ^ 2 <= r * r and x >= 0 and y >= 0
         and x < img.width and y < img.height then img:drawPixel(x, y, c) end
    end
  end
end

local function ring(img, cx, cy, r, th, c)
  for y = 0, img.height - 1 do
    for x = 0, img.width - 1 do
      local d = math.sqrt((x + 0.5 - cx) ^ 2 + (y + 0.5 - cy) ^ 2)
      if d <= r and d > r - th then img:drawPixel(x, y, c) end
    end
  end
end

-- Damage burst: flash, expanding shockwave, shards flying out and cooling.
local function burst()
  local N, frames = 7, {}
  local heat = { K.w, K.T, K.R, K.R, K.r, K.q, K.q }
  for k = 0, N - 1 do
    local p = easeOut(k / (N - 1))
    local img = L.image(32, 32)
    if k <= 4 then ring(img, 16, 16, 3 + 12 * p, k < 3 and 2 or 1, heat[k + 2]) end
    for i = 0, 9 do
      local a = i * L.TAU / 10 + ((i * 7) % 5) * 0.09
      local spd = 1.15 + ((i * 3) % 4) * 0.15 -- outrun the shockwave
      local d = 3 + 12 * p * spd
      local len = (k < 3) and 4 or ((k < 5) and 2 or 1) -- streaks shorten as they cool
      if k < N - 1 then
        for j = 0, len - 1 do
          local x = math.floor(16 + math.cos(a) * (d - j) + 0.5)
          local y = math.floor(16 + math.sin(a) * (d - j) + 0.5)
          if x >= 0 and x < 32 and y >= 0 and y < 32 then
            img:drawPixel(x, y, j == 0 and heat[k + 1] or heat[math.min(N, k + 2)])
          end
        end
      end
    end
    if k == 0 then disc(img, 16, 16, 5, K.w) elseif k == 1 then disc(img, 16, 16, 3, K.T) end
    frames[#frames + 1] = { img = L.outline(img), ms = 50 }
  end
  L.sheet("fx_damage", frames, { tags = { { "burst", 1, N } }, gif = true })
end

-- Heal sparkle: five staggered 4-point stars drifting up; seamless loop.
local function sparkle()
  local N, frames = 8, {}
  local stars = { { 8, 0 }, { 22, 3 }, { 14, 5 }, { 26, 6 }, { 5, 2 } } -- x, phase
  local shapes = { 0, 1, 2, 3, 2, 1, 0, -1 } -- arm length per age; -1 hidden
  for k = 0, N - 1 do
    local img = L.image(32, 32)
    for _, s in ipairs(stars) do
      local age = (k + s[2]) % N
      local arm = shapes[age + 1]
      if arm >= 0 then
        local x, y = s[1], 26 - age * 3
        for i = 1, arm do
          for _, d in ipairs({ { i, 0 }, { -i, 0 }, { 0, i }, { 0, -i } }) do
            img:drawPixel(x + d[1], y + d[2], i == arm and K.G or K.H)
          end
        end
        img:drawPixel(x, y, K.w)
      end
    end
    frames[#frames + 1] = { img = L.outline(img), ms = 80 }
  end
  L.sheet("fx_heal", frames, { tags = { { "loop", 1, N } }, gif = true })
end

-- Coin flip: one full turn (heads gold, tails silver), then the two results.
local function coin()
  local R, frames = 6.5, {}
  local function face(cosv)
    local img = L.image(13, 13)
    local w = math.max(0.6, math.abs(cosv) * R)
    local heads = cosv >= 0
    local hi, mid, lo = K.J, K.Y, K.y
    if not heads then hi, mid, lo = K.w, K.e, K.l end
    for y = 0, 12 do
      for x = 0, 12 do
        local u, v = (x + 0.5 - R) / w, (y + 0.5 - R) / R
        local d = u * u + v * v
        if d <= 1 then
          local c = mid
          if d > 0.82 then c = lo
          elseif d > 0.5 and d < 0.64 then c = lo -- inner rim
          elseif u < -0.15 and v < -0.15 and d < 0.5 then c = hi end
          img:drawPixel(x, y, c)
        end
      end
    end
    return L.stamp(img, 16, 16)
  end
  for k = 0, 11 do frames[#frames + 1] = { img = face(math.cos(k * L.TAU / 12)), ms = 45 } end
  frames[#frames + 1] = { img = face(1), ms = 1000 }
  frames[#frames + 1] = { img = face(-1), ms = 1000 }
  L.sheet("fx_coin", frames, { tags = { { "spin", 1, 12 }, { "heads", 13, 13 }, { "tails", 14, 14 } } })
end

-- Flames for big swings (Balatro sets huge scores on fire): an 80x30 band
-- that sits behind the number; seamless 8-frame loop, no outline.
local function fire()
  local W, H, N, frames = 80, 30, 8, {}
  for k = 0, N - 1 do
    local t = L.TAU * k / N
    local img = L.image(W, H)
    for x = 0, W - 1 do
      local edge = 1 - ((x + 0.5 - W / 2) / (W / 2)) ^ 2           -- taper at the ends
      local h = edge * (16 + 5 * math.sin(x * 0.37 + t) + 4 * math.sin(x * 0.93 - 2 * t)
                        + 3 * math.sin(x * 0.17 + 3 * t))
      for y = 0, H - 1 do
        local up = H - 1 - y                                        -- height above the base
        if up < h then
          local v = 1 - up / h                                      -- 1 at the base, 0 at the tip
          img:drawPixel(x, y, L.quant(v, { K.q, K.r, 34, 35, K.Y, K.J }, x, y, 0.8))
        end
      end
      -- embers drifting off the tips
      local ex = (x * 7 + k * 3) % 23
      local ey = math.floor(H - 1 - h - 2 - ((k * 3 + x) % 6))
      if ex == 0 and ey >= 0 then img:drawPixel(x, ey, 35) end
    end
    frames[#frames + 1] = { img = img, ms = 70 }
  end
  L.sheet("fx_fire", frames, { tags = { { "loop", 1, N } }, gif = true })
end

burst(); sparkle(); coin(); fire()
print("fx ok")
