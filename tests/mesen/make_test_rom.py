"""Test ROM helper for the Mesen tests in this folder.
  python make_test_rom.py flags <code> <byte>=<and_mask>,<or_mask> ...  -> prints the new code (44 letters
                                                                          when a byte from 25 on is set, 45 for
                                                                          the low bits of byte 27)
  python make_test_rom.py rom <in.nes> <out.nes> cave|overworld         -> the throne room stairs lead to
                                                                          the swamp cave or to Tantegel's
                                                                          overworld tile

Run a test (Mesen 2, headless; the exit code is the result, 0 = pass):
  T_DIR=tests/mesen T_OUT=<out dir> Mesen.exe --testrunner <rom> tests/mesen/<test>.lua
  radiant.lua: needs a "cave" ROM. Casts Radiant in the swamp cave, checks the game does not hang and the
               radius reaches 7. Set T_TIMER=160 to also check Bigger Radiant's longer light ($DA).
  steps.lua:   needs an "overworld" ROM. Sets 10234 steps, jumps to the end stats and checks Steps shows
               all 5 digits.
  play_time.lua: needs an "overworld" ROM. Jumps to the end stats with 223632 frames played and checks the
               time shows 1:02:00.99 (the 600 remainder capped at 599, #240).
  steps_cap.lua: needs an "overworld" ROM. Sets 65534 steps, walks, and checks the count stops at 65535.
  battle.lua:  needs an "overworld" ROM without Permanent Repel. Forces an overworld battle (Zelda II map too)
               and saves battle.png.
  npc_text.lua: needs a ROM from make_npc_rom.py <in> <out> <dialogue>. Saves each text page of that line.
  hook_contract.lua: needs an "overworld" ROM with Responsive Controls and Radish Finish on, no Permanent
               Repel, then run through make_npc_rom.py <in> <out> 45 (the throne room NPC says the radish line).
               Checks the stack, A, X, Y and carry after each hook match the vanilla code it replaced (G8).
               Run again with T_GWAELIN=1 for the radish ending path (stack at $CCB8).
Build ROMs from the vanilla ROM with the CLI, as the user flags do (fast text, reduce flashing)."""
import sys
B32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"

def dec(code):
    bits = "".join(format(B32.index(c), "05b") for c in code)
    bits += "0" * (-len(bits) % 8)
    return [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]

def enc(data, n):
    bits = ("".join(format(b, "08b") for b in data) + "0000")[:n * 5]
    assert set("".join(format(b, "08b") for b in data)[n * 5:]) <= {"0"}
    return "".join(B32[int(bits[i:i + 5], 2)] for i in range(0, len(bits), 5))

if sys.argv[1] == "flags":
    code = sys.argv[2]; d = (dec(code) + [0] * 28)[:28]
    for spec in sys.argv[3:]:
        i, masks = spec.split("="); a, o = masks.split(",")
        d[int(i)] = (d[int(i)] & int(a, 16)) | int(o, 16)
    print(enc(d, 45 if d[27] & 0x0e else 44 if any(d[25:]) else len(code)))
else:
    rom = bytearray(open(sys.argv[2], "rb").read())
    prg = rom[4] * 0x4000
    c = lambda a: 16 + prg - 0x4000 + (a - 0xc000)   # fixed bank is the last PRG bank
    frm = [tuple(rom[c(0xf3c8 + 3 * i):c(0xf3c8 + 3 * i) + 3]) for i in range(51)]
    to = [tuple(rom[c(0xf461 + 3 * i):c(0xf461 + 3 * i) + 3]) for i in range(51)]
    if sys.argv[4] == "cave":
        target = next(to[i] for i in range(51) if to[i][0] == 21 and frm[i][0] == 1)
    else:
        target = next(frm[i] for i in range(51) if to[i][0] == 4 and frm[i][0] == 1)
    n = 0
    for i in range(51):
        if frm[i][0] == 5:
            rom[c(0xf461 + 3 * i):c(0xf461 + 3 * i) + 3] = bytes(target); n += 1
            print("throne stairs", frm[i], "now lead to", target)
    assert n, "no throne room warp found"
    open(sys.argv[3], "wb").write(rom)
