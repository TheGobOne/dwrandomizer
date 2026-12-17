-- AP mailbox text over the Princess Coordinates box. Needs an Archipelago "overworld" ROM (--ap-slot) with
-- Gwaelin home. Walks 3 tiles west from Tantegel and stands still, so the box is open. Then writes a mailbox
-- message the way the AP client does (text at $6850 ended by $FA, then the flag at $682E = 1). The message must
-- show on screen; after it closes, the hero takes a step and the box must come back with the new distance.
-- The client writes only while the hero is on the same tile (see _mail_busy), so this covers the normal case.
dofile(os.getenv("T_DIR") .. "/common.lua")
local MAIL_TEXT, MAIL_FLAG = 0x6850, 0x682E
local home_x, home_y, last, still, dir, phase, t_phase, shown_at = nil, nil, nil, 0, 1, "walk", 0, nil
local DIRS = { "left", "up", "down", "right" }
local function row(letter, d) return txt(d == 0 and "     0" or letter .. string.format("%5d", math.abs(d))) end
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 20000 then finish(1, "timeout in state " .. state .. " at " .. rd(0x3a) .. "," .. rd(0x3b) .. " map " .. rd(0x45)) end
  if state == "boot" or state == "walk" or state == "arrive" then boot(pad, 1)
  elseif state == "ready" then
    home_x, home_y = rd(0x3a), rd(0x3b); state = "walk2"
    wr(0xdf, rd(0xdf) | 2)                                   -- Gwaelin is home
  elseif state == "walk2" then
    wr(0xdb, 0xff)                                           -- repel, so no fight starts
    local d = math.abs(rd(0x3a) - home_x) + math.abs(rd(0x3b) - home_y)
    local pos = rd(0x3a) * 256 + rd(0x3b)
    if pos == last then still = still + 1 else still = 0; last = pos end
    if d >= 3 then state = "idle"; t_phase = frame
    elseif still > 60 then dir = dir + 1; still = 0; if dir > #DIRS then finish(1, "boxed in") end
    else pad[DIRS[dir]] = true end
  elseif state == "idle" then
    wr(0xdb, 0xff)
    if frame - t_phase == 300 then
      local dx = rd(0x3a) - home_x
      if not nt_has(row(dx < 0 and "W" or "E", dx)) then shot("no_box"); finish(1, "box missing before the message") end
      for i = 0, 63 do emu.write(MAIL_TEXT + i, 0x00, emu.memType.nesMemory) end
      local t = txt("HELLO")
      for i, b in ipairs(t) do emu.write(MAIL_TEXT + i - 1, b, emu.memType.nesMemory) end
      emu.write(MAIL_TEXT + #t, 0xfa, emu.memType.nesMemory)
      wr(MAIL_FLAG, 1)
      say("message written at frame " .. frame); state = "mail"; t_phase = frame
    end
  elseif state == "mail" then
    wr(0xdb, 0xff)
    -- the mailbox hook runs on a step, so the hero walks back and forth until the window opens
    if (frame - t_phase) % 30 < 15 then pad.left = true else pad.right = true end
    if nt_has(txt("HELLO")) then shot("mail"); say("message on screen at +" .. (frame - t_phase)); state = "close"; t_phase = frame end
    if frame - t_phase > 600 then shot("no_mail"); finish(1, "message never showed") end
  elseif state == "close" then
    wr(0xdb, 0xff)
    if (frame - t_phase) % 40 < 4 then pad.a = true end      -- A clears the text and closes the window
    if not nt_has(txt("HELLO")) then say("message closed at +" .. (frame - t_phase)); state = "step"; t_phase = frame end
    if frame - t_phase > 900 then shot("stuck_mail"); finish(1, "message never closed") end
  elseif state == "step" then
    wr(0xdb, 0xff)
    if frame - t_phase < 20 then pad[(rd(0x3a) > home_x) and "left" or "right"] = true end
    if frame - t_phase == 200 then
      local dx = rd(0x3a) - home_x
      local ok = nt_has(row(dx < 0 and "W" or "E", dx))
      shot("after_mail")
      if not ok then finish(1, "box not back after the message (dx " .. dx .. ")") end
      finish(0, "message showed over the box, closed, and the box came back at dx " .. dx)
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
