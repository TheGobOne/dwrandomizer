"""The CLI's own song picks (--music) and the site's picks (site/index.html chosenPack, run by tests/music_picks.mjs)
must give the same ROM for the same pack and seed, with and without Skip Original Credits. The 1.8 bug hunt found
them disagreeing on grouped songs and on a pattern with 256 rows; this fails on that kind of drift.

Needs node, the CLI, the vanilla ROM and a music pack, so CI skips it. DWR_MUSIC_PACK picks the pack (default:
Master (All).json5 in C:/ROMs/JSON5 Music), DWR_EXE the CLI, DWR_VANILLA the ROM; DWR_REQUIRE_CLI=1 fails instead of skipping.
"""
import concurrent.futures as cf
import hashlib
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.environ.get("DWR_EXE") or next((p for p in (os.path.join(ROOT, "build", "dwrandomizer.exe"), os.path.join(ROOT, "build", "dwrandomizer")) if os.path.exists(p)), "")
ROM = os.environ.get("DWR_VANILLA") or next((p for p in ("C:/ROMs/Vanilla/Dragon Warrior.nes", "C:/ROMs/vanilla/Dragon Warrior.nes") if os.path.exists(p)), "")
PACK = os.environ.get("DWR_MUSIC_PACK") or next((p for p in ("C:/ROMs/JSON5 Music/Master (All).json5", "C:/ROMs/JSON5 Music/Master (DWR).json5") if os.path.exists(p)), "")
NODE = shutil.which("node")
FLAGS = "IVIAAFSEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QX4"
SEEDS = ["1001", "1002", "1003", "1004", "1005", "1006"]
HAVE = bool(NODE and os.path.exists(EXE) and os.path.exists(ROM) and os.path.exists(PACK))
if os.environ.get("DWR_REQUIRE_CLI") == "1" and not HAVE:
    raise SystemExit("test_music_pick_parity: needs node, the CLI, the vanilla ROM and a music pack")


def build(args, seed, out):
    os.makedirs(out)
    run = subprocess.run([EXE] + args + [ROM, FLAGS, seed, "Loto", out], capture_output=True, text=True, timeout=120)
    roms = [f for f in os.listdir(out) if f.lower().endswith(".nes")]
    if run.returncode or len(roms) != 1:
        return "build failed: " + (run.stdout + run.stderr)[-300:]
    with open(os.path.join(out, roms[0]), "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


@unittest.skipUnless(HAVE, "needs node, the CLI, the vanilla ROM and a music pack (C:/ROMs/JSON5 Music)")
class MusicPickParity(unittest.TestCase):
    def check(self, skip):
        with tempfile.TemporaryDirectory() as work:
            picks = os.path.join(work, "picks")
            os.makedirs(picks)
            node = subprocess.run([NODE, os.path.join(ROOT, "tests", "archipelago", "music_picks.mjs"), PACK, picks, "1" if skip else "0"] + SEEDS,
                                  capture_output=True, text=True, timeout=120)
            self.assertEqual(node.returncode, 0, node.stdout + node.stderr)
            extra = ["--original-credits", "off"] if skip else []
            jobs = {}
            with cf.ThreadPoolExecutor(6) as ex:
                for seed in SEEDS:
                    jobs[seed] = (ex.submit(build, extra + ["--music", PACK], seed, os.path.join(work, "cli" + seed)),
                                  ex.submit(build, extra + ["--music-exact", os.path.join(picks, "picks_" + seed + ".json5")], seed,
                                            os.path.join(work, "site" + seed)))
            for seed, (cli, site) in jobs.items():
                self.assertEqual(cli.result(), site.result(), f"seed {seed}: the CLI and the site pick different songs (skip credits {skip})")

    def test_same_picks(self):
        self.check(False)

    def test_same_picks_with_skip_credits(self):
        self.check(True)


if __name__ == "__main__":
    unittest.main()
