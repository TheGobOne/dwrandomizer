-- G8 hook contract (#156, #173, #182): every hook that replaces vanilla code must leave the stack, A, X, Y and
-- the carry the way the vanilla code did, on every path. Needs an "overworld" ROM (make_test_rom.py) built
-- with Responsive Controls and Radish Finish on, Free Charlock and Permanent Repel off.
--
-- Each site below is a call or jump DWR rewrote. At the site the CPU state is saved; when the code reaches the
-- return address, the state must match what the replaced vanilla code leaves (from the vanilla bytes):
--   $F8E5 jsr $F68F (Begin a New Quest): A = $78, X = slot ($6039), Y and carry kept, stack balanced.
--   $D193 pha : lda $DF (Radish Finish, dialogue): A = $DF, X and Y kept, 1 byte pushed. Carry is not checked:
--         the hook's cmp changes it, but vanilla sets it again (cmp #$23 or clc) before any read. The radish
--         path itself jumps to the ending at $CCB8 and must arrive with the stack back at its entry depth.
--   $CAA2 lda $47 : and #8 (Responsive Controls read): A = $47 & 8, X and Y kept, stack balanced.
--   $E4DF sta $E0 : sta $40 (battle start): A, X, Y and carry kept, stack balanced.
--   jsr $FF74 in the step routines ($B252-$B6DA, frame wait): A = 0, X, Y and carry kept, stack balanced.
-- The read hook's carry is not checked: vanilla's "and" keeps it, but the caller tests only Z (beq next).
-- Needs the ROM from make_npc_rom.py <built> <out> 45: the throne room NPC at offset 15 then has the radish
-- dialogue byte, so talking to it runs $D193. The hero talks to it, then hops around Tantegel on the overworld
-- as battle.lua does until a battle starts. Passes once every site ran at least once with no mismatch.
-- T_GWAELIN=1: sets the "carrying Gwaelin" bit ($DF bit 0) while talking, so the radish ending path runs
-- ($D193 -> pla -> jmp $CCB8); that run only checks the stack at $CCB8 and ignores the other sites.
dofile(os.getenv("T_DIR") .. "/common.lua")

local C = 0x01
do
  local s = emu.getState()
  if s["cpu.sp"] == nil or s["cpu.ps"] == nil then finish(2, "emu.getState() has no cpu.sp or cpu.ps") end
end
local function cpu()
  local s = emu.getState()
  return { sp = s["cpu.sp"], a = s["cpu.a"], x = s["cpu.x"], y = s["cpu.y"], c = s["cpu.ps"] & C }
end

-- name, site, length of the replaced code, bytes pushed, expected exit from the entry state, check carry
local SITES = {
  { "new quest", 0xf8e5, 3, 0, function(e) return { a = 0x78, x = rd(0x6039), y = e.y, c = e.c } end, true },
  { "radish",    0xd193, 3, 1, function(e) return { a = rd(0xdf), x = e.x, y = e.y, c = e.c } end, false },
  { "read",      0xcaa2, 4, 0, function(e) return { a = rd(0x47) & 8, x = e.x, y = e.y, c = e.c } end, false },
  { "battle",    0xe4df, 4, 0, function(e) return { a = e.a, x = e.x, y = e.y, c = e.c } end, true },
}
local seen, pending, bad = {}, {}, nil

local function check(site, exit_state)
  local p = pending[site.addr]
  if not p then return end
  pending[site.addr] = nil
  if exit_state.sp ~= (p.sp - site.push) & 0xff then
    bad = string.format("%s at $%04X: stack $%02X, want $%02X", site.name, site.addr, exit_state.sp, (p.sp - site.push) & 0xff)
    return
  end
  local want = site.want(p)
  for _, k in ipairs({ "a", "x", "y", "c" }) do
    if (k ~= "c" or site.carry) and exit_state[k] ~= want[k] then
      bad = string.format("%s at $%04X: %s = $%02X, vanilla leaves $%02X", site.name, site.addr, k, exit_state[k], want[k])
      return
    end
  end
  seen[site.name] = (seen[site.name] or 0) + 1
end

local function watch(site)
  emu.addMemoryCallback(function()
    pending[site.addr] = cpu()
  end, emu.callbackType.exec, site.addr)
  emu.addMemoryCallback(function()
    check(site, cpu())
  end, emu.callbackType.exec, site.addr + site.len)
end

for _, s in ipairs(SITES) do
  watch({ name = s[1], addr = s[2], len = s[3], push = s[4], want = s[5], carry = s[6] })
end
-- The radish path (#173, #182): pha, then pla before jmp $CCB8, so the ending starts at the entry depth.
emu.addMemoryCallback(function()
  local p = pending[0xd193]
  if not p then return end
  if cpu().sp ~= p.sp then bad = string.format("radish path: stack $%02X at $CCB8, want $%02X", cpu().sp, p.sp)
  else seen["radish ending"] = 1 end
end, emu.callbackType.exec, 0xccb8)
local GWAELIN = os.getenv("T_GWAELIN") == "1"
-- The frame waits: vanilla's step routines (bank 0, PRG $3252-$36D9) call $FF74 at each wait, and DWR points
-- every one of them at its frame hook, so the most common jsr target there is the hook. A site counts only
-- while bank 0 is mapped (the bytes read at the CPU address match the ROM).
local PRG = emu.memType.nesPrgRom
local targets, sites, best, hook = {}, {}, 0, nil
for i = 0x3252, 0x36d7 do
  if emu.read(i, PRG) == 0x20 then
    local t = emu.read(i + 1, PRG) | (emu.read(i + 2, PRG) << 8)
    targets[t] = (targets[t] or 0) + 1
    if targets[t] > best then best, hook = targets[t], t end
  end
end
if hook == 0xff74 then finish(2, "the step routines still call $FF74: build the ROM with Responsive Controls on") end
-- Without Radish Finish (Free Charlock clears it), $D193 is vanilla code and the radish site would pass on itself.
if rd(0xd193) ~= 0x4c then finish(2, "no radish hook at $D193: build the ROM with Radish Finish on and Free Charlock off") end
for i = 0x3252, 0x36d7 do
  if emu.read(i, PRG) == 0x20 and (emu.read(i + 1, PRG) | (emu.read(i + 2, PRG) << 8)) == hook then sites[0x8000 + i] = true end
end
local frame_site = { name = "frame wait", push = 0, carry = true,
  want = function(e) return { a = 0, x = e.x, y = e.y, c = e.c } end }
local count = 0
for _ in pairs(sites) do count = count + 1 end
say(string.format("frame hook $%04X at %d step-routine sites", hook, count))
emu.addMemoryCallback(function(addr)
  if pending[addr - 3] and sites[addr - 3] then
    frame_site.addr = addr - 3
    check(frame_site, cpu())
  end
  if sites[addr] and rd(addr) == 0x20 and (rd(addr + 1) | (rd(addr + 2) << 8)) == hook then pending[addr] = cpu() end
end, emu.callbackType.exec, 0xb252, 0xb6dc)

local NEED = GWAELIN and { "radish ending" } or { "new quest", "radish", "read", "battle", "frame wait" }
local HOPS = { {-3, 0}, {3, 0}, {0, -3}, {0, 3}, {-6, 2}, {6, -2}, {-2, -6}, {2, 6}, {-9, 0}, {9, 0},
  {0, -9}, {0, 9}, {-12, 5}, {12, -5}, {-5, -12}, {5, 12} }
local hop, home_x, home_y, spot_x, last_x, still, talked = 0, nil, nil, 0, 0, 0, false
local function missing()
  local miss = {}
  for _, n in ipairs(NEED) do if not seen[n] then miss[#miss + 1] = n end end
  return miss
end
local function body()
  frame = frame + 1
  local pad = {}
  if bad then finish(1, bad) end
  if frame > 40000 then finish(1, "timeout; never checked: " .. table.concat(missing(), ", ")) end
  if #missing() == 0 then
    local parts = {}
    for _, n in ipairs(NEED) do parts[#parts + 1] = n .. " x" .. seen[n] end
    finish(0, "every hook leaves vanilla's exit state: " .. table.concat(parts, ", "))
  end
  if state == "walk" and not talked then
    -- TALK (A opens the menu, TALK is the default) to the NPC at offset 15, held 1 tile below the hero
    local c = frame - t0
    if c < 740 then
      local x, y = rd(0x3a), rd(0x3b) + 1
      wr(0x51 + 15, (rd(0x51 + 15) & 0xe0) | (x & 0x1f))
      wr(0x52 + 15, (rd(0x52 + 15) & 0xe0) | (y & 0x1f))
      wr(0x602f, 2)
    end
    if GWAELIN then wr(0xdf, rd(0xdf) | 1) end
    -- B first: without Fast Text the king is still talking, and A would only page his speech
    if c < 480 and c % 30 < 3 then pad.b = true end
    if (c >= 500 and c < 504) or (c >= 610 and c < 614) or (c >= 720 and c < 724) then pad.a = true end
    if c == 900 then shot("talk") end
    if c > 940 and c < 1100 and c % 40 < 3 then pad.b = true end
    if c >= 1100 then talked = true; t0 = frame; say("talked to the NPC, radish site x" .. (seen["radish"] or 0)) end
  elseif state ~= "ready" and state ~= "walking" then
    boot(pad, 1)
  elseif state == "ready" then
    home_x, home_y = rd(0x3a), rd(0x3b); state = "walking"; t0 = frame - 300
  elseif rd(0x6c4e) ~= 1 then
    -- battle.lua's walk: step left and right by position, hop to the next spot every 300 frames
    if rd(0x45) ~= 1 then finish(1, "hop " .. hop .. " walked into map " .. rd(0x45)) end
    local a = frame - t0
    if a >= 300 then
      hop = hop + 1
      if hop > #HOPS then finish(1, "no battle at any spot; never checked: " .. table.concat(missing(), ", ")) end
      local x = math.max(1, math.min(118, home_x + HOPS[hop][1]))
      local y = math.max(1, math.min(118, home_y + HOPS[hop][2]))
      place(x, y); t0 = frame; spot_x, last_x, still = x, x, 0
    elseif a > 20 then
      local x = rd(0x3a)
      if x == last_x then still = still + 1 else still = 0; last_x = x end
      if still > 60 then t0 = frame - 300
      elseif x >= spot_x then pad.left = true else pad.right = true end
    end
  end
  emu.setInput(pad, 0)
end
emu.addEventCallback(function() local ok, e = pcall(body); if not ok then say('LUA ERROR ' .. tostring(e)); LOG:close(); emu.stop(3) end end, emu.eventType.inputPolled)
