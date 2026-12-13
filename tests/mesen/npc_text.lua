-- NPC text check for Mesen 2 (--testrunner): shows what 1 NPC says, as screenshots, for comparing hint and
-- token text against the spoiler log. Needs a ROM from make_npc_rom.py with a 3rd argument, the dialogue byte
-- to test (it goes on the throne room NPC at offset 15). Boots to the throne room, stands that NPC below the
-- hero, opens TALK and saves text_1.png, text_2.png, ... one per page (A between pages), up to T_PAGES (6).
-- Run: T_DIR=tests/mesen T_OUT=<out dir> Mesen.exe --testrunner <rom> tests/mesen/npc_text.lua
-- Exit 0 once the pages are saved. The test passes on the screenshots: read them against the spoiler.
dofile(os.getenv("T_DIR") .. "/common.lua")
local O = 15
local PAGES = tonumber(os.getenv("T_PAGES") or "6")
local page = 0

emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if state == "boot" then
    if rd(0x45) == 5 then inthrone = inthrone + 1 else inthrone = 0 end
    if inthrone < 60 then
      if frame > 200 and frame % 120 < 4 then pad.start = true end
      if frame > 260 and frame % 60 == 30 then pad.a = true end
    elseif inthrone < 1900 then
      -- without fast text the king is still talking: page on with B until he is done
      if inthrone % 30 < 3 then pad.b = true end
    else
      state = "talk"; t0 = frame; say("throne room done at frame " .. frame)
    end
  elseif state == "talk" then
    local a = frame - t0
    if a < 239 then
      -- same hold as npc_talk.lua: the NPC 1 tile below the hero
      local x, y = rd(0x3a), rd(0x3b) + 1
      wr(0x51 + O, (rd(0x51 + O) & 0xe0) | (x & 0x1f))
      wr(0x52 + O, (rd(0x52 + O) & 0xe0) | (y & 0x1f))
      wr(0x602f, 2)
    end
    -- A opens the menu, A on TALK; then a screenshot per page, each followed by A for the next page
    if (a >= 20 and a < 24) or (a >= 130 and a < 134) then pad.a = true end
    if a >= 330 then
      local p = (a - 330) % 180
      if p == 0 then
        page = page + 1; shot("text_" .. page); say("page " .. page .. " at frame " .. frame)
        if page >= PAGES then finish(0, page .. " pages saved") end
      elseif p >= 90 and p < 93 then
        pad.a = true
      end
    end
  end
  if frame > 20000 then finish(1, "timeout in state " .. state) end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
