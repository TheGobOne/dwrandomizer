-- shared boot for the scratch Mesen tests: new game to the throne room, then step onto the (8,8) stairs
OUT = os.getenv("T_OUT")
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
    local a = frame - t0
    if a == 1 then place(8, 7) end
    if a > 10 and a < 40 then pad.down = true end
    if rd(0x45) == want_map then state = "arrive"; t0 = frame end
    if a > 900 then finish(1, "never reached map " .. want_map .. " (map is " .. rd(0x45) .. ")") end
  elseif state == "arrive" then
    if frame - t0 == 120 then state = "ready"; t0 = frame; say("on map " .. rd(0x45) .. " at " .. rd(0x3a) .. "," .. rd(0x3b) .. " frame " .. frame) end
  end
end
if frame > 20000 then finish(1, "timeout") end
