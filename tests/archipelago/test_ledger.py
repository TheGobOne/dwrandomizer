"""Placement ledger (G4): the DWR_LEDGER debug build must stop on a bad layout and pass a good one.

Builds tests/c/ledger_check.c with gcc and -DDWR_LEDGER (no ROM needed). Skips without gcc.
"""
import glob
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GCC = shutil.which("gcc")


@unittest.skipUnless(GCC, "needs gcc")
class Ledger(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.mkdtemp()
        cls.exe = os.path.join(cls.dir, "ledger_check.exe")
        sources = [f for f in glob.glob(os.path.join(ROOT, "common", "*.c")) if os.path.basename(f) != "dwr.c"]
        run = subprocess.run([GCC, "-std=gnu99", "-O0", "-DDWR_LEDGER", "-I", os.path.join(ROOT, "common"),
                              "-o", cls.exe, os.path.join(ROOT, "tests", "c", "ledger_check.c")] + sources + ["-lm"],
                             capture_output=True, text=True)
        if run.returncode:
            raise RuntimeError(run.stderr[:2000])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.dir, ignore_errors=True)

    def run_mode(self, mode):
        return subprocess.run([self.exe, mode], capture_output=True, text=True, timeout=30)

    def test_good_layout_passes(self):
        run = self.run_mode("ok")
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)

    def test_overlap_stops_the_build(self):
        run = self.run_mode("overlap")
        self.assertNotEqual(run.returncode, 0)
        self.assertIn("Ledger:", run.stdout + run.stderr)

    def test_code_ending_in_ff_stops_the_build(self):
        run = self.run_mode("ffend")
        self.assertNotEqual(run.returncode, 0)
        self.assertIn("Ledger:", run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
