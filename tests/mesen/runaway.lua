-- Running away from an overworld battle must clear IN_BATTLE ($6C4E), or every later field frame counts as
-- Battles (1.7.2 fix: hook at $E940). Needs an "overworld" ROM from make_test_rom.py, built without Permanent
-- Repel. T_SPIKE=1 makes the fight a spike fight (writes spike entry 0 on the walked spot) to cover that exit.
-- Negative control: patch $E940 back to 20 BB C6 and this must exit 2.
-- Run: T_DIR=tests/mesen T_OUT=<out dir> Mesen.exe --testrunner <rom> tests/mesen/runaway.lua
-- Exit 0 when IN_BATTLE is 0 after the run, 2 when it stayed set, 1 on timeout or no battle.
dofile(os.getenv("T_DIR") .. "/common.lua")
local SPIKE = os.getenv("T_SPIKE") == "1"
local PRG = emu.memType.nesPrgRom
local prg_size = emu.getMemorySize(PRG)
local function prg_wr(a, v) emu.write(prg_size - 0x4000 + (a - 0xc000), v, PRG) end
local HOPS = { {-3, 0}, {3, 0}, {0, -3}, {0, 3}, {-6, 2}, {6, -2}, {-2, -6}, {2, 6}, {-9, 0}, {9, 0} }
local hop, home_x, home_y = 0, nil, nil
local spot_x, spot_y, last_x, still, moved = 0, 0, 0, 0, false
local phase, pt = "walk", 0
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 40000 then finish(1, "timeout in " .. phase) end
  if state ~= "ready" and state ~= "walking" then boot(pad, 1)
  elseif state == "ready" then
    home_x, home_y = rd(0x3a), rd(0x3b); state = "walking"; t0 = frame - 300
  elseif phase == "walk" then
    if rd(0x6c4e) ~= 0 then
      phase = "fight"; pt = frame
      say(string.format("battle at (%d,%d) enemy %d frame %d", rd(0x3a), rd(0x3b), rd(0xe0), frame))
    else
      local a = frame - t0
      if a >= 300 then
        hop = hop + 1
        if hop > #HOPS then finish(1, "no spot") end
        spot_x = math.max(2, math.min(118, home_x + HOPS[hop][1])); spot_y = math.max(1, math.min(118, home_y + HOPS[hop][2]))
        place(spot_x, spot_y); t0 = frame; last_x, still, moved = spot_x, 0, false
      elseif a > 20 then
        local x = rd(0x3a)
        if x == last_x then still = still + 1 else still = 0; last_x = x end
        if x ~= spot_x and not moved then
          moved = true
          if SPIKE then
            prg_wr(0xcd7a, 1); prg_wr(0xcd82, spot_x); prg_wr(0xcd8a, spot_y); prg_wr(0xcd92, 0); prg_wr(0xcd9a, 0)
            say(string.format("spike written at (%d,%d)", spot_x, spot_y))
          end
        end
        if still > 60 then t0 = frame - 300
        elseif x >= spot_x then pad.left = true else pad.right = true end
      end
    end
  elseif phase == "fight" then
    if fx == nil then fx, fy = rd(0x3a), rd(0x3b) end
    local c = (frame - pt) % 240
    if frame - pt > 60 then
      if c == 10 or c == 11 then pad.down = true end
      if c == 40 or c == 41 then pad.a = true end
      if c == 90 or c == 91 or c == 140 or c == 141 then pad.b = true end
    end
    if rd(0x3a) ~= fx or rd(0x3b) ~= fy then
      say(string.format("hero moved to (%d,%d) at frame %d: ran away", rd(0x3a), rd(0x3b), frame)); phase = "idle"; pt = frame; pad = {}
    elseif not SPIKE and frame - pt > 2000 then phase = "idle"; pt = frame; pad = {}
    elseif frame - pt > 6000 then finish(1, "never ran") end
  elseif phase == "idle" then
    if frame - pt == 200 then
      say(string.format("after run: IN_BATTLE=%d pos (%d,%d) map %d", rd(0x6c4e), rd(0x3a), rd(0x3b), rd(0x45)))
      shot("after_run")
      finish(rd(0x6c4e) == 0 and 0 or 2, "IN_BATTLE " .. rd(0x6c4e))
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
