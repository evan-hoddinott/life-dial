-- 16x16 icons for counters, game status, tools and mana pips. Hand-drawn
-- interiors (<= 13x13) get the house outline + 1px drop shadow.
local L = dofile(app.params.root .. "/scripts/lib.lua")

local ICONS = {
  -- counters ------------------------------------------------------------
  { "life", {
    "..RRR...RRR..",
    ".RTTRR.RRRRr.",
    "RRTRRRRRRRRRr",
    "RRRRRRRRRRRRr",
    "RRRRRRRRRRRrr",
    ".RRRRRRRRRrr.",
    "..RRRRRRRrr..",
    "...RRRRRrr...",
    "....RRRrr....",
    ".....Rrr.....",
    "......r......" } },
  { "poison", {
    "......G......",
    ".....GGg.....",
    "....GHGGg....",
    "....GHGGg....",
    "...GHGGGGg...",
    "..GHGGGGGgg..",
    "..GHGoGoGgg..",
    "..GGGoGoGgg..",
    "..GGGGGGGgh..",
    "...GGoooggh..",
    "....ggggh....",
    ".....hhh....." } },
  { "cmd_damage", {
    "......w......",
    ".....wwl.....",
    "..w.wweel.w..",
    ".wl.weeel.wl.",
    "wel.weeel.wel",
    "wel.weeel.wel",
    "wel.l...l.wel",
    "wll...w...wll",
    "l...wweel...l",
    "..wweeeeeel..",
    "weeeeeeeeeeel",
    "weeeeeeeeeeel",
    "lllllllllllll" } },
  { "energy", {
    ".......YYY...",
    "......YYY....",
    ".....YJY.....",
    "....YJY......",
    "...YYYYYYY...",
    "......YYy....",
    ".....YYy.....",
    "....YYy......",
    "...YYy.......",
    "..Yy.........",
    ".y..........." } },
  { "experience", {
    "......P......",
    ".....PPP.....",
    ".....PPP.....",
    "PPPPPPPPPPPPp",
    ".PPPPPPPPPPp.",
    "..PPPPPPPPp..",
    "...PPPPPPp...",
    "...PPPPPpp...",
    "..PPPp.pPpp..",
    "..PPp...ppp..",
    ".Pp.......pp." } },
  { "rad", {
    "...YYYYYYY...",
    "..YoYYYYYoY..",
    ".YooYYYYYooY.",
    "YooooYYYooooY",
    "YoooooYoooooY",
    "YYYYYYoYYYYYY",
    "YYYYYoooYYYYY",
    "YYYYYYoYYYYYY",
    ".YYYYoooYYYY.",
    "..YYooooooY..",
    "...yoooooy...",
    "....yyyyy...." } },
  -- game status -----------------------------------------------------------
  { "monarch", {
    "Y.....Y.....Y",
    "YY...YJY...YY",
    "YYY.YYYYY.YYY",
    "YJYYYYYYYYYYY",
    "YYRYYYBYYYGYY",
    "YYYYYYYYYYYYY",
    "yyyyyyyyyyyyy",
    "jjjjjjjjjjjjj" } },
  { "initiative", {
    "......T......",
    ".....TRT.....",
    "....TRYRT....",
    "....RYJYR....",
    "....rRYRr....",
    ".....rRr.....",
    "....kmmmk....",
    ".....kmk.....",
    ".....kmk.....",
    ".....kmk.....",
    ".....kmk.....",
    "......k......" } },
  { "city_blessing", {
    "......wYY....",
    "....w.w.w....",
    "....wwwww....",
    "w.w.wwowe.w.w",
    "wwwwwwowwwwww",
    "wwwwwwwwwwwwe",
    "wwowwwwwwwowe",
    "wwwwwwwwwwwwe",
    "wwwwwooowwwwe",
    "wwwwwooowwwwe",
    "eeeeeoooeeeee" } },
  { "day", {
    "......y......",
    "..y...y...y..",
    "...y.....y...",
    ".....YYY.....",
    "....YJJYY....",
    "yy.YJYYYYY.yy",
    "...YYYYYYy...",
    "....YYYYy....",
    ".....yyy.....",
    "...y.....y...",
    "..y...y...y..",
    "......y......" } },
  { "night", {
    ".....bBDD....",
    "...bBBD......",
    "..bBBD.......",
    ".bBBD.....D..",
    ".bBB.........",
    "bBBB.........",
    "bBBB.........",
    "bBBBB......b.",
    ".bBBBB...bBb.",
    ".vbBBBBBBBB..",
    "..vvbbbbbb...",
    "....vvvv....." } },
  { "defeated", {
    "...wwwwwww...",
    "..wwwwwwwwwe.",
    ".wwwwwwwwwwwe",
    ".wwoowwwoowwe",
    ".wwoowwwoowwe",
    ".wwwwwowwwwee",
    "..wwwwowwwwe.",
    "...wwwwwwwe..",
    "...wewewewe..",
    "...e.e.e.e..." } },
  -- tools -------------------------------------------------------------------
  { "d20", {
    "......w......",
    "....wwwww....",
    "..wwwwmwwww..",
    "lwwwwmwmwwwwl",
    "lwwwwmwmwwwwl",
    "lwwwmwwwmwwwl",
    "lwwwmwwwmwwwl",
    "lwwmwwwwwmwwl",
    "lwwmwwwwwmwwl",
    "lwmmmmmmmmmwl",
    "..llmlllmll..",
    "....lllll...." } },
  { "d6", {
    ".wwwwwwwwwww.",
    "wwwwwwwwwwwwe",
    "wwrrwwwwwrrwe",
    "wwrrwwwwwrrwe",
    "wwwwwwwwwwwwe",
    "wwwwwrrwwwwwe",
    "wwwwwrrwwwwwe",
    "wwwwwwwwwwwwe",
    "wwrrwwwwwrrwe",
    "wwrrwwwwwrrwe",
    "wwwwwwwwwwwwe",
    ".eeeeeeeeeee." } },
  { "coin", {
    "....jjjjj....",
    "..jyYYYYYyj..",
    ".jYJJYYYYYyj.",
    ".yJYyyyyyYYj.",
    "jYJyYYYYYyYyj",
    "jYYyYYYYYyYyj",
    "jYYyYYYYYyYyj",
    "jYYyYYYYYyYyj",
    ".yYYyyyyyYyj.",
    ".jyYYYYYYyyj.",
    "..jjyyyyyjj..",
    "....jjjjj...." } },
  { "timer", {
    "kkkkkkkkkkkkk",
    ".mewwwwwwwem.",
    "..meYYYYYem..",
    "...meYYYem...",
    "....meYem....",
    ".....mYm.....",
    "....me.em....",
    "...me.Y.em...",
    "..meYYYYYem..",
    ".meYYYYYYYem.",
    "kkkkkkkkkkkkk" } },
  { "undo", {
    "...w.........",
    "..ww.........",
    ".wwwwwwwww...",
    "wwwwwwwwwwww.",
    ".wwwwwwwwwwww",
    "..ww......www",
    "...w.......ww",
    "...........ww",
    "..........www",
    ".....wwwwwww.",
    ".....wwwwww.." } },
  { "settings", {
    ".....lll.....",
    "..ll.lll.ll..",
    "..lllllllll..",
    "...lllllll...",
    ".llll...llll.",
    "llll.....llll",
    "llll.....llll",
    "llll.....mmmm",
    ".llll...mmmm.",
    "...lllmmmm...",
    "..lllmmmmmm..",
    "..ll.mmm.mm..",
    ".....mmm....." } },
  { "player", {
    ".....www.....",
    "....wwwwe....",
    "....wwwwe....",
    ".....eee.....",
    ".............",
    "...wwwwwwe...",
    "..wwwwwwwwe..",
    "..wwwwwwwwe..",
    "..eeeeeeeee.." } },
  { "history", {
    "...eeeeeee...",
    "..ewwwwwwwe..",
    ".ewwwwowwwwe.",
    "ewwwwwowwwwwe",
    "ewwwwwowwwwwe",
    "ewwwwwooooowe",
    "ewwwwwwwwwwwe",
    "ewwwwwwwwwwwe",
    ".ewwwwwwwwwe.",
    "..ewwwwwwwe..",
    "...eeeeeee..." } },
  -- added for multiplayer: more dice + audio toggles ------------------------
  { "d4", {
    "......w......", ".....wwl.....", ".....wwl.....", "....wwwll....", "....wwwll....",
    "...wwwwwll...", "...wwwwwll...", "..wwwwwwwll..", "..wwwwwwwll..", ".wwwwwwwwwll.",
    ".wwwwwwwwwll.", "wwwwwwwwwwwll", "mmmmmmmmmmmmm" } },
  { "d8", {
    "......w......", ".....wwl.....", "....wwwll....", "...wwwwlll...", "..wwwwwllll..",
    ".wwwwwwlllll.", "wwwwwwwllllll", ".mmmmmmkkkkk.", "..mmmmmkkkk..", "...mmmmkkk...",
    "....mmmkk....", ".....mmk.....", "......m......" } },
  { "d10", {
    "......w......", ".....www.....", "....wwwww....", "...wwwwwww...", "..wwwwwwwww..",
    ".wwwwwwwwwww.", "lwwwwwwwwwwwl", ".llwwwwwwwll.", "..mllwwwllm..", "...mmllllm...",
    "....mmmmm....", "......m......" } },
  { "d12", {
    "......w......", "....wwwww....", "..wwwwwwwww..", "wwwwwmmmwwwww", "wwwwmwwwmwwwl",
    "wwwmwwwwwmwwl", "lwwmwwwwwmwll", "lwwwmwwwmwwll", ".lwwwmmmwwll.", ".llwwwwwwwll.",
    "..lllwwwlll..", "....lllll...." } },
  { "music", {
    "....wwwwwwww.", "....wwwwwwww.", "....w......w.", "....w......w.", "....w......w.",
    "....w......w.", "....w......w.", "..www....www.", ".wwwww..wwwww", ".wwwww..wwwww",
    "..www....www." } },
  { "sound", {
    "......w......", ".....ww...w..", "....www....w.", "wwwwwww..w..w", "wwwwwww...w.w",
    "wwwwwww...w.w", "wwwwwww...w.w", "wwwwwww..w..w", "....www....w.", ".....ww...w..",
    "......w......" } },
  -- v2 navigation: BACK arrow, rewind (undo), MORE dots
  { "back", { "...w......", "..ww......", ".wwwwwwww.", "wwwwwwwwww", ".wwwwwwww.", "..ww......", "...w......" } },
  { "rewind", { "....w.....w..", "...ww....ww..", "..www...www..", ".wwww..wwww..", "..www...www..",
                "...ww....ww..", "....w.....w.." } },
  { "more", { "ww.ww.ww.", "ww.ww.ww." } },
}

