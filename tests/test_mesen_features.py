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
# fast text, Torches in Battle, Gwaelin's Love removed, and Torch Crits, the DL2 Damage Box, Princess Coordinates and
# the X Search Spot on (byte 27 bits 0x1E; all 4 are off by default). OFF is the same with those 4 off.
FLAGS = "IVIAAV2EKADEAMAACADQAEBWAAALACAAAAIBQAAAAAAB4"
OFF = "IVIAAV2EKADEAMAACADQAEBWAAALACAAAAIBQAAA"
# Gob Standard with Torches in Battle off: its freed room holds other code (Run Bank's dots routine), which
# torch_crits() once patched, resetting the game at the 1st fight
NO_TORCH = "IVIAAESEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QW"
SEED = "12345"
XS_SEEDS = ["12345", "1", "2", "3", "4"]   # spots on a coast block some sides; together these reach all 4
MDIR = os.path.join(ROOT, "tests", "mesen")
HAVE = all(os.path.exists(p) for p in (MESEN, ROM, EXE))
if HAVE:   # a CLI older than its sources would test old code
    # generated headers that a build rewrites in place (same content, newer time) do not count as sources
    GENERATED = {"spoiler_template.h", "themes_data.h", "credit_music.c", "theme_sfx_data.h"}
    newest = max(os.path.getmtime(f) for d in ("common", "expansion") for f in glob.glob(os.path.join(ROOT, d, "*.[ch]"))
                 if os.path.basename(f) not in GENERATED)
    if os.path.getmtime(EXE) < newest:
        raise SystemExit(f"test_mesen_features: {EXE} is older than common/ or expansion/ sources; rebuild it first")
if os.environ.get("DWR_REQUIRE_CLI") == "1" and not HAVE:
    raise SystemExit(f"test_mesen_features: needs {MESEN}, {ROM} and {EXE}")


B32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"


def with_bits(code, *bits):
    """code with each (byte, clear, set) applied; flag strings are base32 of the flag bytes, padded to 28."""
    v = "".join(format(B32.index(c), "05b") for c in code).ljust(28 * 8, "0")
    raw = [int(v[i * 8:i * 8 + 8], 2) for i in range(28)]
    for b, clear, set_ in bits:
        raw[b] = (raw[b] & ~clear & 0xFF) | set_
    n = 45 if raw[27] & 0x0E else 44 if (raw[26] & 0x3F) or (raw[27] & 0xF0) else 42 if (raw[25] or raw[26]) else 40
    v = "".join(format(x, "08b") for x in raw) + "0000"   # a 45 letter code ends with 1 pad bit
    return "".join(B32[int(v[i * 5:i * 5 + 5], 2)] for i in range(n))


def torch_hit(name="TORCH_HIT"):
    h = open(os.path.join(ROOT, "common", "expansion.h"), encoding="utf-8").read()
    return re.search(name + r" = 0x([0-9A-F]+)", h).group(1)


RUNS = [("torch_crit.lua", {"T_ITEM": "1", "T_CRIT": "1"}), ("torch_crit.lua", {"T_ITEM": "1", "T_CRIT": "0"}),
        ("torch_crit.lua", {"T_ITEM": "2", "T_CRIT": "1"}), ("torch_crit.lua", {"T_ITEM": "2", "T_CRIT": "0"}),
        ("torch_crit.lua", {"T_ITEM": "2", "T_CRIT": "0", "T_SLIME": "1"}),
        ("torch_crit.lua", {"T_ITEM": "1", "T_CRIT": "1", "T_SLIME": "1"}),
        ("torch_crit.lua", {"T_ITEM": "1", "T_CRIT": "0", "T_SLIME": "1", "T_MISS": "1"}),
        ("torch_crit.lua", {"T_ITEM": "2", "T_CRIT": "0", "T_SLIME": "1", "T_MISS": "1"}),
        ("dl2_box.lua", {}), ("dl2_box.lua", {"T_END": "win"}), ("dl2_box.lua", {"SEED": "dd1"}),
        ("dl2_box.lua", {"T_END": "run"}),
        ("pc_box.lua", {"T_RET": "1"}), ("pc_box.lua", {"T_RET": "0"}), ("ap_mail.lua", {"SEED": "ap1"})] + \
       [(s, {"T_RET": "1", "SEED": k}) for k in ("z2_1", "ap1") for s in ("pc_box.lua", "x_spot.lua")] + \
       [("x_spot.lua", {"T_RET": r, "SEED": s}) for s in XS_SEEDS for r in ("1", "0")] + \
       [("npc_settle.lua", {"SEED": "tg", **v}) for v in ({}, {"T_VANILLA": "start"}, {"T_VANILLA": "end"})] + \
       [("battle.lua", {"T_HOLD": "400", "SEED": "notorch" + s}) for s in ("1", "2")] + \
       [("torch_crit.lua", {"T_ITEM": i, "T_CRIT": "1", "SEED": "off", "T_OFF": "1"}) for i in ("1", "2")] + \
       [("dl2_box.lua", {"SEED": "off", "T_OFF": "1"}), ("pc_box.lua", {"T_RET": "1", "SEED": "off", "T_OFF": "1"}),
        ("x_spot.lua", {"T_RET": "1", "SEED": "off", "T_OFF": "1"}), ("battle.lua", {"T_HOLD": "400", "SEED": "off"})]


