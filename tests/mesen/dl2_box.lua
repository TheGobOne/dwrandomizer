-- DL2 damage box. Needs an "overworld" ROM without Permanent Repel. Turns the 1st overworld fight into the
-- Dragonlord (form 1, 1 HP), wins it so form 2 starts, then fights form 2: after each hit the total in
-- DL2_DMG ($6C54) must equal the HP form 2 lost, and "DMG" with that total must be on screen. Then the hero
-- drops to 1 HP and dies, and the game must come back to the throne room (no hang on that exit).
dofile(os.getenv("T_DIR") .. "/common.lua")
local battle_at, start_hp, checked, died, last = nil, nil, 0, nil, 0
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 40000 then finish(1, "timeout in state " .. state .. ", checked " .. checked .. " hits") end
  if state ~= "ready" and state ~= "walking" then boot(pad, 1)
  elseif not battle_at then
    if seek_battle(pad) then battle_at = frame end
  elseif not died then
    local a = frame - battle_at
    if a == 90 then wr(0xe0, 0x26) end
    if a == 190 then wr(0xe2, 1) end
    if a > 90 then wr(0xc5, 200); wr(0xcc, 200) end         -- HP and attack: hits land, the hero lives
    if a >= 200 and a % 60 < 4 then pad.a = true end        -- FIGHT, and clear each message
    -- form 2's HP before the 1st hit (it is loaded a few frames after $E0 turns $27)
    if rd(0xe0) == 0x27 and rd(0x6c54) + rd(0x6c55) == 0 then start_hp = rd(0xe2) end
    if start_hp then
      local dmg = rd(0x6c54) + 256 * rd(0x6c55)
      local lost = start_hp - rd(0xe2)
      if dmg > 0 and dmg == lost and dmg ~= last and a % 30 == 0 then
        local s = tostring(dmg)
        if not (nt_has(txt("DMG")) and nt_has(txt(s))) then shot("no_box"); finish(1, "DMG " .. s .. " not on screen") end
        checked = checked + 1; last = dmg; say("total " .. s .. " on screen")
        if checked == 2 then say("form 2 had " .. start_hp .. " HP"); shot("dl2_box"); died = frame; wr(0xcc, 0); wr(0xc5, 1) end
      end
    end
  else
    if (frame - died) % 60 < 4 then pad.a = true end
    if rd(0x45) == 5 then finish(0, "checked " .. checked .. " totals; died and woke in the throne room") end
    if frame - died > 6000 then shot("stuck"); finish(1, "no throne room after dying to form 2") end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