-- Mana pips: shaded disc with a 7x7 symbol on top.
local PIPS = {
  { "pip_W", "J", "y", "j", { "...j...", ".j.j.j.", "..jjj..", "jjjjjjj", "..jjj..", ".j.j.j.", "...j..." } },
  { "pip_U", "B", "b", "v", { "...v...", "..vvv..", "..vvv..", ".vvvvv.", ".vvvvv.", ".vvvvv.", "..vvv.." } },
  { "pip_B", "l", "m", "s", { ".sssss.", "sssssss", "s.sss.s", "sssssss", ".ss.ss.", ".sssss.", ".s.s.s." } },
  { "pip_R", "R", "r", "q", { "...q...", "..qq...", ".qqq.q.", ".qqqqq.", "qqq.qqq", "qq...qq", ".qqqqq." } },
  { "pip_G", "G", "g", "h", { "..hhh..", ".hhhhh.", "hhhhhhh", ".hhhhh.", "..hhh..", "...h...", "..hhh.." } },
  { "pip_C", "e", "l", "k", { "...k...", "..kkk..", ".kk.kk.", "kk...kk", ".kk.kk.", "..kkk..", "...k..." } },
}

local function pip(fill, shade, ink, glyph)
  local rows = {}
  for y = 0, 12 do
    local row = {}
    for x = 0, 12 do
      local dx, dy = x - 6, y - 6
      local c = "."
      if dx * dx + dy * dy <= 42 then
        c = (dx + dy > 6) and shade or fill -- lower-right crescent shading
        local gx, gy = x - 3, y - 3
        if gx >= 0 and gx < 7 and gy >= 0 and gy < 7 and glyph[gy + 1]:sub(gx + 1, gx + 1) ~= "." then
          c = ink
        end
      end
      row[#row + 1] = c
    end
    rows[#rows + 1] = table.concat(row)
  end
  return rows
end
for _, p in ipairs(PIPS) do ICONS[#ICONS + 1] = { p[1], pip(p[2], p[3], p[4], p[5]) } end

local frames = {}
for _, ic in ipairs(ICONS) do
  frames[#frames + 1] = { name = ic[1], img = L.stamp(L.ascii(ic[2]), 16, 16) }
end
L.sheet("icons", frames, { columns = 8 })
print("icons ok: " .. #frames)
