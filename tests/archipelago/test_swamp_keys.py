"""Swamp crossing key check: builds tests/c/swamp_keys_check.c against common/map.c with gcc and runs it.
No ROM needed, so CI runs it. DWR_MAP_C picks another map.c (used to show the test fails on the pre-fix code)."""
import glob
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GCC = shutil.which("gcc")


@unittest.skipUnless(GCC, "needs gcc")
class SwampKeys(unittest.TestCase):
    def test_swamp_keys(self):
        common = os.path.join(ROOT, "common")
        with tempfile.TemporaryDirectory() as d:
            inc = [common]
            alt = os.environ.get("DWR_MAP_C")
            if alt:   # the harness includes "map.c": put the other copy first on the include path
                shutil.copy(alt, os.path.join(d, "map.c"))
                inc.insert(0, d)
            exe = os.path.join(d, "swamp_keys_check.exe")
            sources = [f for f in glob.glob(os.path.join(common, "*.c")) if os.path.basename(f) != "map.c"]
            cmd = [GCC, "-std=gnu99", "-O0"] + [a for p in inc for a in ("-I", p)]
            run = subprocess.run(cmd + ["-o", exe, os.path.join(ROOT, "tests", "c", "swamp_keys_check.c")] + sources + ["-lm"],
                                 capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stderr[:2000])
            run = subprocess.run([exe], capture_output=True, text=True, timeout=60)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
