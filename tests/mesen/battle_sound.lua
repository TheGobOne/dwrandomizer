-- Battle sound log for Mesen 2 (--testrunner). Needs an "overworld" ROM from make_test_rom.py.
-- Walks until a battle starts (music request $0E), then presses A (FIGHT, then through the text) for
-- 2400 frames. Logs every sound request (the A register at $81A0, the request routine) to log.txt and
-- every APU volume or length write to apu.txt, each with the frame number.
-- Run once on a ROM with a music pack and once without, then compare the request lists.
dofile(os.getenv("T_DIR") .. "/common.lua")
local apu = io.open(OUT .. "/apu.txt", "w")
local battle_at = nil

-- $81A0 is in the switchable bank: log it only when the request routine's bytes are mapped
-- (vanilla: ldx #$ff stx $6005; with a pack: jsr hook, nop nop).
emu.addMemoryCallback(function()
  local b3, b4 = rd(0x81a3), rd(0x81a4)
  if not ((b3 == 0x05 and b4 == 0x60) or (b3 == 0xea and b4 == 0xea) or (b3 == 0xb0 and b4 == 0xfa)) then return end
  local a = emu.getState()["cpu.a"]
  say(string.format("req %02x frame %d%s", a, frame, battle_at and string.format(" (+%d)", frame - battle_at) or ""))
  if a == 0x0e and not battle_at and state == "walking" then battle_at = frame; shot("battle") end
end, emu.callbackType.exec, 0x81a0, 0x81a0)

emu.addMemoryCallback(function(addr, value)
  if battle_at then
    -- the PRG ROM offset of the writing code tells the game's sound engine from the pack driver
    local pc = emu.getState()["cpu.pc"]
    local rom = emu.convertAddress(pc, emu.memType.nesMemory)
    apu:write(string.format("%d %04x %02x %04x %05x\n", frame - battle_at, addr, value, pc,
      rom and rom.address or 0xfffff))
  end
end, emu.callbackType.write, 0x4000, 0x4015)

emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then apu:close(); finish(1, "timeout in state " .. state) end
  if state ~= "ready" and state ~= "walking" then boot(pad, 1)
  elseif state == "ready" then state = "walking"; t0 = frame
  elseif not battle_at then
    local a = frame - t0
    pad[(a // 40) % 2 == 0 and "left" or "right"] = true
  else
    local b = frame - battle_at
    if b > 120 and b % 40 < 3 then pad.a = true end
    if b == 2400 then apu:close(); finish(0, "logged 2400 frames of battle") end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
