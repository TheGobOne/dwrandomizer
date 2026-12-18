"""Flag normalization parity: the APWorld's unknown_values() and the C builder's dwr_normalize_flags() must agree on
which dropdown values no option uses. The CLI prints "Fixed flag code: ..." when dwr_normalize_flags changed a value.

Builds tests/c/normalize_check.c with gcc (no ROM needed, so CI runs it). Without gcc it uses build/dwrandomizer.exe
(or build/dwrandomizer) and the vanilla ROM at C:/ROMs/vanilla/Dragon Warrior.nes, and skips without them.
Site parity (G1): tests/archipelago/site_normalize.mjs runs the site's State.setFlags and State.flags in node on the same CASES, and
the site must flag the same codes as odd and build the same fixed code as C. Skips without node.
"""
import glob
import importlib.util
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# flags.py only needs typing, so it loads on its own without an Archipelago install.
_spec = importlib.util.spec_from_file_location("dwr_flags", os.path.join(ROOT, "archipelago", "dwr", "flags.py"))
F = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(F)

# DWR_EXE picks another CLI, as in tests/site_parity.mjs.
EXE = os.environ.get("DWR_EXE") or next((p for p in (os.path.join(ROOT, "build", "dwrandomizer.exe"), os.path.join(ROOT, "build", "dwrandomizer"))
            if os.path.exists(p)), None)
ROM = os.environ.get("DWR_VANILLA", "C:/ROMs/vanilla/Dragon Warrior.nes")
BASE = "IVIAAFSEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QX4"   # Gob Standard

# (label, byte, mask, value): the value is written into the masked bits of the byte.
CASES = [
    ("Build Options 4", 24, 0x1C, 4 << 2), ("Build Options 5", 24, 0x1C, 5 << 2), ("Build Options 7", 24, 0x1C, 7 << 2),
    ("Run Mechanics 4", 21, 0xE0, 4 << 5), ("Run Mechanics 5", 21, 0xE0, 5 << 5), ("Run Mechanics 6", 21, 0xE0, 6 << 5),
    ("Run Mechanics 7", 21, 0xE0, 7 << 5),
    ("Gold Chest 5", 21, 0x1C, 5 << 2), ("Gold Chest 6", 21, 0x1C, 6 << 2), ("Gold Chest 7", 21, 0x1C, 7 << 2),
    ("Leveling Speed 2", 13, 0x30, 0x20), ("Leveling Speed 3", 13, 0x30, 0x30),
    ("Crit Chance 6", 17, 0x70, 0x60), ("Crit Chance 7", 17, 0x70, 0x70),
    ("No Sword in Charlock 3", 27, 0xC0, 0xC0),
    ("Summer Sale 2", 13, 0x0C, 0x08), ("Summer Sale 3", 13, 0x0C, 0x0C),
    ("Byte 27 spare bit", 27, 0x01, 0x01),
    ("Biome 0x02", 2, 0x33, 0x02), ("Biome 0x22", 2, 0x33, 0x22),
    ("Biome byte 25 = 13", 25, 0xFF, 13), ("Biome byte 25 = 12", 25, 0xFF, 12),
    ("Map Shuffle 3 (invalid)", 26, 0x0C, 0x0C),
    ("Map Shuffle with Generated Map", 26, 0x0C, 0x04),
    ("Lock Tantegel with Generated Map", 26, 0x02, 0x02),
    ("Z2 Map with Generated Map", 26, 0x10, 0x10),
]

# Cross-flag rules (G1): each case is several (byte, mask, value) writes. dwr_normalize_flags and the site's DEPENDS
# listeners must clear or force the same flags. Only the codes are compared: the site does not call a clear odd.
CROSS = [
    ("Free Charlock clears Easy Charlock", [(11, 0x02, 0x02), (10, 0xC0, 0x40)]),
    ("Free Charlock forces No Sword and No Armor", [(11, 0x02, 0x02), (27, 0xC0, 0x00), (10, 0x30, 0x00)]),
    ("Run Mechanics clears Easy Charlock", [(21, 0xE0, 1 << 5), (10, 0xC0, 0x40)]),
]


def with_value(code, index, mask, value):
    """The code with the masked bits of one flag byte set to value. Byte 25 is cleared for the Biome cases, so the
    pattern in byte 2 is the one that counts."""
    bits = [(F.BASE32.find(c) >> (4 - k)) & 1 for c in code for k in range(5)]
    def put(i, m, v):
        for bit in range(8):
            if m & (0x80 >> bit):
                bits[i * 8 + bit] = 1 if v & (0x80 >> bit) else 0
    bits += [0] * (-len(bits) % 5)
    while len(bits) < (index + 1) * 8:   # byte 27 is past the end of a 44 letter code
        bits += [0] * 5
    put(index, mask, value)
    if index == 2:
        put(25, 0xFF, 0)
    # A 44 letter code holds 220 bits, a 45 letter one (the low bits of byte 27) 225; the padding is zero past them.
    del bits[max(225 if index == 27 and mask & 0x0F else 220, len(code) * 5):]
    return "".join(F.BASE32[int("".join(map(str, bits[i:i + 5])), 2)] for i in range(0, len(bits), 5))


GCC = shutil.which("gcc")
# Set DWR_REQUIRE_CLI=1 to fail instead of skip when neither gcc nor the CLI and the ROM are there.
HAVE = bool(GCC) or (bool(EXE) and os.path.exists(ROM))
if not HAVE and os.environ.get("DWR_REQUIRE_CLI"):
    raise RuntimeError(f"normalize parity needs gcc, or the built CLI and {ROM}")


