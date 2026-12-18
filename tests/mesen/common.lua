-- shared boot for the scratch Mesen tests: new game to the throne room, then take the (8,8) stairs
-- Rules: call boot() and set the pad only from an emu.eventType.inputPolled callback (input set from endFrame is
-- never registered). Mesen keeps C:/ROMs/Mesen/Saves/<rom>.sav and loads it with the ROM, before this script runs,
-- so deleting the file is too late (and Mesen writes it back on exit). A 2nd run of the same ROM name would then
-- load the old quest, where the hero does not move. So the save RAM is zeroed here instead: no valid slot, a new game.
OUT = os.getenv("T_OUT")
do
  local SAVE = emu.memType.nesSaveRam
  local size = emu.getMemorySize(SAVE)
  for i = 0, size - 1 do emu.write(i, 0, SAVE) end
end
M = emu.memType.nesMemory
function rd(a) return emu.read(a, M) end
function wr(a, v) emu.write(a, v, M) end
LOG = io.open(OUT .. "/log.txt", "w")
function say(s) LOG:write(s .. "\n"); LOG:flush() end
function shot(name) local f = io.open(OUT .. "/" .. name .. ".png", "wb"); f:write(emu.takeScreenshot()); f:close() end
function finish(code, why) say((code == 0 and "PASS " or "FAIL ") .. why); LOG:close(); emu.stop(code) end
function place(x, y)
  wr(0x3a, x); wr(0x3b, y); wr(0x8e, x); wr(0x8f, y)
  wr(0x90, (x * 16) & 0xff); wr(0x91, (x * 16) >> 8); wr(0x92, (y * 16) & 0xff); wr(0x93, (y * 16) >> 8)
end
frame, inthrone, state, t0 = 0, 0, "boot", 0
-- returns the pad for the boot phase, and sets state to "ready" once the new map has settled
function boot(pad, want_map)
  if state == "boot" then
    if rd(0x45) == 5 then inthrone = inthrone + 1 else inthrone = 0 end
    if inthrone < 60 then
      if frame > 200 and frame % 120 < 4 then pad.start = true end
      if frame > 260 and frame % 60 == 30 then pad.a = true end
    elseif inthrone < 400 then
      if inthrone % 30 < 3 then pad.b = true end
    else
      state = "walk"; t0 = frame; say("throne room at frame " .. frame); shot("0_throne")
    end
  elseif state == "walk" then
    -- Stand on the (8,8) stairs and pick STAIRS from the menu (A, down, down, A), which works with or
    -- without Auto Stairs. Without fast text the king may still be talking, so B and retry every 200 frames.
    local c = (frame - t0) % 200
    if c == 1 then place(8, 8) end
    if c >= 20 and c < 23 then pad.a = true end
    if c >= 60 and c < 63 then pad.down = true end      -- menu presses 30+ frames apart, or 1 is lost
    if c >= 95 and c < 98 then pad.down = true end
    if c >= 130 and c < 133 then pad.a = true end
    if c >= 175 and c < 178 then pad.b = true end
    if rd(0x45) == want_map then state = "arrive"; t0 = frame end
    if frame - t0 > 3600 then finish(1, "never reached map " .. want_map .. " (map is " .. rd(0x45) .. ")") end
  elseif state == "arrive" then
    if frame - t0 == 120 then state = "ready"; t0 = frame; say("on map " .. rd(0x45) .. " at " .. rd(0x3a) .. "," .. rd(0x3b) .. " frame " .. frame) end
  end
  if frame > 20000 then finish(1, "timeout") end
end

-- Nametable tile (0x2000-0x27FF), and a scan for a run of tiles on 1 row. The 2 nametables sit side by side
-- and scroll as 1 64-tile-wide row that wraps, so a window can start on 1 and end on the other.
function nt(a) return emu.read(a, emu.memType.nesPpuMemory) end
function nt_has(tiles)
  for r = 0, 29 do
    for c = 0, 63 do
      local ok = true
      for i = 1, #tiles do
        local col = (c + i - 1) % 64
        if nt((col < 32 and 0x2000 or 0x2400) + r * 32 + col % 32) ~= tiles[i] then ok = false; break end
      end
      if ok then return true end
    end
  end
  return false
end
-- lowercase letters: tile 10 + n for a + n (the font's order in archipelago/dwr/client.py DW_FONT)
function low(s)
  local t = {}
  for ch in s:gmatch(".") do t[#t + 1] = 10 + ch:byte() - 97 end
  return t
end
-- DW text tiles: 0-9 digits, 0x24 + n for letter A + n, 0x5F space
function txt(s)
  local t = {}
  for ch in s:gmatch(".") do
    if ch:match("%d") then t[#t + 1] = tonumber(ch)
    elseif ch == " " then t[#t + 1] = 0x5f
    else t[#t + 1] = 0x24 + ch:byte() - 65 end
  end
  return t
end

-- Walk near Tantegel until an overworld battle starts (the same hops as battle.lua). Call from the
-- inputPolled callback once state is "ready" or "walking"; returns true from the frame the battle starts.
local HOPS = { {-3, 0}, {3, 0}, {0, -3}, {0, 3}, {-6, 2}, {6, -2}, {-2, -6}, {2, 6}, {-9, 0}, {9, 0},
  {0, -9}, {0, 9}, {-12, 5}, {12, -5}, {-5, -12}, {5, 12} }
local hop, home_x, home_y, spot_x, last_x, still = 0, nil, nil, 0, 0, 0
function seek_battle(pad)
  if state == "ready" then
    home_x, home_y = rd(0x3a), rd(0x3b); state = "walking"; t0 = frame - 300
  end
  if rd(0x6c4e) == 1 then return true end
  if rd(0x45) ~= 1 then shot("left_overworld"); finish(1, string.format("hop %d walked into map %d", hop, rd(0x45))) end
  local a = frame - t0
  if a >= 300 then
    hop = hop + 1
    if hop > #HOPS then finish(1, "no battle at any of " .. #HOPS .. " spots") end
    local x = math.max(1, math.min(118, home_x + HOPS[hop][1]))
    local y = math.max(1, math.min(118, home_y + HOPS[hop][2]))
    place(x, y); t0 = frame; spot_x, last_x, still = x, x, 0
  elseif a > 20 then
    local x = rd(0x3a)
    if x == last_x then still = still + 1 else still = 0; last_x = x end
    if still > 60 then t0 = frame - 300
    elseif x >= spot_x then pad.left = true else pad.right = true end
  end
  return false
end
