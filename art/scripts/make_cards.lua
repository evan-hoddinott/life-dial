-- Card faces for the demo game (docs/DEMO_GAME.md §3 "Cards"): one shared 16x22 mini-card
-- template per card in firmware/web/demo/cards.json, tokens included. Frame colour by card
-- (W cream, U blue, B violet, R red, G green, gold multicolour, grey artifact, tan land), the
-- cost as 1-px dots in the name bar (never the mana symbol graphics, per the Fan Content
-- Policy), a 12x8 icon of our own over a glow, and a text box that shows the mana a land or
-- rock makes, or a few lines of "text". The zoom card's art is the same icon at 24x16
-- (Scale2x, outlined, over a sunburst).
-- Writes export/card_art.{png,json} (atlas: faces on top, zoom art below) and
-- sprites/card_art.aseprite. build_all.sh copies the pair into firmware/web/demo/.
local L = dofile(app.params.root .. "/scripts/lib.lua")
local P = L.P
local K = L.KEY
-- extra keys for the icons: darkest steps, orange/tan, teal, pink
K.x, K.u, K.f, K.z = 9, 14, 19, 24
K.c, K.O, K.A, K.E = 33, 34, 35, 36
K.t, K.i, K.K, K.N = 39, 40, 44, 45

local CW, CH, AW, AH = 16, 22, 12, 8  -- face, icon
local ZW, ZH = AW * 2, AH * 2         -- zoom art

-- frame: dark bevel, body, light bevel, text box, ink (text lines)
local FRAME = {
  W = { 7, 8, 8, 28, 26 },
  U = { 15, 16, 17, 18, 16 },
  B = { 29, 30, 31, 7, 30 },
  R = { 10, 11, 12, 13, 11 },
  G = { 20, 21, 22, 23, 21 },
  M = { 25, 26, 27, 28, 26 },
  A = { 4, 5, 6, 7, 5 },
  L = { 32, 33, 34, 36, 34 },
}
local PIP = { W = 8, U = 17, B = 31, R = 12, G = 22, C = 6 }

-- Basic lands: one landscape, five palettes (1 sky, 2 sun/moon, 3 far hills, 4 near ground, 5 its light).
local LAND = {
  "111111111111",
  "111111112211",
  "111311112211",
  "113331111111",
  "133333311441",
  "333333344544",
  "443333445554",
  "455544455555",
}
local LAND_PAL = {
  G = { 20, 23, 21, 22, 23 }, U = { 15, 8, 16, 17, 18 }, B = { 1, 31, 29, 30, 31 },
  R = { 10, 27, 11, 12, 13 }, W = { 25, 8, 26, 27, 28 },
}

