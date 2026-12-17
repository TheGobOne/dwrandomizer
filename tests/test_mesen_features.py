"""Mesen runs of the Gwaelin's Love replacements and the battle extras: torch and Fairy Water crits through
the bank 7 far call, the DL2 damage box, Princess Coordinates and the X Search Spot (tests/mesen/*.lua).

Builds 1 ROM with the user's test flags from the vanilla ROM, makes the "overworld" test ROM, and runs each
script headless in parallel. Skips without Mesen, the CLI or the vanilla ROM (DWR_REQUIRE_CLI=1 fails instead).
"""
import concurrent.futures
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MESEN = os.environ.get("DWR_MESEN", "C:/ROMs/Mesen/Mesen.exe")
ROM = os.environ.get("DWR_VANILLA", "C:/ROMs/Vanilla/Dragon Warrior.nes")
EXE = os.environ.get("DWR_EXE", os.path.join(ROOT, "build", "dwrandomizer" + (".exe" if os.name == "nt" else "")))
FLAGS = "IVIAAV2EKADEAMAACADQAEBWAAALACAAAAIBQAAA"   # fast text, Torches in Battle, Gwaelin's Love removed
# Gob Standard with Torches in Battle off: its freed room holds other code (Run Bank's dots routine), which
# torch_crits() once patched, resetting the game at the 1st fight
NO_TORCH = "IVIAAESEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QW"
SEED = "12345"
XS_SEEDS = ["12345", "1", "2", "3", "4"]   # spots on a coast block some sides; together these reach all 4
MDIR = os.path.join(ROOT, "tests", "mesen")
HAVE = all(os.path.exists(p) for p in (MESEN, ROM, EXE))
if HAVE:   # a CLI older than its sources would test old code
    newest = max(os.path.getmtime(f) for d in ("common", "expansion") for f in glob.glob(os.path.join(ROOT, d, "*.[ch]")))
    if os.path.getmtime(EXE) < newest:
        raise SystemExit(f"test_mesen_features: {EXE} is older than common/ or expansion/ sources; rebuild it first")
if os.environ.get("DWR_REQUIRE_CLI") == "1" and not HAVE:
    raise SystemExit(f"test_mesen_features: needs {MESEN}, {ROM} and {EXE}")


def torch_hit(name="TORCH_HIT"):
    h = open(os.path.join(ROOT, "common", "expansion.h"), encoding="utf-8").read()
    return re.search(name + r" = 0x([0-9A-F]+)", h).group(1)


RUNS = [("torch_crit.lua", {"T_ITEM": "1", "T_CRIT": "1"}), ("torch_crit.lua", {"T_ITEM": "1", "T_CRIT": "0"}),
        ("torch_crit.lua", {"T_ITEM": "2", "T_CRIT": "1"}), ("torch_crit.lua", {"T_ITEM": "2", "T_CRIT": "0"}),
        ("dl2_box.lua", {}), ("pc_box.lua", {"T_RET": "1"}), ("pc_box.lua", {"T_RET": "0"})] + \
       [("x_spot.lua", {"T_RET": r, "SEED": s}) for s in XS_SEEDS for r in ("1", "0")] + \
       [("battle.lua", {"T_HOLD": "400", "SEED": "notorch" + s}) for s in ("1", "2")]


@unittest.skipUnless(HAVE, f"needs {MESEN}, {ROM} and {EXE}")
class MesenFeatures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="dwr_mf_")
        cls.ow = {seed: cls.make(seed) for seed in sorted(set([SEED] + XS_SEEDS))}
        cls.ow.update({"notorch" + s: cls.make(s, NO_TORCH, "notorch") for s in ("1", "2")})

    @classmethod
    def make(cls, seed, flags=FLAGS, tag=""):
        d = os.path.join(cls.tmp, tag + "seed" + seed)
        os.makedirs(d)
        out = subprocess.run([EXE, ROM, flags, seed, d], capture_output=True, text=True, timeout=120)
        assert out.returncode == 0, out.stdout + out.stderr
        assert ("torches and fairy water" in out.stdout.lower()) == (flags == FLAGS), "Torches in Battle flag not as expected"
        ow = os.path.join(d, "ow.nes")
        subprocess.run([sys.executable, os.path.join(MDIR, "make_test_rom.py"), "rom", glob.glob(os.path.join(d, "DWR*.nes"))[0],
                        ow, "overworld"], check=True, capture_output=True)
        return ow

    @classmethod
    def tearDownClass(cls):
        if os.environ.get("DWR_KEEP") != "1":                  # DWR_KEEP=1 keeps the logs and screenshots
            shutil.rmtree(cls.tmp, ignore_errors=True)
        else:
            print("kept", cls.tmp)

    def run_one(self, i, script, env):
        name = f"{i}_{script[:-4]}_" + "_".join(env.values())
        out = os.path.join(self.tmp, name)
        os.makedirs(out)
        rom = os.path.join(self.tmp, f"mf{i}.nes")             # 1 ROM name per run: Mesen keeps a save per name
        shutil.copy(self.ow[env.get("SEED", SEED)], rom)
        e = dict(os.environ, T_DIR=MDIR.replace("\\", "/"), T_OUT=out.replace("\\", "/"), T_HIT=torch_hit(), T_ATK=torch_hit("INC_ATTACK_CTR"), **env)
        r = subprocess.run([MESEN, "--testrunner", rom, os.path.join(MDIR, script)], env=e,
                           capture_output=True, timeout=900)
        log = open(os.path.join(out, "log.txt"), encoding="utf-8").read() if os.path.exists(os.path.join(out, "log.txt")) else ""
        return name, r.returncode, log.strip().splitlines() or ["no log"]

    def test_features(self):
        with concurrent.futures.ThreadPoolExecutor(max_workers=min(len(RUNS), os.cpu_count() or 4)) as pool:
            only = os.environ.get("DWR_MF_ONLY", "")             # e.g. "pc_box,x_spot" runs only those scripts
            runs = [(i, r) for i, r in enumerate(RUNS) if not only or r[0][:-4] in only.split(",")]
            results = list(pool.map(lambda a: self.run_one(a[0], *a[1]), runs))
        bad = [f"{n}: exit {rc}, {log[-1]}" for n, rc, log in results if rc]
        for n, rc, log in results:
            print(f"{'ok  ' if rc == 0 else 'FAIL'} {n}: {log[-1]}")
        # every side the X Search Spot can scroll in from was walked on at least 1 seed, with and without Gwaelin
        for ret in ("1", "0"):
            sides = {line.split(":")[0] for n, rc, log in results if n.startswith(tuple(f"{i}_x_spot_{ret}_" for i in range(99)))
                     for line in log if ": walked" in line}
            if any("x_spot" in r[0] for _, r in runs):
                missing = {"east", "west", "south", "north"} - sides
                if missing:
                    bad.append(f"x_spot T_RET={ret}: no seed walked in from {sorted(missing)}")
        self.assertEqual(bad, [], "\n".join(bad))


if __name__ == "__main__":
    unittest.main()
