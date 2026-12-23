-- Townspeople after a Treasure Guards fight, for Mesen 2 (--testrunner). Needs a ROM built with Treasure Guards on
-- (no make_test_rom.py: the throne room stairs lead to Tantegel, map 4, which has walking NPCs).
-- Puts a Slime guard on the 4 tiles around the hero (the last 4 entries of the guard table at $CD7A), steps onto one
-- while an NPC is between 2 tiles, wins the fight, and checks for 600 frames that no NPC stands still off its tile.
-- An NPC is 3 bytes from $51: x, moving bit 7 + direction + y, pixel offsets (x high nibble, y low nibble).
-- The map redraw after the fight ($EE8D) is reached with $4F & 15 at 1, the frame on which NPCs start a step.
-- T_VANILLA=start or end puts the vanilla code back at $E576 or $EE8D: the run must then find an NPC out of step.
dofile(os.getenv("T_DIR") .. "/common.lua")
local VANILLA = os.getenv("T_VANILLA")
local PRG = emu.memType.nesPrgRom
local FIXED = emu.getMemorySize(PRG) - 0x4000 - 0xc000
local function rom(a, v) emu.write(FIXED + a, v, PRG) end
if rd(0xe576) == 0xa5 then finish(2, "no hook at $E576: build the ROM with Treasure Guards on") end
if VANILLA == "start" then for i, v in ipairs({ 0xa5, 0x8d, 0x09, 0x80, 0x85, 0x8d }) do rom(0xe575 + i, v) end end
if VANILLA == "end" then rom(0xee8e, 0xda); rom(0xee8f, 0xb6) end
emu.addMemoryCallback(function() wr(0x4f, 0xd1) end, emu.callbackType.exec, 0xee8d)

say(rd(0xe576) == 0x00 and "hook: bank 7 far call" or rd(0xe576) == 0x20 and "hook: fixed bank" or "vanilla code at $E576")
local moving_at_fight, fights, back_at, off, drawn = 0, 0, nil, 0, false
local function moving()
  local n = 0
  for i = 0, 19 do if rd(0x52 + 3 * i) & 0x80 ~= 0 then n = n + 1 end end
  return n
end
emu.addMemoryCallback(function() moving_at_fight = moving(); fights = fights + 1 end, emu.callbackType.exec, 0xe576)

local DIRS = { { "left", -1, 0 }, { "right", 1, 0 }, { "up", 0, -1 }, { "down", 0, 1 } }
local function guards(x, y)
  for i, d in ipairs(DIRS) do
    local e = 3 + i
    rom(0xcd7a + e, 4); rom(0xcd82 + e, x + d[2]); rom(0xcd8a + e, y + d[3]); rom(0xcd9a + e, 0)
  end
end

local function body()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then finish(1, "timeout in state " .. state) end
  if state ~= "ready" and state ~= "walking" and state ~= "fight" and state ~= "back" then boot(pad, 4)
  elseif state == "ready" then
    guards(rd(0x3a), rd(0x3b)); state = "walking"; t0 = frame
  elseif state == "walking" then
    if rd(0x6c4e) == 1 then
      state = "fight"; t0 = frame; drawn = false
    else
      pad[DIRS[((frame - t0) // 60) % 4 + 1][1]] = true
      if frame - t0 > 2400 then finish(1, "never stepped onto a guard") end
    end
  elseif state == "fight" then
    wr(0xc5, 15)                                   -- HP, so the hero wins
    if nt_has(txt("FIGHT")) then drawn = true end
    if frame - t0 > 120 and frame % 40 < 3 then pad.a = true end
    if rd(0x6c4e) ~= 1 then
      if not drawn then finish(1, "the fight ended with no FIGHT command drawn") end
      state = "back"; back_at = frame
      say(string.format("fight %d, %d NPCs between tiles", fights, moving_at_fight))
    end
    if frame - t0 > 6000 then shot("stuck"); finish(1, "the fight never ended") end
  elseif state == "back" then
    local a = frame - back_at
    if a < 240 then if a % 30 < 3 then pad.b = true end
    elseif moving_at_fight == 0 then                 -- nothing was tested: a new guard and another fight
      if fights >= 4 then finish(1, "no NPC was between tiles in 4 fights") end
      wr(0xe4, 0); guards(rd(0x3a), rd(0x3b)); state = "walking"; t0 = frame
    elseif rd(0x45) ~= 4 then finish(1, "not back in Tantegel, map " .. rd(0x45))
    else
      if a == 240 then shot("town") end
      for i = 0, 19 do
        if rd(0x52 + 3 * i) & 0x80 == 0 and rd(0x53 + 3 * i) ~= 0 and rd(0x51 + 3 * i) ~= 0 then off = off + 1 end
      end
      if a >= 840 then
        shot("town_later"); say(off .. " NPC frames standing off a tile")
        finish(((off > 0) == (VANILLA ~= nil)) and 0 or 1, VANILLA and "vanilla code leaves NPCs out of step" or "NPCs in step after the fight")
      end
    end
  end
  emu.setInput(pad, 0)
end
emu.addEventCallback(function() local ok, e = pcall(body); if not ok then say("LUA ERROR " .. tostring(e)); LOG:close(); emu.stop(3) end end, emu.eventType.inputPolled)
