-- Princess Coordinates. Needs an "overworld" ROM (Princess Coordinates on, so Gwaelin's Love is removed). Walks a few steps
-- from Tantegel, then stands still. With T_RET=1 (Gwaelin home, $DF bit 1) the box must show the distance
-- from Tantegel (N/S row, E/W row, no letter at 0) and close on the next step. With T_RET=0 no box opens.
dofile(os.getenv("T_DIR") .. "/common.lua")
local RET = os.getenv("T_RET") == "1"
local WANT = RET and os.getenv("T_OFF") ~= "1"   -- T_OFF=1: Princess Coordinates off, so no box even with Gwaelin home
local home_x, home_y, last, still, rows = nil, nil, nil, 0, nil
local DIRS = { "left", "right", "up", "down" }   -- 1st direction that is not blocked (a cave spot can be boxed in)
local dir, moved_at = 1, nil
local REV = { left = "right", right = "left", up = "down", down = "up" }
local function row(letter, d) return txt(d == 0 and "     0" or letter .. string.format("%5d", math.abs(d))) end
emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 20000 then finish(1, "timeout in state " .. state) end
  if state ~= "ready" and state ~= "walk2" and state ~= "idle" and state ~= "close" then boot(pad, 1)
  elseif state == "ready" then
    home_x, home_y = rd(0x3a), rd(0x3b); state = "walk2"; t0 = frame
    if RET then wr(0xdf, rd(0xdf) | 2) end
  elseif state == "walk2" then
    -- walk 1 direction until 3 tiles from Tantegel; blocked for 60 frames before moving at all: try the next direction
    wr(0xdb, 0xff)                                          -- repel, so no fight starts
    local d = math.abs(rd(0x3a) - home_x) + math.abs(rd(0x3b) - home_y)
    local pos = rd(0x3a) * 256 + rd(0x3b)
    if pos == last then still = still + 1 else still = 0; last = pos end
    if d >= 3 or (still > 60 and d >= 1) then state = "idle"; t0 = frame   -- 3 tiles out, or as far as it can go
    elseif still > 60 then
      dir = dir + 1; still = 0
      if dir > #DIRS then finish(1, "the hero is boxed in on all 4 sides") end
    else pad[DIRS[dir]] = true end
  elseif state == "idle" then
    wr(0xdb, 0xff)
    local dx, dy = rd(0x3a) - home_x, rd(0x3b) - home_y
    rows = { row(dy < 0 and "N" or "S", dy), row(dx < 0 and "W" or "E", dx) }
    if frame - t0 == 500 then
      local shown = nt_has(rows[1]) and nt_has(rows[2])
      shot("idle_" .. (RET and 1 or 0))
      say(string.format("at %d,%d (dx %d dy %d) box %s", rd(0x3a), rd(0x3b), dx, dy, tostring(shown)))
      if not WANT then
        if shown then finish(1, RET and "box shown with Princess Coordinates off" or "box shown before Gwaelin is home") end
        finish(0, RET and "no box with Princess Coordinates off" or "no box without Gwaelin")
      end
      if not shown then
        finish(1, "box missing or wrong text")
      end
      state = "close"; t0 = frame
    end
  elseif state == "close" then
    wr(0xdb, 0xff)
    if frame - t0 < 20 then pad[REV[DIRS[dir]]] = true end
    if frame - t0 == 90 then
      shot("closed")
      if nt_has(rows[1]) and nt_has(rows[2]) then finish(1, "box still open after a step") end
      finish(0, "box showed the distance and closed")
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