-- Each card: bg = the glow's ramp, art = 12x8 rows in lib.lua's keys ('.' shows the glow),
-- or draw(set) for the round ones; makes = the mana it adds, shown in the text box.
local CARDS = {
  ["All That Glitters"] = { bg = "W", art = {
    ".....w......",
    ".....J....Y.",
    "....JwJ.....",
    "..wJwwwJw...",
    "....JwJ.....",
    ".Y...J......",
    ".....w...Y..",
    "............" } },
  ["Anguished Unmaking"] = { bg = "B", art = {
    "...eww......",
    "..ewwwe.P...",
    ".ewwwwP...P.",
    ".ewwwP..P...",
    ".ewwwwP..P..",
    "..ewwwe.P...",
    "...eeP....P.",
    "............" } },
  ["Arcane Signet"] = { bg = "N", makes = "WUBRG", art = {
    "....jyyj....",
    "..jyyyyyyj..",
    ".jyJBBPRGyj.",
    ".yJJBPPRGGy.",
    ".jyJBPRRGyj.",
    "..jyyyyyyj..",
    "....jyyj....",
    "............" } },
  ["Ashnod's Altar"] = { bg = "R", makes = "CC", art = {
    ".....TR.....",
    "....RTRR....",
    "...RRYRRR...",
    ".eeeeeeeeee.",
    ".lmmmmmmmml.",
    "..lmm..mml..",
    "..lmm..mml..",
    "............" } },
  ["Assassin"] = { bg = "B", art = {
    "....kmmk....",
    "...kmmmmk...",
    "..kmssssmk..",
    "..kmRssRmk..",
    "..kmssssmk..",
    ".kmmmssmmmk.",
    "kmmmmmmmmmmk",
    "............" } },
  ["Bitterblossom"] = { bg = "B", art = {
    "....NKKN....",
    "...NKNNKN...",
    "..NKKNNKKN..",
    "...NKKKKN...",
    "....KgKK....",
    ".....g.gg...",
    "...gg.g.....",
    "............" } },
  ["Blood Artist"] = { bg = "B", art = {
    "..........mk",
    ".........mmk",
    "........mmk.",
    ".......eek..",
    "......RRe...",
    "..R..rRR....",
    "..r.rRr.....",
    "............" } },
  ["Boros Charm"] = { bg = "R", art = {
    "......YJ....",
    ".....YJ.....",
    "....YJ......",
    "...YJJJJY...",
    "......JY....",
    ".....JY.....",
    "....Y.......",
    "............" } },
  ["Brainstorm"] = { bg = "U", art = {
    "....ewwe....",
    "..eewwwwee..",
    ".ewwwwwwwwe.",
    ".leeeeeeeel.",
    "...Y..D..D..",
    "..YY.D..D...",
    "...Y........",
    "............" } },
  ["Command Tower"] = { bg = "U", makes = "WUBRG", art = {
    "......RYGB..",
    "......l.....",
    "...e.ee.e...",
    "...eeeeee...",
    "...eelsee...",
    "...eelsee...",
    "..leeeeeel..",
    "............" } },
  ["Counterspell"] = { bg = "U", draw = function(set)
    for y = 0, AH - 1 do for x = 0, AW - 1 do
      local dx, dy = x + 0.5 - 6, y + 0.5 - 3.6
      local d = math.sqrt(dx * dx + dy * dy)
      if (d >= 2.3 and d <= 3.5) or (d < 2.6 and math.abs(dx - dy) < 0.9) then
        set(x, y, (dx + dy > 2.5) and "D" or "w")
      end
    end end
  end },
  ["Cultivate"] = { bg = "G", art = {
    "..HG....GH..",
    "..GGG..GGG..",
    "...GGGgGG...",
    ".....gg.....",
    ".....g......",
    "..cEcccEc...",
    ".cccccccccc.",
    "............" } },
  ["Cyclonic Rift"] = { bg = "U", art = {
    ".DDBBBBBBDD.",
    "..BBbbbbBB..",
    "...DBBBBD...",
    "....BbbB....",
    ".P...DB...P.",
    "......B.....",
    ".....b......",
    "............" } },
  ["Drake"] = { bg = "U", art = {
    "D.........D.",
    "BD.......DB.",
    ".BBD.b.DBB..",
    "..BBbbbBB...",
    "....bbb.....",
    ".....b......",
    "......b.....",
    "............" } },
  ["Ethereal Armor"] = { bg = "W", art = {
    "....DDDD....",
    "...DwwwwD...",
    "..DwwwwwwD..",
    "..Dssssssd..",
    "..DwwwwwwD..",
    "..DwwDwwwD..",
    "...DDwwDD...",
    "............" } },
  ["Exotic Orchard"] = { bg = "G", makes = "WUBRG", art = {
    "...gGGGg....",
    "..gGRGGBg...",
    ".gGGGYGGGg..",
    ".gPGGGGwGg..",
    "..ggggcggg..",
    ".....c......",
    "....ccc.....",
    "............" } },
  ["Fact or Fiction"] = { bg = "U", art = {
    ".wwww..wwww.",
    "lwwww.lwwww.",
    "lwDDw.lwDDw.",
    "lwwww.lwwww.",
    "lwwww.lwwww.",
    "lllll.lllll.",
    "............",
    "............" } },
  ["Forest"] = { land = "G", makes = "G" },
  ["Godless Shrine"] = { bg = "B", makes = "WB", art = {
    ".....Y......",
    ".....w......",
    "....www.....",
    "...wwwww....",
    "..ww.P.ww...",
    "..wwPPPww...",
    "..wwPPPww...",
    "............" } },
  ["Island"] = { land = "U", makes = "U" },
  ["Jungle Shrine"] = { bg = "G", makes = "RGW", art = {
    ".....AA.....",
    "....EEEE....",
    "...AAAAAA...",
    "..EEEssEEE..",
    ".AAAAssAAAA.",
    "EEEEEEEEEEEE",
    "GgGGGGGGgGGG",
    "............" } },
  ["Kolaghan's Command"] = { bg = "B", art = {
    ".r.......r..",
    ".rr.....rr..",
    "..rRRRRRr...",
    "..RYRRRYR...",
    "..RRRRRRR...",
    "...RwRwR....",
    "....RRR.....",
    "............" } },
  ["Lightning Greaves"] = { bg = "N", art = {
    ".DD.........",
    "..DDD.eeel..",
    "...DDDeeel..",
    "....DDeeel..",
    "......eeel..",
    "......eeeeel",
    "......mmmmmm",
    "............" } },
  ["Mind Stone"] = { bg = "N", makes = "C", art = {
    "....mlll....",
    "...mlllll...",
    "..mlleBllm..",
    "..mlBDBlkm..",
    "..kmlBlmmk..",
    "...kmmmmk...",
    "....kkkk....",
    "............" } },
  ["Mortify"] = { bg = "B", art = {
    "....eeee....",
    "...ewwwwe...",
    "...ewwlwe...",
    "...elllle...",
    "...ewwlwe...",
    "...ewwlwe...",
    ".GGeeeeeeGG.",
    "............" } },
  ["Mountain"] = { land = "R", makes = "R" },
  ["Mystic Remora"] = { bg = "U", art = {
    "............",
    "....BBB.....",
    "B..BDDBB....",
    "BBBBBBBsB...",
    "BBBBBBBBBB..",
    "B..bBBBb....",
    "....bb......",
    "............" } },
  ["Nomad Outpost"] = { bg = "R", makes = "RWB", art = {
    ".....c......",
    "....cEc.....",
    "...cEEEc....",
    "..cEEsEEc...",
    ".cEEsssEEc..",
    "cEEEsssEEEc.",
    "............",
    "............" } },
  ["Opt"] = { bg = "U", art = {
    "...eeee.....",
    "..eDDDDe....",
    "..eDwDDe....",
    "..eDDDDe....",
    "...eeeel....",
    ".......ll...",
    "........ll..",
    "............" } },
  ["Orzhov Signet"] = { bg = "N", makes = "WB", art = {
    "....jyyj....",
    "..jywwPPyj..",
    ".jywwwPPPyj.",
    ".ywwwwPPPPy.",
    ".jywwwPPPyj.",
    "..jywwPPyj..",
    "....jyyj....",
    "............" } },
  ["Pitiless Plunderer"] = { bg = "B", art = {
    "...k....k...",
    "..kkkkkkkk..",
    ".kkkwwwwkkk.",
    "lkkkwsswkkkl",
    ".llllllllll.",
    "......YY....",
    ".....YJYy...",
    "............" } },
  ["Plains"] = { land = "W", makes = "W" },
  ["Ponder"] = { bg = "U", art = {
    "...wwwwww...",
    "..wwBBBwww..",
    "..wwwwwBww..",
    "..wwwBBwww..",
    "...wwwwww...",
    "..ww........",
    ".w..........",
    "............" } },
  ["Preordain"] = { bg = "U", art = {
    "....DDDD....",
    "...DwDBBB...",
    "...DDBBBb...",
    "...BBBBbb...",
    "....Bbbb....",
    "...jyyyyj...",
    "..jjjjjjjj..",
    "............" } },
  ["Queen Marchesa"] = { bg = "G", art = {
    "Y....Y....Y.",
    "YY..YYY..YY.",
    "YYYYYYYYYYY.",
    "YRYYYBYYYPY.",
    "YYYYYYYYYYY.",
    "yyyyyyyyyyy.",
    "............",
    "............" } },
  ["Rancor"] = { bg = "G", art = {
    "..w..w..w...",
    "..e..e..e...",
    ".GG.GG.GG...",
    ".GGGGGGGGG..",
    ".GHGGGGGGGg.",
    "..GGGGGGGg..",
    "...gggggg...",
    "............" } },
  ["Reassembling Skeleton"] = { bg = "B", art = {
    "...wwwww....",
    "..wwwwwww...",
    "..wsswssw...",
    "..wsswssw...",
    "..wwwswww...",
    "...wewew....",
    "...e.e.e....",
    "............" } },
  ["Rhystic Study"] = { bg = "U", art = {
    ".ewww.wwwe..",
    "ewlllwlllwe.",
    "ewwwwwwwwwe.",
    "ewllwwwllwe.",
    "ewwwwwwwwwe.",
    "evvvvvvvvve.",
    ".vvvv.vvvv..",
    "............" } },
  ["Sacred Foundry"] = { bg = "R", makes = "RW", art = {
    "..Y...T.....",
    "...T.Y......",
    "lllllllllk..",
    ".mmmmmmmmk..",
    "....mmmk....",
    "...mmmmmk...",
    "..kkkkkkkk..",
    "............" } },
  ["Sleight of Hand"] = { bg = "U", art = {
    ".....J......",
    "....JwJ.....",
    "...ssssss...",
    "...ssssss...",
    "...rrrrrr...",
    ".ssssssssss.",
    "............",
    "............" } },
  ["Sol Ring"] = { bg = "W", makes = "CC", art = {  -- our Sol, small: the ring seen from above, his face on the front band
    "..jyYYYYyj..",
    ".yYjoooojYy.",
    "yYJooooooJYy",
    "YJJJJJJJJJJY",
    "YYYsYYYYsYYY",
    "yYYsYYYYsYYy",
    ".yyYYssYYyy.",
    "...yyyyyy..." } },
  ["Swamp"] = { land = "B", makes = "B" },
  ["Swan Song"] = { bg = "U", art = {
    "..ww......Y.",
    ".Oww......YY",
    "...w......Y.",
    "...w..wwwYY.",
    "...wwwwwwww.",
    "....wwwwww..",
    "............",
    "............" } },
  ["Swords to Plowshares"] = { bg = "W", art = {
    ".....cc.....",
    "...yyyyyy...",
    ".....we.....",
    ".....we.....",
    ".....we.....",
    ".....we.....",
    "......w.....",
    "............" } },
  ["Talisman of Conviction"] = { bg = "N", makes = "RW", art = {
    "..l......l..",
    "...l....l...",
    "....l..l....",
    "....yYYy....",
    "...yRTRRy...",
    "...yRRRqy...",
    "....yqqy....",
    "............" } },
  ["Talrand, Sky Summoner"] = { bg = "U", art = {
    "......B.....",
    ".....BBD....",
    "....BBBB....",
    "....BYBBB...",
    "...BBBBBYB..",
    ".bbbbbbbbbb.",
    "............",
    "............" } },
  ["Teysa Karlov"] = { bg = "W", art = {
    ".....J......",
    ".YYYYYYYYY..",
    ".Y...Y...Y..",
    "Y.Y..Y..Y.Y.",
    "YYY..Y..YYY.",
    ".....Y......",
    "...yyyyy....",
    "............" } },
  ["Treasure"] = { bg = "O", makes = "WUBRG", art = {
    "............",
    "..cccccccc..",
    ".cOOOOOOOOc.",
    ".yyyyYYyyyy.",
    ".cOOOwOOOOc.",
    ".cOOOOOOOOc.",
    ".cccccccccc.",
    "............" } },
  ["Uril, the Miststalker"] = { bg = "R", art = {
    "w..........w",
    "ww........ww",
    ".ww.AAAA.ww.",
    "..wAAEEAAw..",
    "..AsAEEAsA..",
    "..AAEEEEAA..",
    "...AAssAA...",
    "............" } },
  ["Utter End"] = { bg = "B", art = {
    "..yyyyyyy...",
    "...wwwww....",
    "....www.....",
    ".....w......",
    "....w.w.....",
    "...w.www....",
    "..yyyyyyy...",
    "............" } },
  ["Viscera Seer"] = { bg = "B", art = {
    "............",
    "...wwwwww...",
    ".wwwrRRwww..",
    "wwwwRssRwww.",
    ".wwwrRRwww..",
    "...wwwwww...",
    "............",
    "............" } },
  ["Zulaport Cutthroat"] = { bg = "B", art = {
    ".........ew.",
    "........eww.",
    ".......eww..",
    "......eww...",
    "...y.eww....",
    "....yy......",
    "...kky...R..",
    "..kk.....r.." } },
}