@unittest.skipUnless(HAVE, f"needs {MESEN}, {ROM} and {EXE}")
class MesenFeatures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="dwr_mf_")
        cls.ow = {seed: cls.make(seed) for seed in sorted(set([SEED] + XS_SEEDS))}
        cls.ow.update({"notorch" + s: cls.make(s, NO_TORCH, "notorch") for s in ("1", "2")})
        cls.ow["off"] = cls.make(SEED, OFF, "off")                                       # the 4 new flags off
        cls.ow["z2_1"] = cls.make("1", with_bits(FLAGS, (0, 0x03, 0), (26, 0, 0x10)), "z2_", want="drawing the zelda ii map")   # Random Map off, Zelda II map on
        cls.ow["ap1"] = cls.make("1", FLAGS, "ap", ["--ap-slot", "Tester"])              # Archipelago ROM
        cls.ow["tg"] = os.path.join(os.path.dirname(cls.make(SEED, with_bits(FLAGS, (13, 0x03, 0x01)), "tg")), "tantegel.nes")   # Treasure Guards on, throne room stairs to Tantegel
        shutil.copy(glob.glob(os.path.join(os.path.dirname(cls.ow["tg"]), "DWR*.nes"))[0], cls.ow["tg"])
        cls.ow["dd1"] = cls.make("1", with_bits(FLAGS, (11, 0x02, 0), (16, 0x0C, 0x04)), "dd", want="disguised as")   # Free Charlock off, Disguised DL on

    @classmethod
    def make(cls, seed, flags=FLAGS, tag="", pre=(), want=None):
        d = os.path.join(cls.tmp, tag + "seed" + seed)
        os.makedirs(d)
        out = subprocess.run([EXE, *pre, "--spoiler", "on", ROM, flags, seed, d], capture_output=True, text=True, timeout=120)
        assert out.returncode == 0, out.stdout + out.stderr
        assert ("torches and fairy water" in out.stdout.lower()) == (flags != NO_TORCH), "Torches in Battle flag not as expected"
        if want:   # the flag the build is for must survive the flag rules: look for it in the log or the spoiler
            page = open(glob.glob(os.path.join(d, "*.spoiler.html"))[0], encoding="utf-8").read().lower()
            assert want in out.stdout.lower() + page, f"{tag}: '{want}' not in the log or spoiler; a flag rule turned it off"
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
        e = dict(os.environ, T_DIR=MDIR.replace("\\", "/"), T_OUT=out.replace("\\", "/"), T_HIT=torch_hit(), T_ATK=torch_hit("INC_ATTACK_QUIET"), T_BAD_ATK=torch_hit("INC_ATTACK_CTR"), T_DL2=torch_hit("DL2_FAR"), **env)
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
                     and "_off_" not in n
                     for line in log if ": walked" in line}
            if any("x_spot" in r[0] for _, r in runs):
                missing = {"east", "west", "south", "north"} - sides
                if missing:
                    bad.append(f"x_spot T_RET={ret}: no seed walked in from {sorted(missing)}")
        self.assertEqual(bad, [], "\n".join(bad))


if __name__ == "__main__":
    unittest.main()
