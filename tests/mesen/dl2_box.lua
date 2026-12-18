-- DL2 damage box. Needs an "overworld" ROM without Permanent Repel. Turns the 1st overworld fight into the
-- Dragonlord (form 1, 1 HP), wins it so form 2 starts, then fights form 2: after each hit the total in
-- DL2_DMG ($6C54) must equal the HP form 2 lost, and "DMG" with that total must be on screen. Then the hero
-- drops to 1 HP and dies, and the game must come back to the throne room (no hang on that exit).
-- T_END=win instead: after the 1st hit form 2 drops to 2 HP, so the next hit is bigger than the HP left. DL2_DMG
-- must add only the HP lost (the sum, per hit, of the smaller of the damage in $00 and the HP in $E2 when
-- dl2_far runs), and the win must go back to walking with the box gone.
dofile(os.getenv("T_DIR") .. "/common.lua")
local WIN = os.getenv("T_END") == "win"
local RUN = os.getenv("T_END") == "run"
-- T_OFF=1: the DL2 Damage Box flag is off, so DL2_DMG stays 0 and no "DMG" box is drawn while form 2 loses HP;
-- then the hero dies as in the default run.
local OFF = os.getenv("T_OFF") == "1"
local runat, picked, blocked = nil, nil, nil
local DL2_FAR = tonumber(os.getenv("T_DL2"), 16)
local battle_at, start_hp, checked, died, last = nil, nil, 0, nil, 0
local want, overkill, overkill_at, won, seen_at = 0, false, nil, nil, nil
emu.addMemoryCallback(function()
  local hit, hp = rd(0x00), rd(0xe2)
  if hit > hp then overkill = true end
  want = want + math.min(hit, hp)
end, emu.callbackType.exec, DL2_FAR, DL2_FAR)
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 40000 then shot("timeout"); finish(1, string.format("timeout in state %s, checked %d hits, e0 %02x e2 %d dmg %d want %d overkill %s won %s", state, checked, rd(0xe0), rd(0xe2), rd(0x6c54) + 256 * rd(0x6c55), want, tostring(overkill), tostring(won))) end
  if state ~= "ready" and state ~= "walking" then boot(pad, 1)
  elseif not battle_at then
    if seek_battle(pad) then battle_at = frame end
  elseif RUN then
    -- form 1 dies at 1 HP, form 2 comes up; then the hero picks RUN (down, A) and the battle must go on or end cleanly
    local a = frame - battle_at
    wr(0xc5, 200); wr(0xcc, 200)
    if a == 90 then wr(0xe0, 0x26) end
    if a == 190 then wr(0xe2, 1) end
    -- clear the messages with A, but not once the command menu is up (A there would pick FIGHT)
    if a >= 200 and not picked and a % 60 < 4 and not (runat and nt_has(txt("RUN"))) then pad.a = true end
    if rd(0xe0) == 0x27 and not runat then runat = frame; say("form 2 up at frame " .. frame) end
    -- wait for the command menu (FIGHT and RUN on screen), then down (RUN) and A
    if runat and not picked and frame - runat > 60 and nt_has(txt("RUN")) and nt_has(txt("ITEM")) then
      picked = frame; say("menu open at t+" .. (frame - runat)); shot("menu")
    end
    if picked and frame - picked == 4 then pad.down = true end
    if picked and frame - picked == 10 then pad.a = true; say("RUN chosen") end
    if runat and frame - runat >= 130 and (frame - runat) % 30 == 0 then
      say(string.format("t+%d e0 %02x map %d dmg %d", frame - runat, rd(0xe0), rd(0x45), rd(0x6c54) + 256 * rd(0x6c55)))
      if (frame - runat) == 300 then shot("after_run") end
    end
    -- the Dragonlord blocks the way: the run fails with "BLOCKED IN FRONT" and the battle goes on
    if picked and not blocked and nt_has(low("blocked")) then blocked = frame; shot("run_blocked"); say("run blocked at t+" .. (frame - picked)) end
    if picked and frame - picked == 200 and not blocked then shot("no_block"); finish(1, "RUN gave no 'blocked in front' message") end
    if runat and frame - runat == 600 then
      if rd(0xe0) ~= 0x27 then finish(1, "form 2 gone after a blocked run") end
      finish(0, "RUN against form 2 is blocked; the battle went on")
    end
  elseif WIN and start_hp and won then
    if (frame - won) % 60 < 4 then pad.a = true end
    -- the forced fight is on the overworld, so the win goes back to walking there: A opens COMMAND
    if frame - won > 300 and nt_has(txt("COMMAND")) and not nt_has(txt("DMG")) then
      shot("won")
      finish(0, "total " .. want .. " = HP lost with an overkill hit; won, box gone, back to walking")
    end
    if frame - won > 6000 then shot("stuck_win"); finish(1, "no COMMAND window, or the DMG box stayed, after the win") end
  elseif WIN and start_hp then
    local a = frame - battle_at
    wr(0xc5, 200); wr(0xcc, 200)
    if a % 60 < 4 then pad.a = true end
    local dmg = rd(0x6c54) + 256 * rd(0x6c55)
    if dmg > 0 and rd(0xe2) > 2 and not overkill then wr(0xe2, 2) end     -- the next hit overkills
    if overkill then                                                       -- the box draws in the far call
      overkill_at = overkill_at or frame
      if dmg ~= want then
        if frame - overkill_at > 5 then shot("bad_total"); finish(1, "DL2_DMG " .. dmg .. ", HP lost " .. want) end
      else
        seen_at = seen_at or frame                                          -- the tiles go out over the next NMIs
        if nt_has(txt("DMG")) and nt_has(txt(tostring(dmg))) then
          say("overkill: total " .. dmg .. " matches the HP lost and is on screen"); shot("overkill"); won = frame
        elseif frame - seen_at > 60 then shot("no_total"); finish(1, "total " .. dmg .. " not on screen at the win") end
      end
    end
  elseif not died then
    local a = frame - battle_at
    if a == 90 then wr(0xe0, 0x26) end
    if a == 190 then wr(0xe2, 1) end
    if a > 90 then wr(0xc5, 200); wr(0xcc, 200) end         -- HP and attack: hits land, the hero lives
    if a >= 200 and a % 60 < 4 then pad.a = true end        -- FIGHT, and clear each message
    -- form 2's HP before the 1st hit (it is loaded a few frames after $E0 turns $27)
    if rd(0xe0) == 0x27 and rd(0x6c54) + rd(0x6c55) == 0 then
      start_hp = OFF and math.max(start_hp or 0, rd(0xe2)) or rd(0xe2)   -- off: DL2_DMG stays 0, so keep the highest HP
    end
    if start_hp and OFF then
      local lost = start_hp - rd(0xe2)
      if lost > 0 and lost ~= last and a % 30 == 0 then
        if rd(0x6c54) + rd(0x6c55) ~= 0 then shot("counted_off"); finish(1, "DL2_DMG counted with the flag off") end
        if nt_has(txt("DMG")) then shot("box_off"); finish(1, "DMG box drawn with the flag off") end
        checked = checked + 1; last = lost; say("form 2 lost " .. lost .. ", no box")
        if checked == 2 then shot("dl2_off"); died = frame; wr(0xcc, 0); wr(0xc5, 1) end
      end
    elseif start_hp then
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
    if rd(0x45) == 5 then finish(0, (OFF and ("no box on " .. checked .. " HP losses") or ("checked " .. checked .. " totals")) .. "; died and woke in the throne room") end
    if frame - died > 6000 then shot("stuck"); finish(1, "no throne room after dying to form 2") end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