@unittest.skipUnless(HAVE, f"needs gcc, or build/dwrandomizer and the vanilla ROM at {ROM}")
class NormalizeParity(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.mkdtemp()
        cls.harness = None
        if GCC:
            exe = os.path.join(cls.dir, "normalize_check.exe")
            sources = [f for f in glob.glob(os.path.join(ROOT, "common", "*.c")) if os.path.basename(f) != "dwr.c"]
            run = subprocess.run([GCC, "-std=gnu99", "-O0", "-I", os.path.join(ROOT, "common"), "-o", exe,
                                  os.path.join(ROOT, "tests", "c", "normalize_check.c")] + sources + ["-lm"],
                                 capture_output=True, text=True)
            if run.returncode:
                raise RuntimeError(run.stderr[:2000])
            cls.harness = exe

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.dir, ignore_errors=True)

    def cli(self, code):
        """The repaired code when dwr_normalize_flags changed a value, else None."""
        if self.harness:
            run = subprocess.run([self.harness, code], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stderr[-300:])
            odd, fixed = run.stdout.strip().splitlines()[-1].split()
            return fixed if odd == "1" else None
        with tempfile.TemporaryDirectory() as out:
            run = subprocess.run([EXE, ROM, code, "1", "Loto", out], capture_output=True, text=True, timeout=120)
        self.assertEqual(run.returncode, 0, f"the CLI failed on {code}: {run.stderr.strip()[-300:]}")
        m = re.search(r"Fixed flag code[^:]*: (\S+)", run.stdout)
        return m.group(1) if m else None

    def test_free_charlock_clears_what_ap_allows(self):
        """flags.FREE_CHARLOCK_CLEARS lists the flags unsupported() lets through with Free Charlock: C must clear them."""
        code = with_value(BASE, 11, 0x02, 0x02)
        for name, index, mask, on, _ in F.UNSUPPORTED:
            if name not in F.FREE_CHARLOCK_CLEARS:
                continue
            with self.subTest(name):
                both = with_value(code, index, mask, on)
                self.assertEqual(F.unsupported(both), [])
                if not self.harness:
                    self.skipTest("needs gcc: Free Charlock clears bytes without a Fixed flag code line")
                run = subprocess.run([self.harness, both], capture_output=True, text=True, timeout=30)
                fixed = run.stdout.strip().splitlines()[-1].split()[1]
                self.assertFalse(F.decode(fixed)[index] & mask, f"C kept {name} on beside Free Charlock")

    def test_cases_agree(self):
        for label, index, mask, value in CASES:
            with self.subTest(label):
                code = with_value(BASE, index, mask, value)
                py_odd = bool(F.unknown_values(code))
                fixed = self.cli(code)
                self.assertEqual(py_odd, fixed is not None, f"{label}: Python says odd={py_odd}, C fixed={fixed}")
                if fixed:
                    self.assertEqual(F.unknown_values(fixed), [], f"{label}: the fixed code {fixed} still has odd values")

    @unittest.skipUnless(shutil.which("node"), "needs node for the site half")
    def test_site_agrees_with_c(self):
        """The site's decode flags the same CASES as odd and repairs them to the same code as dwr_normalize_flags."""
        if not self.harness:
            self.skipTest("needs gcc for the C harness")
        codes = [BASE] + [with_value(BASE, index, mask, value) for _, index, mask, value in CASES]
        run = subprocess.run(["node", os.path.join(ROOT, "tests", "archipelago", "site_normalize.mjs")] + codes,
                             capture_output=True, text=True, timeout=60)
        self.assertEqual(run.returncode, 0, run.stderr[-500:])
        site = [line.split() for line in run.stdout.strip().splitlines()]
        self.assertEqual(len(site), len(codes))
        for label, code, (s_odd, s_code) in zip(["Gob Standard"] + [c[0] for c in CASES], codes, site):
            with self.subTest(label):
                c = subprocess.run([self.harness, code], capture_output=True, text=True, timeout=30)
                c_odd, c_code = c.stdout.strip().splitlines()[-1].split()
                self.assertEqual(s_odd, c_odd, f"{label}: site odd={s_odd}, C odd={c_odd} for {code}")
                self.assertEqual(s_code, c_code, f"{label}: site builds {s_code}, C builds {c_code} from {code}")

    @unittest.skipUnless(shutil.which("node"), "needs node for the site half")
    def test_site_cross_flags_agree_with_c(self):
        """The site's DEPENDS listeners clear and force the same flags as dwr_normalize_flags."""
        if not self.harness:
            self.skipTest("needs gcc for the C harness")
        codes = []
        for _, writes in CROSS:
            code = BASE
            for index, mask, value in writes:
                code = with_value(code, index, mask, value)
            codes.append(code)
        run = subprocess.run(["node", os.path.join(ROOT, "tests", "archipelago", "site_normalize.mjs")] + codes,
                             capture_output=True, text=True, timeout=60)
        self.assertEqual(run.returncode, 0, run.stderr[-500:])
        site = [line.split()[1] for line in run.stdout.strip().splitlines()]
        for (label, _), code, s_code in zip(CROSS, codes, site):
            with self.subTest(label):
                c = subprocess.run([self.harness, code], capture_output=True, text=True, timeout=30)
                c_code = c.stdout.strip().splitlines()[-1].split()[1]
                self.assertNotEqual(c_code, code, f"{label}: C changed nothing, so the case tests nothing")
                self.assertEqual(s_code, c_code, f"{label}: site builds {s_code}, C builds {c_code} from {code}")


if __name__ == "__main__":
    unittest.main()
