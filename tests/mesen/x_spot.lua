-- X Search Spot. Needs an "overworld" ROM. Reads the overworld search spot from the ROM ($E139 x, $E13C y),
-- then for each side (east, west, south, north) puts the hero 10 tiles away and walks 4 steps toward it, so
-- the spot's column or row is drawn by the scroll. With T_RET=1 (Gwaelin home) the 2x2 "?" block ($4B) must
-- be on screen after each walk; with T_RET=0 it must not. Sides where every start is blocked are skipped,
-- and at least 1 side must have walked. With T_RET=1 each side also opens and closes the COMMAND window and
-- takes 1 step, and a "?" a window covered must be drawn again.
dofile(os.getenv("T_DIR") .. "/common.lua")
local RET = os.getenv("T_RET") == "1"
local WANT = RET and os.getenv("T_OFF") ~= "1"   -- T_OFF=1: X Search Spot off, so no "?" even with Gwaelin home
local sx, sy = nil, nil
local SIDES = { {"east", 1, 0, "left"}, {"west", -1, 0, "right"}, {"south", 0, 1, "up"}, {"north", 0, -1, "down"} }
local side, shift, start, moved, walked, seen = 1, 0, nil, 0, 0, 0
local hidden, covered, step_from, step_dir = false, 0, nil, 0
local STEP = { left = {"left", "up", "down", "right"}, right = {"right", "up", "down", "left"},
               up = {"up", "left", "right", "down"}, down = {"down", "left", "right", "up"} }
local SHIFTS = { 0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6 }   -- the spot stays on screen up to 6 off
local function block()
  for base = 0x2000, 0x2400, 0x400 do
    for r = 0, 28 do for c = 0, 30 do
      local i = base + r * 32 + c
      if nt(i) == 0x4b and nt(i + 1) == 0x4b and nt(i + 32) == 0x4b and nt(i + 33) == 0x4b then return true end
    end end
  end
  return false
end
local function clear() for i = 0x2000, 0x27bf do if nt(i) == 0x4b then emu.write(i, 0x5f, emu.memType.nesPpuMemory) end end end
local next_side
local function begin()
  local s = SIDES[side]
  local x, y
  while true do
    local off = SHIFTS[shift + 1]
    x, y = sx + 10 * s[2] + (s[3] ~= 0 and off or 0), sy + 10 * s[3] + (s[2] ~= 0 and off or 0)
    if x >= 1 and x <= 118 and y >= 1 and y <= 118 then break end   -- off the map: place() would clamp it and the
    shift = shift + 1                                               -- walk would never scroll the spot in
    if shift >= #SHIFTS then return next_side(nil) end
  end
  clear(); place(x, y); start = { x, y }; t0 = frame
end
function next_side(ok)
  if ok ~= nil then
    walked = walked + 1
    say(string.format("%s: walked, \"?\" %s", SIDES[side][1], ok and "shown" or "not shown"))
    if ok ~= WANT then shot("side_" .. SIDES[side][1]); finish(1, SIDES[side][1] .. ": \"?\" " .. (ok and "shown" or "missing")) end
  else
    say(SIDES[side][1] .. ": every start blocked, skipped")
  end
  side = side + 1; shift = 0
  if side > #SIDES then
    if walked == 0 then finish(1, "no side could walk") end
    finish(0, walked .. " sides checked" .. (WANT and ", " .. covered .. " redrawn after a window" or ""))
  end
  begin()
end
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then finish(1, "timeout in state " .. state) end
  if state ~= "ready" and state ~= "sides" then boot(pad, 1)
  elseif state == "ready" then
    sx, sy = rd(0xe139), rd(0xe13c)
    say(string.format("search spot %d,%d", sx, sy))
    if RET then wr(0xdf, rd(0xdf) | 2) end
    state = "sides"; begin()
  else
    wr(0xdb, 0xff); wr(0xcd, 255)                           -- repel; it only stops monsters weaker than the defense
    if rd(0x45) ~= 1 then   -- a step went into an entrance; place() cannot bring the hero back
      if walked > 0 then finish(0, walked .. " sides checked, then walked into map " .. rd(0x45)) end
      finish(1, "walked into map " .. rd(0x45) .. " before any side was checked")
    end
    local s = SIDES[side]
    local a = frame - t0
    local d = math.abs(rd(0x3a) - start[1]) + math.abs(rd(0x3b) - start[2])
    if a > 10 and d < 4 and a < 400 then pad[s[4]] = true end
    if d >= 4 and a > 10 then
      if frame - t0 > 0 and (moved == 0) then moved = frame end
      local m = frame - moved
      -- With Gwaelin home: open COMMAND (A), close it (B), take 1 step. A "?" a window covered must come back.
      if m == 40 and not (WANT and block()) then moved = 0; next_side(block()) end
      if WANT and m >= 40 and m < 43 then pad.a = true end
      if m == 100 then hidden = not block() end
      if m >= 110 and m < 113 then pad.b = true end
      -- 1 step closes the stats window: try toward the spot, then the other ways, until the hero moves
      if m == 130 then step_from, step_dir = rd(0x3a) * 256 + rd(0x3b), 0 end
      local stepped = false
      if m >= 140 and m < 400 and step_from then
        if rd(0x3a) * 256 + rd(0x3b) ~= step_from then step_from = nil; moved = frame - 330; stepped = true   -- check 30 frames on, before the stats window opens again
        elseif (m - 140) % 60 < 10 then pad[STEP[s[4]][(m - 140) // 60 + 1] or "up"] = true end
      end
      if m == 400 and step_from then finish(1, s[1] .. ": the hero could not take a step to close the stats window") end
      if m == 360 and not step_from and not stepped then
        if not block() then shot("menu_" .. s[1]); finish(1, s[1] .. ": \"?\" gone after the menu closed") end
        if hidden then covered = covered + 1; say(s[1] .. ": a window covered the \"?\" and it came back") end
        moved = 0; next_side(true)
      end
    elseif a >= 400 then
      moved = 0; shift = shift + 1
      if shift >= #SHIFTS then next_side(nil) else begin() end
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
