dofile(os.getenv("T_DIR") .. "/common.lua")
local maxd, d7at, pos0, da0, moved = 0, nil, nil, 0, nil
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then finish(1, "overall timeout in state " .. state) end
  if state ~= "ready" and state ~= "cast" and state ~= "after" then boot(pad, 21)
  elseif state == "ready" then
    say(string.format("before cast: D0=%d MP=%d spells CE=%02x", rd(0xd0), rd(0xc6), rd(0xce)))
    wr(0xce, 0x08); wr(0xcf, rd(0xcf) & 0xfc); wr(0xc6, 200)   -- know Radiant only (bit 3), plenty of MP
    state = "cast"; t0 = frame; shot("1_cave_before")
  elseif state == "cast" then
    local a = frame - t0
    if a >= 0 and a < 4 then pad.a = true end
    if a == 30 then shot("2_menu") end
    if a >= 40 and a < 44 then pad.right = true end
    if a >= 70 and a < 74 then pad.a = true end
    if a == 100 then shot("3_spells") end
    if a >= 110 and a < 114 then pad.a = true end
    if a > 110 then
      local d = rd(0xd0); if d > maxd then maxd = d end
      if d == 7 and not d7at then d7at = a; say("D0 reached 7 at +" .. a) end
    end
    if a == 160 then shot("4_casting") end
    if a > 400 and a < 560 and a % 40 < 3 then pad.b = true end
    if a == 600 then
      say("D0 after cast: " .. rd(0xd0) .. " (max " .. maxd .. "), MP now " .. rd(0xc6)); shot("5_after_cast")
      state = "after"; t0 = frame; pos0 = rd(0x3a) * 256 + rd(0x3b); da0 = rd(0xda)
    end
  elseif state == "after" then
    local a = frame - t0
    local dirs = {"down", "right", "up", "left"}
    if not moved then pad[dirs[(a // 60) % 4 + 1]] = (a % 60) < 30 end
    if not moved and rd(0x3a) * 256 + rd(0x3b) ~= pos0 then moved = a end
    if moved and a == moved + 60 then
      shot("6_moved")
      say("hero moved to " .. rd(0x3a) .. "," .. rd(0x3b) .. " at +" .. a .. "; D0 now " .. rd(0xd0))
      say(string.format("timer $DA was %d after the cast, %d after a step", da0, rd(0xda)))
      local want = tonumber(os.getenv("T_TIMER") or "")
      if want and not (da0 == want and rd(0xda) < want and rd(0xda) >= want - 3) then finish(1, "timer $DA " .. da0 .. " then " .. rd(0xda) .. ", want " .. want .. " then 1 to 3 less") end
      if rd(0xd0) == 7 or (d7at and maxd == 7) then finish(0, "no hang, D0 ended at 7 (final " .. rd(0xd0) .. ")")
      else finish(1, "D0 never reached 7 (max " .. maxd .. ", now " .. rd(0xd0) .. ")") end
    end
    if a > 480 then shot("6_stuck"); finish(1, "hero could not move after the cast (hang?); D0=" .. rd(0xd0) .. " max " .. maxd) end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
