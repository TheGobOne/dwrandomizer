-- Torch and Fairy Water crits through the real bank 7 far call. Needs an "overworld" ROM with Torches in
-- Battle on and no Permanent Repel. Env: T_HIT = torch_hit address (expansion.h TORCH_HIT, hex),
-- T_ITEM = 1 torch or 2 Fairy Water, T_CRIT = 1 (the sword crit check patched to always crit) or 0 (never).
-- Throws the item in an overworld fight and checks: torch_hit ran once, the crit path ran T_CRIT times, the
-- damage reaching $E694 is double (crit) or equal (no crit), and no DL2 "DMG" box was drawn.
dofile(os.getenv("T_DIR") .. "/common.lua")
local HIT = tonumber(os.getenv("T_HIT"), 16)
local ATK = tonumber(os.getenv("T_ATK"), 16)
local BAD_ATK = os.getenv("T_BAD_ATK") and tonumber(os.getenv("T_BAD_ATK"), 16) or nil
local atks, bad_atks = 0, 0
local ITEM, CRIT = tonumber(os.getenv("T_ITEM")), tonumber(os.getenv("T_CRIT"))
local SLIME = os.getenv("T_SLIME") == "1"   -- fight a Metal Slime ($E0 = $10): 1 damage on a hit, half the throws miss
-- T_MISS=1 (with T_SLIME): the Metal Slime roll is forced to miss. The roll is "jsr $c55b; lda $95; and #$01;
-- bne +; jmp $e658" in the Metal Slime branch; its "and #$01" becomes "and #$00", so every throw takes the miss.
local MISS = os.getenv("T_MISS") == "1"
local OFF = os.getenv("T_OFF") == "1"   -- Torch Crits off: the far call is clc : nop : nop, so no throw crits
local misses = 0
local battle_at, hits, crits, a_hit, a_out = nil, 0, 0, nil, nil
-- $E624/$E625: the sword's crit check (and #mask / ora #n). File offset of the fixed bank: last 16 KB of PRG.
local fixed = emu.getMemorySize(emu.memType.nesPrgRom) - 0x4000
emu.write(fixed + 0x2624, CRIT == 1 and 0x29 or 0x09, emu.memType.nesPrgRom)
emu.write(fixed + 0x2625, CRIT == 1 and 0x00 or 0x01, emu.memType.nesPrgRom)
emu.addMemoryCallback(function() hits = hits + 1; a_hit = emu.getState()["cpu.a"] end, emu.callbackType.exec, HIT, HIT)
if MISS then
  local fixed0 = emu.getMemorySize(emu.memType.nesPrgRom) - 0x4000
  local pat = { 0x20, 0x5b, 0xc5, 0xa5, 0x95, 0x29, 0x01, 0xd0, nil, 0x4c, 0x58, 0xe6 }
  local found, at = 0, nil
  for i = 0, 0x4000 - 12 do
    local ok = true
    for k = 1, 12 do
      local b = pat[k]
      if b and emu.read(fixed0 + i + k - 1, emu.memType.nesPrgRom) ~= b then ok = false; break end
    end
    if ok then found = found + 1; at = i end
  end
  if found ~= 1 then finish(1, "miss pattern found " .. found .. " times, want 1") end
  emu.write(fixed0 + at + 6, 0x00, emu.memType.nesPrgRom)   -- and #$01 -> and #$00 (the operand, 7th byte)
end
emu.addMemoryCallback(function() misses = misses + 1 end, emu.callbackType.exec, 0xe658, 0xe658)
-- The battle music keeps playing after the throw: the triangle channel ($4008-$400B) still gets writes.
-- A throw that called inc_attack_ctr with no sound id in A stopped the music (inc_attack_quiet fixes it).
local tri_after, thrown_at = 0, nil
emu.addMemoryCallback(function()
  if (hits > 0 or misses > 0) and not thrown_at then thrown_at = frame end
  if thrown_at and frame > thrown_at + 120 then tri_after = tri_after + 1 end
end, emu.callbackType.write, 0x4008, 0x400B)
emu.addMemoryCallback(function() if hits == 0 then atks = atks + 1 end end, emu.callbackType.exec, ATK, ATK)   -- throws before torch_hit
if BAD_ATK then
  emu.addMemoryCallback(function() if hits == 0 then bad_atks = bad_atks + 1 end end, emu.callbackType.exec, BAD_ATK, BAD_ATK)
