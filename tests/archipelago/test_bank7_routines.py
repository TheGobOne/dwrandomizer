"""Runs 2 bank 7 routines from common/expansion.c on a 6502 (py65), with no ROM:
torch_roll (Torch and Fairy Water crits) and pc_value (Princess Coordinates distance text)."""
import os
import re
import unittest

try:
    from py65.devices.mpu6502 import MPU
except ImportError:  # CI installs it; skip elsewhere
    MPU = None

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")


def load():
    c = open(os.path.join(ROOT, "common", "expansion.c"), encoding="utf-8").read()
    h = open(os.path.join(ROOT, "common", "expansion.h"), encoding="utf-8").read()
    body = c[c.index("timers_bank7[TIMERS_BANK7_SIZE] = {"):]
    body = body[body.index("{") + 1:body.index("}")]
    code = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", body))
    defs = {k: int(v, 16) for k, v in re.findall(r"#define (\w+) 0x([0-9A-Fa-f]+)", h)}
    return code, defs


def call(mem, addr, a=0):
    m = MPU()
    m.memory = mem
    mem[0x0300:0x0304] = bytes([0x20, addr & 0xFF, addr >> 8, 0x00])
    m.pc, m.a = 0x0300, a
    for _ in range(2000):
        if m.pc == 0x0303:
            return m
        m.step()
    raise AssertionError("routine did not return")


@unittest.skipUnless(MPU, "needs py65")
class Bank7Routines(unittest.TestCase):
    def setUp(self):
        code, self.d = load()
        self.mem = bytearray(0x10000)
        base = self.d["TIMERS_BANK7"]
        self.mem[base:base + len(code)] = code
        self.mem[0xC55B] = 0x60  # the RNG cycle: rts, the test sets $95 itself

    def roll(self, enemy, check, mask, rng, ag=0, dl1=0x36, dl2=0x32):
        m = self.mem
        m[0xE0], m[0xE624], m[0xE625], m[0x95], m[0xC9], m[0xE61A], m[0xE61E] = enemy, check, mask, rng, ag, dl1, dl2
        cpu = call(m, self.d["TORCH_ROLL_B7"], a=40)
        self.assertEqual(cpu.a, 40, "A (the damage) is kept")
        return cpu.p & 1

    def test_torch_roll(self):
        self.assertEqual(self.roll(5, 0x29, 0x1F, 0x00), 1)        # mask: rng & mask == 0 is a crit
        self.assertEqual(self.roll(5, 0x29, 0x1F, 0x01), 0)
        self.assertEqual(self.roll(5, 0x09, 0x00, 0x00), 0)        # Never (ora)
        self.assertEqual(self.roll(5, 0xC5, 0xC9, 99, ag=100), 1)  # AG/256: rng < AG
        self.assertEqual(self.roll(5, 0xC5, 0xC9, 100, ag=100), 0)
        self.assertEqual(self.roll(0x26, 0x29, 0x1F, 0), 0)        # Dragonlord: only with the Crit DL flags
        self.assertEqual(self.roll(0x26, 0x29, 0x1F, 0, dl1=0), 1)
        self.assertEqual(self.roll(0x27, 0x29, 0x1F, 0), 0)
        self.assertEqual(self.roll(0x27, 0x29, 0x1F, 0, dl2=0), 1)

    def text(self, row, hero, tant):
        m = self.mem
        m[self.d["PC_TX_B7"]], m[self.d["PC_TY_B7"]] = tant
        m[0x3A], m[0x3B] = hero
        m[0x64DF] = 0x9C + row
        call(m, self.d["PC_VALUE_B7"])
        self.assertEqual(m[0x64E2], 6)
        tiles = m[0x64CA:0x64D0][::-1]  # $64CF is the left end
        return "".join(" " if t == 0x5F else str(t) if t < 10 else chr(ord("A") + t - 0x24) for t in tiles)

    def test_pc_value(self):
        for d in range(0, 120):
            for row, hero, tant, letter in ((0, (0, 0), (0, d), "N"), (0, (0, d), (0, 0), "S"),
                                            (1, (d, 0), (0, 0), "E"), (1, (0, 0), (d, 0), "W")):
                want = (letter + str(d).rjust(5)) if d else "     0"   # no letter at 0
                self.assertEqual(self.text(row, hero, tant), want, f"row {row} d {d}")

if __name__ == "__main__":
    unittest.main()
