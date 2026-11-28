-- The step counter stops at 65535: set it to $FFFE, walk, and check it ends at $FFFF. Needs an "overworld" ROM.
dofile(os.getenv("T_DIR") .. "/common.lua")
local seen = {}
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 20000 then finish(1, "timeout in state " .. state) end
  if state ~= "ready" and state ~= "walking" then boot(pad, 1)
  elseif state == "ready" then
    wr(0x6804, 0xfe); wr(0x6805, 0xff); state = "walking"; t0 = frame
  else
    local a = frame - t0
    local dirs = {"down", "right", "up", "left"}
    pad[dirs[(a // 90) % 4 + 1]] = (a % 90) < 60
    local v = rd(0x6805) * 256 + rd(0x6804)
    seen[v] = true
    if a == 900 then
      if v == 0xffff and seen[0xffff] and not seen[0] then finish(0, "steps stopped at 65535")
      else finish(1, string.format("steps now %d (saw 0: %s)", v, tostring(seen[0] == true))) end
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
