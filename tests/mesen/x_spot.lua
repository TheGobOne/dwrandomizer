-- X Search Spot. Needs an "overworld" ROM. Reads the overworld search spot from the ROM ($E139 x, $E13C y),
-- then for each side (east, west, south, north) puts the hero 10 tiles away and walks 4 steps toward it, so
-- the spot's column or row is drawn by the scroll. With T_RET=1 (Gwaelin home) the 2x2 "?" block ($4B) must
-- be on screen after each walk; with T_RET=0 it must not. Sides where every start is blocked are skipped,
-- and at least 1 side must have walked.
dofile(os.getenv("T_DIR") .. "/common.lua")
local RET = os.getenv("T_RET") == "1"
local sx, sy = nil, nil
local SIDES = { {"east", 1, 0, "left"}, {"west", -1, 0, "right"}, {"south", 0, 1, "up"}, {"north", 0, -1, "down"} }
local side, shift, start, moved, walked, seen = 1, 0, nil, 0, 0, 0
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
    if ok ~= RET then shot("side_" .. SIDES[side][1]); finish(1, SIDES[side][1] .. ": \"?\" " .. (ok and "shown" or "missing")) end
  else
    say(SIDES[side][1] .. ": every start blocked, skipped")
  end
  side = side + 1; shift = 0
  if side > #SIDES then
    if walked == 0 then finish(1, "no side could walk") end
    finish(0, walked .. " sides checked")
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
    wr(0xdb, 0xff)                                          -- repel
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
      if frame - moved == 40 then moved = 0; next_side(block()) end
    elseif a >= 400 then
      moved = 0; shift = shift + 1
      if shift >= #SHIFTS then next_side(nil) else begin() end
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
