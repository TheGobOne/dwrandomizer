-- Hurtmore check (#165 build). Needs a ROM with Hurtmore Doors on (and Quick Spell off or Quick Spell Swap on,
-- so SPELL stays at the top-right COMMAND slot). Casts Hurtmore in the throne room, away from any door, and checks
-- that the game runs the patched routine (the one behind the $DB34 hook) and does not hang.
-- The door-opening path needs a hero beside a door and is not covered here.
dofile(os.getenv("T_DIR") .. "/common.lua")
local hook_at, hit = nil, 0
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then finish(1, "overall timeout in state " .. state) end
  if state ~= "ready" and state ~= "cast" and state ~= "after" then boot(pad, 5)
  elseif state == "ready" then
    local hk = rd(0xdb35) | (rd(0xdb36) << 8)
    if rd(0xdb34) ~= 0x4c then finish(1, string.format("no Hurtmore hook at $DB34 (byte %02x)", rd(0xdb34))) end
    hook_at = hk
    say(string.format("Hurtmore routine at $%04X", hk))
    -- Hurtmore only (spell index 9 = CF bit 1), plenty of MP
    wr(0xce, 0x00); wr(0xcf, 0x02); wr(0xc6, 200)
    state = "cast"; t0 = frame
    -- count runs of the routine in bank 0 or the fixed bank
    emu.addMemoryCallback(function() hit = hit + 1 end, emu.callbackType.exec, hk, hk)
  elseif state == "cast" then
    local a = frame - t0
    -- boot(pad, 5) stops on the throne room while the King's closing line is still open: dismiss it first.
    if a >= 0 and a < 4 then pad.b = true end
    if a >= 30 and a < 34 then pad.b = true end
    -- Open COMMAND, move right from TALK to SPELL, open SPELL, cast HURTMORE (only spell known).
    if a >= 70 and a < 74 then pad.a = true end
    if a >= 110 and a < 114 then pad.right = true end
    if a >= 140 and a < 144 then pad.a = true end
    if a >= 180 and a < 184 then pad.a = true end
    if a > 400 and a < 560 and a % 40 < 3 then pad.b = true end
    if a == 600 then
      say("routine entered " .. hit .. " times, MP now " .. rd(0xc6) .. ", map " .. rd(0x45))
      if hit == 0 then finish(1, "Hurtmore routine never ran")
      elseif rd(0x45) ~= 5 then finish(1, "left the throne room")
      else finish(0, "Hurtmore ran " .. hit .. " times, no hang") end
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