end
emu.addMemoryCallback(function() crits = crits + 1 end, emu.callbackType.exec, HIT + 5, HIT + 5)   -- after brk (3), bcc (2)
emu.addMemoryCallback(function() if hits > 0 and not a_out then a_out = emu.getState()["cpu.a"] end end,
  emu.callbackType.exec, 0xe694, 0xe694)

emu.addEventCallback(function()
  frame = frame + 1
  local pad = {}
  if frame > 30000 then finish(1, "timeout in state " .. state) end
  if state ~= "ready" and state ~= "walking" then boot(pad, 1)
  elseif not battle_at then
    if seek_battle(pad) then battle_at = frame end
  else
    local a = frame - battle_at
    if a == 90 then wr(0xc1, ITEM); wr(0xc2, 0); wr(0xc3, 0); wr(0xc4, 0); wr(0xe2, 250) end
    if a == 90 and SLIME then wr(0xe0, 0x10) end
    if a == 200 then wr(0xe2, 250) end
    -- FIGHT/SPELL/RUN/ITEM window: right, down, down lands on ITEM; A opens the list, A uses the only item
    if a >= 120 and a < 124 then pad.right = true end
    if a >= 160 and a < 164 then pad.down = true end
    if a >= 180 and a < 184 then pad.down = true end
    if a >= 200 and a < 204 then pad.a = true end
    if a >= 270 and a < 274 then pad.a = true end
    if a == 420 then shot("throw") end
    if a == 700 then
      say(string.format("hits %d crits %d atks %d bad_atks %d tri %d A in %s out %s", hits, crits, atks, bad_atks, tri_after, tostring(a_hit), tostring(a_out)))
      if bad_atks ~= 0 then finish(1, "throw entered INC_ATTACK_CTR (InitMusicSFX with garbage A) " .. bad_atks .. " times") end
      if tri_after == 0 then finish(1, "the battle music stopped after the throw") end
      if MISS then
        if atks ~= 1 then finish(1, "attack counter ran " .. atks .. " times, want 1") end
        if misses ~= 1 then finish(1, "miss path ran " .. misses .. " times, want 1") end
        if hits ~= 0 then finish(1, "a forced miss still reached torch_hit") end
        if crits ~= 0 then finish(1, "a forced miss still ran the crit path") end
        if nt_has(txt("DMG")) then finish(1, "DL2 damage box drawn on a miss") end
        finish(0, "item " .. ITEM .. " missed the Metal Slime; counted as an attack, no damage, no crit")
      end
      if SLIME then
        if atks ~= 1 then finish(1, "attack counter ran " .. atks .. " times, want 1") end
        if hits == 0 then finish(1, "item " .. ITEM .. " missed the Metal Slime, but T_MISS was not set") end
        if a_hit ~= 1 then finish(1, "Metal Slime hit for " .. tostring(a_hit) .. ", want 1") end
      end
      if hits ~= 1 then finish(1, "the item never reached torch_hit") end
      if atks ~= 1 then finish(1, "attack counter ran " .. atks .. " times before the hit, want 1") end
      local wc = OFF and 0 or CRIT
      if crits ~= wc then finish(1, "crit path ran " .. crits .. " times, want " .. wc) end
      local want = wc == 1 and (a_hit * 2) & 0xff or a_hit
      if a_out ~= want then finish(1, "damage out " .. tostring(a_out) .. ", want " .. want) end
      if nt_has(txt("DMG")) then finish(1, "DL2 damage box drawn in a normal fight") end
      finish(0, "item " .. ITEM .. " crit " .. wc .. (OFF and " (Torch Crits off)" or "") .. " ok")
    end
  end
  emu.setInput(pad, 0)
end, emu.eventType.inputPolled)
