-- #240: the summary play time caps 600 at 599, so the centiseconds read 99, never 100 (shown as 00).
-- Needs an "overworld" ROM. Jumps to the ending like steps.lua and makes the summary read 223632 frames
-- (1 h, 2 min, 60 frames: the seconds remainder is 600), then checks the time row shows 1:02:00.99.
dofile(os.getenv("T_DIR") .. "/common.lua")
local FONT = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ[]'*>_:=_.,-_?!;)(``/'___________ "
local P = emu.memType.nesPpuMemory
local FRAMES = 223632   -- $036990
local function row(addr, n)
  local s = ""
  for i = 0, n - 1 do local t = emu.read(addr + i, P); s = s .. (t < #FONT and FONT:sub(t + 1, t + 1) or string.format("<%02x>", t)) end
  return s
end
local seen = 0
local function body()
  frame = frame + 1
  local pad = {}
  if frame > 40000 then shot("timeout"); finish(1, "timeout in state " .. state) end
  if state == "jumping" then
  elseif state ~= "ready" and state ~= "ending" then boot(pad, 1)
  elseif state == "ready" then
    jump = true
    state = "jumping"
  elseif state == "ending" then
    wr(0x6f02, (FRAMES >> 16) & 0xff)   -- the high byte; the read callback below sets the low 2 bytes
    if (frame - t0) % 60 < 3 then pad.a = true end
    if (frame - t0) % 30 == 0 and row(0x22d1, 14):find("Steps") then
      seen = seen + 1
      if seen == 3 then
        shot("summary")
        local r = row(0x2340, 32)
        say("row $2340: [" .. r .. "]")
        local t = r:match("%d+:%d%d:%d%d%.%d+") or "none"   -- the row also holds the HURTMORE count
        if t == "1:02:00.99" then finish(0, "play time shows 1:02:00.99")
        else finish(1, "play time shows '" .. t .. "', want 1:02:00.99") end
      end
    end
  end
  emu.setInput(pad, 0)
end
emu.addEventCallback(function() local ok, e = pcall(body); if not ok then say('LUA ERROR ' .. tostring(e)); LOG:close(); emu.stop(3) end end, emu.eventType.inputPolled)

-- calculate_play_time reads $6F02, then $6F01, then $6F00, so set the low bytes when the high byte is read.
emu.addMemoryCallback(function()
  if state == "ending" then wr(0x6f01, (FRAMES >> 8) & 0xff); wr(0x6f00, FRAMES & 0xff) end
end, emu.callbackType.read, 0x6f02, 0x6f02)

emu.addMemoryCallback(function()
  if not jump then return end
  jump = false
  local e4 = rd(0xe4); if e4 % 8 < 4 then wr(0xe4, e4 + 4) end
  local st = emu.getState(); local sp = st["cpu.sp"]
  local function sw(i, v) wr(0x100 + ((sp + i) & 0xff), v) end
  sw(1, 0x99); sw(2, 0xc2)   -- WaitForNMI returns into START_DWR_CREDITS ($C29A, common/expansion.h)
  wr(0x6004, 0)
  say(string.format("jumped to the ending at frame %d", frame)); state = "ending"; t0 = frame
end, emu.callbackType.exec, 0xff78, 0xff7b)
