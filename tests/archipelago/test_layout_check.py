"""Layout check (1.8 guardrail "a later pass re-checks what earlier passes built"): a debug build with -DDWR_LEDGER
stops on a layout where a chest sits at (0, 0), 2 chests share (x, y), repel_table differs from an enemy's strength, or
a warp into or out of a cave floor is not on a stairs tile, a stairs tile in a town, castle or cave has no warp
leaving from it or landing on it, or the weak monster Random Enemy Stats leaves in an early zone pays more than its
XP cap under Normalized XP/Gold (layout_check in common/dwr.c). This builds that CLI and runs it over many seeds of the
flag mixes that move chests, stairs, dungeons and enemy stats.

Each check was seen firing by breaking the code it guards: the repel update in chaos.c (88 of 210 builds stopped), the
chest re-roll in dungeon_maps.c (53 of 210) and a stairs tile set to brick by hand. The stairs with no warp check was
seen firing by putting back the Warp 37 clear in chests.c (before 1.8.2 it left the new throne room stairs with no warp),
and the weak monster check by letting Normalized XP/Gold overwrite it again (about half the seeds stopped).

Needs gcc, the vanilla ROM and a few seconds, so CI skips it (DWR_REQUIRE_CLI=1 fails instead of skipping).
"""
import concurrent.futures as cf
import glob
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GCC = shutil.which("gcc")
ROM = os.environ.get("DWR_VANILLA") or next((p for p in ("C:/ROMs/Vanilla/Dragon Warrior.nes", "C:/ROMs/vanilla/Dragon Warrior.nes") if os.path.exists(p)), "")
HAVE = bool(GCC and os.path.exists(ROM))
if os.environ.get("DWR_REQUIRE_CLI") == "1" and not HAVE:
    raise SystemExit("test_layout_check: needs gcc and the vanilla ROM")

B32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"
BASE = "IVIAAVCEKACAAAAAAAAAAEAUAAQBAAAAABYCAAAA"


def with_bits(*specs):
    """BASE with each (byte, mask, value) applied: Random Chest Locations 0x30 of byte 0, Stair Shuffle 0x0c of byte 2,
    Random Enemy Stats 0x0c of byte 5, Rotate Dungeons 0x0c of byte 10."""
    bits = "".join(format(B32.index(c), "05b") for c in BASE)
    raw = [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]
    for byte, mask, value in specs:
        raw[byte] = (raw[byte] & ~mask & 0xFF) | value
    bits = "".join(format(b, "08b") for b in raw) + "0000"
    return "".join(B32[int(bits[i:i + 5], 2)] for i in range(0, len(BASE) * 5, 5))


MIXES = {
    "vanilla": BASE,
    "everything": with_bits((0, 0x30, 0x10), (2, 0x0c, 0x04), (5, 0x0c, 0x04), (10, 0x0c, 0x04)),
    "everything 2": with_bits((0, 0x30, 0x20), (2, 0x0c, 0x08), (5, 0x0c, 0x0c), (10, 0x0c, 0x08)),
    "stairs": with_bits((2, 0x0c, 0x04)),
    "chests": with_bits((0, 0x30, 0x10)),
    "rotation": with_bits((10, 0x0c, 0x04)),
    "enemy stats": with_bits((5, 0x0c, 0x0c)),
    "weak monster xp": "EEKQIVCECUAEQICVCIBABFIUABQBAAAACBZCUAAQBAQWU",   # Random Enemy Stats and Normalized XP/Gold
}
SEEDS = 12


@unittest.skipUnless(HAVE, "needs gcc and the vanilla ROM")
class LayoutCheck(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.mkdtemp()
        cls.exe = os.path.join(cls.dir, "dwr_layout.exe")
        sources = glob.glob(os.path.join(ROOT, "common", "*.c")) + [os.path.join(ROOT, "cli", "main.c")]
        run = subprocess.run([GCC, "-std=gnu99", "-O1", "-w", "-DDWR_LEDGER", "-I", os.path.join(ROOT, "common"), "-o", cls.exe] + sources + ["-lm"],
                             capture_output=True, text=True)
        if run.returncode:
            raise RuntimeError(run.stderr[:2000])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.dir, ignore_errors=True)

    def build(self, job):
        mix, seed = job
        out = tempfile.mkdtemp(dir=self.dir)
        run = subprocess.run([self.exe, ROM, MIXES[mix], str(1000 + seed), "Loto", out], capture_output=True, text=True, timeout=120)
        text = run.stdout + run.stderr
        problem = next((l for l in text.splitlines() if "Layout:" in l or "Ledger:" in l), "" if run.returncode == 0 else "exit " + str(run.returncode))
        return f"{mix}, seed {1000 + seed}: {problem}" if problem else ""

    def test_no_layout_breaks(self):
        with cf.ThreadPoolExecutor(6) as ex:
            bad = [r for r in ex.map(self.build, [(m, s) for m in MIXES for s in range(SEEDS)]) if r]
        self.assertEqual(bad, [])


if __name__ == "__main__":
    unittest.main()
