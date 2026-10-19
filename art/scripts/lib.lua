-- Shared helpers for the sprite generators: ASCII-to-image keys, the house
-- outline + drop-shadow style, the swirl field, and sheet export.
local ROOT = app.params.root
local P = dofile(ROOT .. "/scripts/palette.lua")
local L = { P = P, ROOT = ROOT, TAU = math.pi * 2 }

-- One char per pixel. Lower/upper case pick dark/light steps of a hue.
L.KEY = {
  ["."] = 0, s = 1, o = 2, d = 3, k = 4, m = 5, l = 6, e = 7, w = 8,
  q = 10, r = 11, R = 12, T = 13,          -- red
  v = 15, b = 16, B = 17, D = 18,          -- blue
  h = 20, g = 21, G = 22, H = 23,          -- green
  j = 25, y = 26, Y = 27, J = 28,          -- gold
  n = 29, p = 30, P = 31,                  -- violet
}

L.BAYER = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } }
function L.dither(x, y) return (L.BAYER[y % 4 + 1][x % 4 + 1] + 0.5) / 16 - 0.5 end

function L.image(w, h) return Image(w, h, ColorMode.INDEXED) end

function L.ascii(rows, scale)
  scale = scale or 1
  local img = L.image(#rows[1] * scale, #rows * scale)
  for y, row in ipairs(rows) do
    for x = 1, #row do
      local c = L.KEY[row:sub(x, x)] or error("bad key '" .. row:sub(x, x) .. "'")
      if c ~= 0 then
        for sy = 0, scale - 1 do
          for sx = 0, scale - 1 do img:drawPixel((x - 1) * scale + sx, (y - 1) * scale + sy, c) end
        end
      end
    end
  end
  return img
end

-- Copy non-transparent pixels of src onto dst at (ox, oy).
function L.blit(dst, src, ox, oy)
  for y = 0, src.height - 1 do
    for x = 0, src.width - 1 do
      local c = src:getPixel(x, y)
      local dx, dy = ox + x, oy + y
      if c ~= 0 and dx >= 0 and dy >= 0 and dx < dst.width and dy < dst.height then
        dst:drawPixel(dx, dy, c)
      end
    end
  end
end

-- 1px outline (8-neighbourhood) around every opaque pixel, in place.
function L.outline(img, color)
  color = color or P.OUTLINE
  local add = {}
  for y = 0, img.height - 1 do
    for x = 0, img.width - 1 do
      if img:getPixel(x, y) == 0 then
        for dy = -1, 1 do
          for dx = -1, 1 do
            local nx, ny = x + dx, y + dy
            if nx >= 0 and ny >= 0 and nx < img.width and ny < img.height
               and img:getPixel(nx, ny) ~= 0 then
              add[#add + 1] = { x, y }
              goto next
            end
          end
        end
      end
      ::next::
    end
  end
  for _, p in ipairs(add) do img:drawPixel(p[1], p[2], color) end
  return img
end

-- Drop shadow: silhouette pushed down dy pixels under the art, in place.
function L.shadow(img, dy, color)
  dy, color = dy or 1, color or P.SHADOW
  local sil = {}
  for y = 0, img.height - 1 do
    for x = 0, img.width - 1 do
      if img:getPixel(x, y) ~= 0 then sil[#sil + 1] = { x, y + dy } end
    end
  end
  for _, p in ipairs(sil) do
    if p[2] < img.height and img:getPixel(p[1], p[2]) == 0 then img:drawPixel(p[1], p[2], color) end
  end
  return img
end

-- House style: art centered in a w x h cell, outlined, shadowed.
function L.stamp(art, w, h, dy)
  local img = L.image(w, h)
  L.blit(img, art, (w - art.width) // 2, (h - (dy or 1) - art.height) // 2)
  return L.shadow(L.outline(img), dy)
end

-- Animated swirl field in [0,1]; integer angular multiples and t as a pure
-- phase keep both the angular seam and the frame loop seamless.
function L.field(u, v, t)
  local r = math.sqrt(u * u + v * v)
  local a = math.atan(v, u)
  local warp = 0.9 * math.sin(4.0 * r + a + t) + 0.5 * math.sin(2 * a - 6.0 * r + t)
  local arms = math.sin(3 * a + 6.5 * r - t + warp)
  local blob = math.sin(a - 3.0 * r + t + 0.6 * arms)
  return (arms * 0.7 + blob * 0.3 + 1) / 2
end

-- Quantize v in [0,1] onto a list of palette indices with ordered dither.
function L.quant(v, steps, x, y, amt)
  local lvl = math.floor(v * (#steps - 1) + L.dither(x, y) * (amt or 0.9) + 0.5)
  return steps[math.max(0, math.min(#steps - 1, lvl)) + 1]
end

-- Build a sprite from { {name=, img=, ms=}, ... } (one frame each), tag each
-- frame or the given ranges, save .aseprite and export a strip + JSON.
function L.sheet(name, frames, opts)
  opts = opts or {}
  local w, h = frames[1].img.width, frames[1].img.height
  local spr = P.newSprite(w, h)
  spr.layers[1].name = opts.layer or name
  for i, f in ipairs(frames) do
    if i > 1 then spr:newEmptyFrame() end
    spr.frames[i].duration = (f.ms or 100) / 1000
    spr:newCel(spr.layers[1], i, f.img)
  end
  for _, t in ipairs(opts.tags or {}) do
    local tag = spr:newTag(t[2], t[3]); tag.name = t[1]
  end
  if not opts.tags then
    for i, f in ipairs(frames) do
      if f.name then local tag = spr:newTag(i, i); tag.name = f.name end
    end
  end
  spr:saveAs(ROOT .. "/sprites/" .. name .. ".aseprite")
  app.command.ExportSpriteSheet{
    ui = false, type = opts.columns and SpriteSheetType.ROWS or SpriteSheetType.HORIZONTAL,
    columns = opts.columns or 0,
    textureFilename = ROOT .. "/export/" .. name .. ".png",
    dataFilename = ROOT .. "/export/" .. name .. ".json",
    dataFormat = SpriteSheetDataFormat.JSON_ARRAY, listTags = true,
  }
  if opts.gif then spr:saveCopyAs(ROOT .. "/export/" .. name .. ".gif") end
  spr:close()
end

return L
