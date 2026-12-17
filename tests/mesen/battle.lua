-- Overworld battle for Mesen 2 (--testrunner), any map including Zelda II. Needs an "overworld" ROM from
-- make_test_rom.py, built without Permanent Repel (Repel stops every fight when stats are high).
-- Boots to Tantegel's overworld tile, then walks left and right. Roads and Safe Road have no fights, so every
-- 300 frames with no battle the hero hops to the next spot in HOPS (offsets from Tantegel) and walks again.
-- A battle is IN_BATTLE ($6C4E, bank_3_patch.asm, every build) = 1. Saves battle.png 90 frames later.
-- Run: T_DIR=tests/mesen T_OUT=<out dir> Mesen.exe --testrunner <rom> tests/mesen/battle.lua
-- Exit 0 with a battle, 1 when every hop failed or on timeout. log.txt names the spot that worked.
dofile(os.getenv("T_DIR") .. "/common.lua")
local HOPS = { {-3, 0}, {3, 0}, {0, -3}, {0, 3}, {-6, 2}, {6, -2}, {-2, -6}, {2, 6}, {-9, 0}, {9, 0},
  {0, -9}, {0, 9}, {-12, 5}, {12, -5}, {-5, -12}, {5, 12} }
local hop, home_x, home_y, battle_at = 0, nil, nil, nil
local HOLD = tonumber(os.getenv("T_HOLD") or "90")   -- frames into the fight before the screenshot and check
local spot_x, last_x, still = 0, 0, 0

emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then finish(1, "timeout in state " .. state) end
  if state ~= "ready" and state ~= "walking" then boot(pad, 1)
  elseif state == "ready" then
    -- t0 - 300 makes the first hop start at once: the Tantegel tile itself would walk back into the castle
    home_x, home_y = rd(0x3a), rd(0x3b); state = "walking"; t0 = frame - 300
    say("Tantegel at " .. home_x .. "," .. home_y)
  elseif not battle_at then
    if rd(0x6c4e) == 1 then
      battle_at = frame
      say(string.format("battle at hop %d (%d,%d) frame %d", hop, rd(0x3a), rd(0x3b), frame))
    elseif rd(0x45) ~= 1 then
      -- a step went into a town, cave or castle; place() cannot bring the hero back to the overworld
      shot("left_overworld"); finish(1, string.format("hop %d walked into map %d", hop, rd(0x45)))
    else
      local a = frame - t0
      if a >= 300 then
        hop = hop + 1
        if hop > #HOPS then finish(1, "no battle at any of " .. #HOPS .. " spots") end
        local x = math.max(1, math.min(118, home_x + HOPS[hop][1]))
        local y = math.max(1, math.min(118, home_y + HOPS[hop][2]))
        place(x, y); t0 = frame; spot_x, last_x, still = x, x, 0
        say(string.format("hop %d at %d,%d", hop, x, y))
      elseif a > 20 then
        -- Step between the hop spot and the tile left of it, by position (steps take fewer frames with some
        -- flags). Blocked for 60 frames (water, a wall): hop on early.
        local x = rd(0x3a)
        if x == last_x then still = still + 1 else still = 0; last_x = x end
        if still > 60 then t0 = frame - 300
        elseif x >= spot_x then pad.left = true else pad.right = true end
      end
    end
  elseif frame - battle_at == HOLD then
    shot("battle")
    -- With T_HOLD set, the command window must be up: a bad patch in the battle code (2026-12-16, torches off)
    -- reset to the title, where RAM such as $45 and $6C4E keeps its old values, so the screen is what is checked.
    if os.getenv("T_HOLD") and not nt_has(txt("FIGHT")) then finish(1, "no FIGHT command " .. HOLD .. " frames into the fight") end
    finish(0, "battle screenshot saved")
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
