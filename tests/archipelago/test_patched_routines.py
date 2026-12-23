"""Runs 3 patched routines on a 6502 (py65), with no ROM. The bytes come from the vpatch() calls in the C source:
settle and redraw in settle_npcs_for_battle (dwr.c, Treasure Guards) and save_entry_pos (stair_shuffle.c, what OUTSIDE returns to)."""
import os
import re
import unittest

try:
    from py65.devices.mpu6502 import MPU
except ImportError:  # CI installs it; skip elsewhere
    MPU = None

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
UP, RIGHT, DOWN, LEFT = 0x00, 0x20, 0x40, 0x60


def vpatch_bytes(name, call):
    """The bytes in the vpatch() or array that starts with `call`."""
    src = open(os.path.join(ROOT, "common", name), encoding="utf-8").read()
    body = src[src.index(call) + len(call):]
    body = re.sub(r"/\*.*?\*/", "", body[:re.search(r"\);|\};", body).start()], flags=re.S)
    return bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", body))


def call(mem, addr, a=0, x=0):
    m = MPU()
    m.memory = mem
    mem[0x0300:0x0304] = bytes([0x20, addr & 0xFF, addr >> 8, 0x00])
    m.pc, m.a, m.x = 0x0300, a, x
    for _ in range(5000):
        if m.pc == 0x0303:
            return m
        m.step()
    raise AssertionError("routine did not return")


@unittest.skipUnless(MPU, "needs py65")
class PatchedRoutines(unittest.TestCase):
    def settle(self, npcs, flag=0x05):
        """npcs: (x, y with direction and moving bits, offsets) each. Returns the same after the routine."""
        code = vpatch_bytes("dwr.c", "uint8_t settle[78] = {")
        self.assertEqual(len(code), 78)
        mem = bytearray(0x10000)
        mem[0x9000:0x9000 + 78] = code
        for i, npc in enumerate(npcs):
            mem[0x51 + 3 * i:0x54 + 3 * i] = bytes(npc)
        mem[0x8D] = flag
        cpu = call(mem, 0x9000, x=0x12)
        self.assertEqual((cpu.x, cpu.a, mem[0x8D]), (0x12, flag | 0x80, flag | 0x80))
        return [tuple(mem[0x51 + 3 * i:0x54 + 3 * i]) for i in range(len(npcs))]

    def test_npcs_finish_their_step(self):
        npcs = [(10, 0x80 | UP | 9, 0x05), (10, 0x80 | LEFT | 9, 0x70),    # the tile changed when the step began
                (10, 0x80 | RIGHT | 9, 0x70), (10, 0x80 | DOWN | 9, 0x05),  # the tile changes when the offset wraps
                (10, 0x80 | RIGHT | 9, 0x00), (10, 0x80 | DOWN | 9, 0x00),  # already wrapped
                (10, DOWN | 9, 0x00)]                                       # standing still
        npcs += [(1, 2, 0)] * 12 + [(10, 0x80 | RIGHT | 9, 0x70)]           # the 20th and last NPC
        self.assertEqual(self.settle(npcs),
                         [(10, UP | 9, 0), (10, LEFT | 9, 0), (11, RIGHT | 9, 0), (10, DOWN | 10, 0),
                          (10, RIGHT | 9, 0), (10, DOWN | 9, 0), (10, DOWN | 9, 0)] + [(1, 2, 0)] * 12 + [(11, RIGHT | 9, 0)])

    def test_map_without_npcs_is_left_alone(self):
        npcs = [(10, 0x80 | RIGHT | 9, 0x70)]
        self.assertEqual(self.settle(npcs, flag=0xFF), npcs)

    def test_redraw_starts_no_step(self):
        """The redraw after a battle runs with $4f at 2: a step starts when $4f & 15 is 1."""
        mem = bytearray(0x10000)
        mem[0x9D5D:0x9D5D + 7] = vpatch_bytes("dwr.c", "vpatch(rom, (uint16_t)redraw, 7,")
        mem[0x4F], mem[0xB6DA] = 0xD1, 0x60
        call(mem, 0x9D5D)
        self.assertEqual(mem[0x4F], 2)

    def test_save_entry_pos(self):
        """Only a floor outside Charlock's castle and throne room, and before the caves (15 on), is saved."""
        code = vpatch_bytes("stair_shuffle.c", "vpatch(rom, 0x0daa5, 62,")
        base = 0xDAB5   # the jsr at $D95E
        for floor in range(30):
            mem = bytearray(0x10000)
            mem[0xDAA5:0xDAA5 + len(code)] = code
            mem[0x45], mem[0x662F], mem[0xF461 + 7] = floor, 0xEE, 0x33
            cpu = call(mem, base, x=7)
            self.assertEqual(cpu.a, 0x33)
            self.assertEqual(mem[0x662F], 0xEE if floor in (2, 6) or floor >= 15 else 7, f"map {floor}")


if __name__ == "__main__":
    unittest.main()
