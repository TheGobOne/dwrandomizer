dofile(os.getenv("T_DIR") .. "/common.lua")
local FONT = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ[]'*>_:=_.,-_?!;)(``/'___________ "
local P = emu.memType.nesPpuMemory
local function row(addr, n)
  local s = ""
  for i = 0, n - 1 do local t = emu.read(addr + i, P); s = s .. (t < #FONT and FONT:sub(t + 1, t + 1) or string.format("<%02x>", t)) end
  return s
end
local seen = 0
local function body()
  frame = frame + 1
  local pad = {}
  if frame > 40000 then shot("timeout"); finish(1, "timeout in state " .. state .. "; row $22C0: [" .. row(0x22c0, 32) .. "]") end
  if state == "ending" and (frame - t0) % 600 == 0 then say("frame " .. frame .. " pc " .. emu.getState()["cpu.pc"] .. " row [" .. row(0x22d1, 14) .. "]"); shot("e" .. (frame - t0)) end
  if state == "jumping" then
  elseif state ~= "ready" and state ~= "ending" then boot(pad, 1)
  elseif state == "ready" then
    wr(0x6804, 0xfa); wr(0x6805, 0x27)      -- 10234 steps
    jump = true
    state = "jumping"
  elseif state == "ending" then
    if (frame - t0) % 60 < 3 then pad.a = true end
    if (frame - t0) % 30 == 0 then
      local r = row(0x22d1, 14)
      if r:find("Steps") then
        seen = seen + 1
        if seen == 3 then
          shot("stats")
          say("row $22D1: [" .. r .. "]")
          for a = 0x2240, 0x2300, 0x20 do say(string.format("$%04X [%s]", a, row(a, 32))) end
          say(string.format("$6804/$6805 = %02X %02X", rd(0x6804), rd(0x6805)))
          local digits = r:sub(9):gsub("[^0-9]", "")
          if digits == "10234" then finish(0, "Steps shows 10234 (5 digits)") else finish(1, "Steps shows '" .. r:sub(9) .. "', want 10234") end
        end
      end
    end
  end
  emu.setInput(pad, 0)
end
emu.addEventCallback(function() local ok, e = pcall(body); if not ok then say('LUA ERROR ' .. tostring(e)); LOG:close(); emu.stop(3) end end, emu.eventType.inputPolled)

local cb
cb = emu.addMemoryCallback(function()
  if not jump then return end
  jump = false
  local e4 = rd(0xe4); if e4 % 8 < 4 then wr(0xe4, e4 + 4) end
  local st = emu.getState(); local sp = st["cpu.sp"]
  -- WaitForNMI exits with A = 0; make its RTS go to $FF96 (bank 0 switch, RTS) and that RTS go to $CCA4
  local function sw(i, v) wr(0x100 + ((sp + i) & 0xff), v) end
  sw(1, 0x99); sw(2, 0xc2)   -- WaitForNMI returns into START_DWR_CREDITS ($C29A, common/expansion.h)
  wr(0x6004, 0)
  say(string.format("jumped to the ending at frame %d from pc %04X sp %02X", frame, st["cpu.pc"], sp)); state = "ending"; t0 = frame
end, emu.callbackType.exec, 0xff78, 0xff7b)
