-- Steps onto each overworld place of a vanilla-map ROM and logs the map it opens (1 place per run). Needs an "overworld" ROM from
-- make_test_rom.py. T_PLACES is "name,x,y;name,x,y;..." (from the spoiler). Writes log.txt: one "map <name> <id>"
-- line per place, then PASS. The exit code is 0 when it finished. vanilla_shuffle.py compares the ids with an
-- unshuffled ROM: a place at its new spot must open the same map as at its old one.
dofile(os.getenv("T_DIR") .. "/common.lua")
local places = {}
for name, x, y in string.gmatch(os.getenv("T_PLACES") or "", "([^,;]+),(%d+),(%d+);?") do
  places[#places + 1] = {name, tonumber(x), tonumber(y)}
end
local idx, t0p, phase = 1, 0, "settle"
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then finish(1, "timeout in state " .. state) end
  if state ~= "ready" then boot(pad, 1); t0p = frame
  else
    -- shortcut: Mesen's createSavestate throws in these callbacks, so the driver runs 1 place per Mesen run
    local p = places[idx]
    local a = frame - t0p
    if phase == "settle" then
      if a == 3 then place(p[2], p[3] + 1); phase = "walk"; t0p = frame end
    elseif phase == "walk" then
      if a < 24 then pad.up = true end
      if a == 40 then
        say("map " .. p[1] .. " " .. rd(0x45))
        finish(0, "stepped on " .. p[1])
      end
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