-- ---------------------------------------------------------------- drawing
local function frameOf(c)
  if c.type:find("Land") then return "L" end
  if #c.colors > 1 then return "M" end
  if #c.colors == 1 then return c.colors[1] end
  return "A"
end

local function pips(cost)
  local out = {}
  for sym in (cost or ""):gmatch("{(%w+)}") do
    local n = tonumber(sym)
    if n then for _ = 1, n do out[#out + 1] = "C" end else out[#out + 1] = sym end
  end
  return out
end

-- The card's icon on its own (transparent background), 12x8.
local function icon(name, def)
  local img = L.image(AW, AH)
  local function set(x, y, k)
    local c = K[k] or error(name .. ": bad key '" .. k .. "'")
    if c ~= 0 then img:drawPixel(x, y, c) end
  end
  if def.land then
    local pal = LAND_PAL[def.land]
    for y, row in ipairs(LAND) do for x = 1, AW do img:drawPixel(x - 1, y - 1, pal[tonumber(row:sub(x, x))]) end end
  elseif def.draw then
    def.draw(set)
  else
    if #def.art ~= AH then error(name .. ": " .. #def.art .. " rows") end
    for y, row in ipairs(def.art) do
      if #row ~= AW then error(name .. ": row " .. y .. " is " .. #row .. " wide") end
      for x = 1, AW do set(x - 1, y - 1, row:sub(x, x)) end
    end
  end
  return img
end

-- Glow behind an icon: the ramp's dark steps, brighter toward the middle (dithered).
local function glow(w, h, ramp, sun)
  local img = L.image(w, h)
  for y = 0, h - 1 do for x = 0, w - 1 do
    local dx, dy = (x + 0.5 - w / 2) / (w / 2), (y + 0.5 - h / 2) / (h / 2)
    local v = 1 - math.sqrt(dx * dx + dy * dy) * 0.75
    if sun then  -- sunburst rays, like Sol's card
      local ray = math.floor((math.atan(dy, dx) + math.pi) / (2 * math.pi) * 16) % 2 == 0
      v = v + (ray and 0.18 or -0.08)
    end
    img:drawPixel(x, y, L.quant(math.max(0, math.min(1, v)), sun and { ramp[1], ramp[2], ramp[3] } or { ramp[1], ramp[2] }, x, y, sun and 0.55 or 0.45))
  end end
  return img
end

-- Scale2x (EPX): doubles the icon and rounds its diagonals.
local function scale2x(src)
  local w, h = src.width, src.height
  local out = L.image(w * 2, h * 2)
  local function at(x, y) if x < 0 or y < 0 or x >= w or y >= h then return 0 end return src:getPixel(x, y) end
  for y = 0, h - 1 do for x = 0, w - 1 do
    local p, a, b, c, d = at(x, y), at(x, y - 1), at(x + 1, y), at(x - 1, y), at(x, y + 1)
    local e0 = (c == a and c ~= d and a ~= b) and a or p
    local e1 = (a == b and a ~= c and b ~= d) and b or p
    local e2 = (d == c and d ~= b and c ~= a) and c or p
    local e3 = (b == d and b ~= a and d ~= c) and d or p
    out:drawPixel(2 * x, 2 * y, e0); out:drawPixel(2 * x + 1, 2 * y, e1)
    out:drawPixel(2 * x, 2 * y + 1, e2); out:drawPixel(2 * x + 1, 2 * y + 1, e3)
  end end
  return out
end

local function bgRamp(name, def, frame)
  if def.land then return nil end
  local k = def.bg or (frame == "A" and "N") or (frame == "M" and "W") or (frame == "L" and "O") or frame
  return P.ramp[k] or error(name .. ": no ramp " .. k)
end

-- The 12x8 art box: the icon over its glow, with the house drop shadow.
local function artBox(name, def, frame)
  local ic = icon(name, def)
  if def.land then return ic end
  local out = glow(AW, AH, bgRamp(name, def, frame))
  L.blit(out, L.shadow(ic:clone(), 1), 0, 0)
  return out
end

-- The zoom card's art: the icon at 2x, outlined, over a sunburst.
local function zoomArt(name, def, frame)
  local big = scale2x(icon(name, def))
  if def.land then return big end
  local out = glow(ZW, ZH, bgRamp(name, def, frame), true)
  local ic = L.image(ZW, ZH)
  L.blit(ic, big, 0, 0)
  L.blit(out, L.shadow(L.outline(ic), 1), 0, 0)
  return out
end

local function hash(s) local h = 7 for i = 1, #s do h = (h * 31 + s:byte(i)) % 1000003 end return h end

local function face(name, c, def)
  local frame = frameOf(c)
  local f = FRAME[frame]
  local img = L.image(CW, CH)
  local r = c.token and 2 or 1  -- tokens get rounder corners
  for y = 0, CH - 1 do for x = 0, CW - 1 do
    local ex, ey = math.min(x, CW - 1 - x), math.min(y, CH - 1 - y)
    local cut = ex + ey < r
    if not cut then
      local col
      if ex == 0 or ey == 0 or ex + ey == r then col = P.OUTLINE
      elseif x == 1 or y == 1 then col = f[3]
      elseif x == CW - 2 or y == CH - 2 then col = f[1]
      else col = f[2] end
      img:drawPixel(x, y, col)
    end
  end end
  for y = 2, 4 do for x = 2, 13 do img:drawPixel(x, y, P.SHADOW) end end  -- name bar
  local ps = pips(c.cost)
  if #ps > 6 then error(name .. ": too many pips") end
  for k, p in ipairs(ps) do img:drawPixel(12 - 2 * (#ps - k), 3, PIP[p] or error(name .. ": pip " .. p)) end
  L.blit(img, artBox(name, def, frame), 2, 5)
  for x = 2, 13 do img:drawPixel(x, 13, f[1]) end  -- the art box's lower lip
  for y = 14, 19 do for x = 2, 13 do  -- text box
    local corner = (x == 2 or x == 13) and (y == 14 or y == 19)
    img:drawPixel(x, y, corner and f[2] or f[4])
  end end
  if def.makes then  -- the mana it adds: 2x2 dots, or 1x3 for "any colour"
    local n = #def.makes
    local dw, gap = n > 3 and 1 or 2, 1
    local x0 = 8 - (n * dw + (n - 1) * gap) // 2
    for k = 1, n do
      local col = PIP[def.makes:sub(k, k)]
      for dy = 0, (n > 3 and 2 or 1) do for dx = 0, dw - 1 do
        img:drawPixel(x0 + (k - 1) * (dw + gap) + dx, 16 + dy, col)
      end end
    end
  else  -- a few lines of text, as many as the Oracle text is long
    local n = #c.oracle > 60 and 2 or 1
    local h = hash(name)
    for k = 1, n do
      local len = (k == n and n > 1) and 3 + (h >> k) % 5 or 8 + (h >> k) % 3
      for x = 3, math.min(12, 3 + len - 1) do img:drawPixel(x, 13 + 2 * k, f[5]) end
    end
  end
  return img, frame
end

-- The back: a Balatro-ish deck back, diamonds on violet with a gold ring in the middle.
local function back()
  local img = L.image(CW, CH)
  for y = 0, CH - 1 do for x = 0, CW - 1 do
    local ex, ey = math.min(x, CW - 1 - x), math.min(y, CH - 1 - y)
    if ex + ey >= 1 then
      local col
      if ex == 0 or ey == 0 or ex + ey == 1 then col = P.OUTLINE
      elseif ex == 1 or ey == 1 then col = 34
      else col = ((x + y) % 4 == 0 or (x - y) % 4 == 0) and 29 or P.DARK end
      img:drawPixel(x, y, col)
    end
  end end
  for y = 0, CH - 1 do for x = 0, CW - 1 do
    local d = math.sqrt((x + 0.5 - 8) ^ 2 + ((y + 0.5 - 11) * 1.3) ^ 2)
    if d >= 2.2 and d < 3.6 then img:drawPixel(x, y, y < 11 and 27 or 26)
    elseif d >= 3.6 and d < 4.4 then img:drawPixel(x, y, P.OUTLINE) end
  end end
  return img
end

-- ---------------------------------------------------------------- atlas
local f = io.open(L.ROOT .. "/../firmware/web/demo/cards.json", "r")
local data = json.decode(f:read("a")).cards
f:close()
local names = {}
for name in pairs(data) do names[#names + 1] = name end
table.sort(names)
for name in pairs(CARDS) do if not data[name] then error("not in cards.json: " .. name) end end

local COLS = 8
local nFaces = #names + 1  -- + the back
local faceRows = (nFaces + COLS - 1) // COLS
local zoomRows = (#names + COLS - 1) // COLS
local AWD = math.max(COLS * CW, COLS * ZW)
local AHT = faceRows * CH + zoomRows * ZH
local atlas = L.image(AWD, AHT)
local zy0 = faceRows * CH
local entries = {}
for i, name in ipairs(names) do
  local def = CARDS[name] or error("no art for " .. name)
  local img, frame = face(name, data[name], def)
  local fx, fy = ((i - 1) % COLS) * CW, ((i - 1) // COLS) * CH
  local zx, zy = ((i - 1) % COLS) * ZW, zy0 + ((i - 1) // COLS) * ZH
  L.blit(atlas, img, fx, fy)
  L.blit(atlas, zoomArt(name, def, frame), zx, zy)
  entries[#entries + 1] = string.format('  "%s": { "face": [%d, %d], "art": [%d, %d] }', name:gsub('["\\]', '\\%0'), fx, fy, zx, zy)
end
local bx, by = (#names % COLS) * CW, (#names // COLS) * CH
L.blit(atlas, back(), bx, by)

local spr = P.newSprite(AWD, AHT)
spr.layers[1].name = "cards"
spr:newCel(spr.layers[1], 1, atlas)
spr:saveAs(L.ROOT .. "/sprites/card_art.aseprite")
spr:saveCopyAs(L.ROOT .. "/export/card_art.png")
-- a 5x board for reviewing the art
local SC = 5
local board = L.image(AWD * SC, AHT * SC)
for y = 0, AHT - 1 do for x = 0, AWD - 1 do
  local c = atlas:getPixel(x, y)
  if c ~= 0 then for sy = 0, SC - 1 do for sx = 0, SC - 1 do board:drawPixel(x * SC + sx, y * SC + sy, c) end end end
end end
spr:resize(AWD * SC, AHT * SC)
spr.cels[1].image = board
spr:saveCopyAs(L.ROOT .. "/export/card_art_board.png")
spr:close()

local out = io.open(L.ROOT .. "/export/card_art.json", "w")
out:write(string.format('{\n "_note": "Made by art/scripts/make_cards.lua; do not edit by hand.",\n "size": [%d, %d],\n "face": [%d, %d],\n "art": [%d, %d],\n "back": [%d, %d],\n "cards": {\n',
  AWD, AHT, CW, CH, ZW, ZH, bx, by))
out:write(table.concat(entries, ",\n"))
out:write("\n }\n}\n")
out:close()
print(string.format("cards ok: %d faces, atlas %dx%d", #names, AWD, AHT))
