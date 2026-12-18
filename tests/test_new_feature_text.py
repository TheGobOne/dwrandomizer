"""ROM text and spoiler checks for the Gwaelin's Love replacements and torch crits (suite #277, #278, #281, #282).

- Archipelago with Open Charlock: Cantlin gives directions to the search spot (an AP check), not "go fight".
- Search spot in line with Tantegel: the Cantlin text and the spoiler name only the direction with a distance.
- Spoiler: Gwaelin's Love is not a key item when it is removed, and meta.torchCrits follows Torches in Battle.
"""
import glob
import importlib.util
import json
import os
import re
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM = os.environ.get("DWR_VANILLA", "C:/ROMs/Vanilla/Dragon Warrior.nes")
EXE = os.environ.get("DWR_EXE", os.path.join(ROOT, "build", "dwrandomizer" + (".exe" if os.name == "nt" else "")))
HAVE = all(os.path.exists(p) for p in (ROM, EXE))
if os.environ.get("DWR_REQUIRE_CLI") == "1" and not HAVE:
    raise SystemExit(f"test_new_feature_text: needs {ROM} and {EXE}")

_spec = importlib.util.spec_from_file_location("dwr_flags", os.path.join(ROOT, "archipelago", "dwr", "flags.py"))
F = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(F)

B32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"
# The user's test flags (Torches in Battle on, no Cursed Princess) with Torch and Fairy Water Crits,
# the DL2 Damage Box, Princess Coordinates and the X Search Spot on (byte 27 bits 0x1E; all 4 are off by default).
FLAGS = "IVIAAV2EKADEAMAACADQAEBWAAALACAAAAIBQAAAAAAB4"


def encode_flags(raw):
    raw = (list(raw) + [0] * 28)[:28]
    n = 45 if raw[27] & 0x0E else 44 if (raw[26] & 0x3F) or (raw[27] & 0xF0) else 42 if (raw[25] or raw[26]) else 40
    bits = "".join(format(b & 0xFF, "08b") for b in raw) + "0000"   # a 45 letter code ends with 1 pad bit
    return "".join(B32[int(bits[i * 5:i * 5 + 5], 2)] for i in range(n))


def parse_spoiler_json(html_path):
    html = open(html_path, encoding="utf-8").read()
    m = re.search(r"window\.DWR_SPOILER\s*=\s*(\{.*?\});\s*</script>", html, re.S)
    assert m, f"DWR_SPOILER JSON not found in {html_path}"
    return json.loads(m.group(1))


def patch_flags(base, edits):
    raw = (list(F.decode(base)) + [0] * 28)[:28]
    for i, mask, value in edits:
        raw[i] = (raw[i] & ~mask & 0xFF) | (value & mask)
    return encode_flags(raw)


def text(rom, at, n=75):
    out = ""
    for c in rom[0x10 + at:0x10 + at + n]:
        if c == 0xFC:
            break
        out += (str(c) if c < 10 else chr(ord("a") + c - 10) if c < 0x24 else chr(ord("A") + c - 0x24)
                if c < 0x3E else " " if c == 0x5F else ".")
    return out


def build(flags, seed, *extra):
    with tempfile.TemporaryDirectory(prefix="dwr_nft_") as d:
        r = subprocess.run([EXE, "--spoiler", "on", *extra, ROM, flags, str(seed), d], capture_output=True, text=True, timeout=120)
        assert r.returncode == 0, r.stdout + r.stderr
        rom = open(glob.glob(os.path.join(d, "*.nes"))[0], "rb").read()
        html = glob.glob(os.path.join(d, "*.html"))
        return rom, (parse_spoiler_json(html[0]) if html else None)


@unittest.skipUnless(HAVE, f"needs the CLI and {ROM}")
class NewFeatureText(unittest.TestCase):
    def test_ap_open_charlock_gives_directions(self):
        flags = patch_flags(FLAGS, [(7, 0x0C, 0x04)])        # Open Charlock on
        rom, _ = build(flags, 1, "--ap-slot", "Test")
        self.assertTrue(text(rom, 0xA242).startswith("From Tantegel Castle travel"), text(rom, 0xA242))

    def test_in_line_hint_names_1_direction(self):
        found = 0
        for seed in range(1, 300):
            rom, spoiler = build(FLAGS, seed)
            fx = rom[0x3C010:0x40010]                         # fixed bank (256 KB PRG)
            sx, sy, item = fx[0x2139], fx[0x213C], fx[0x213F]
            tx, ty = fx[0x33C8 + 13], fx[0x33C8 + 14]        # warp 4 (from): Tantegel's overworld tile
            if not item or (sx != tx and sy != ty):
                continue
            found += 1
            t = text(rom, 0xA242)
            self.assertRegex(t, r"^From Tantegel Castle travel [1-9]\d* leagues? to the (north|south|east|west)\. *$")
            hint = [s["tokenHint"] for s in spoiler["searches"] if s["map"] == 1][0] if spoiler else ""
            if spoiler:
                self.assertNotIn(",", hint, hint)
            if found == 2:
                break
        self.assertGreater(found, 0, "no seed in 1-299 has the spot in line with Tantegel")

    def test_cantlin_slot_is_71_bytes(self):
        """Every wording (1 or 2 directions, 1 or 3 digits, 1 league) fills the 71-byte slot and ends on $FC."""
        seen = set()
        for seed in range(1, 200):
            rom, _ = build(FLAGS, seed)
            self.assertEqual(rom[0x10 + 0xA242 + 71], 0xFC, f"seed {seed}: the terminator moved")
            t = text(rom, 0xA242).rstrip()
            seen.add(("and" in t, " 1 league " in t or " 1 league" in t, any(w.isdigit() and len(w) == 3 for w in t.split())))
            self.assertEqual(len(text(rom, 0xA242, 71)), 71)
        self.assertGreaterEqual(len(seen), 3, f"only {len(seen)} wordings seen")

    def test_torches_off_claims_no_slot(self):
        """Torches in Battle off: torch_crits() must not claim a far slot or write into TORCH_FAR, which is
        free space then (Run Bank's dots routine landed there and got a wrong branch, suite 2026-12-16)."""
        import re as _re
        h = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common", "expansion.h"), encoding="utf-8").read()
        roll = int(_re.search(r"#define TORCH_ROLL_B7 0x([0-9A-F]+)", h).group(1), 16)
        for flags, want in ((patch_flags(FLAGS, [(3, 0x0C, 0x00)]), False), (patch_flags(FLAGS, [(27, 0x10, 0)]), False),
                            (FLAGS, True)):
            rom, _ = build(flags, 808)
            b7 = rom[0x10 + 7 * 0x4000:0x10 + 8 * 0x4000]
            table = [b7[2 * i] | b7[2 * i + 1] << 8 for i in range(32)]
            self.assertEqual(roll in table, want, f"torch_roll in the far table with Torches {'on' if want else 'off'}")

    def test_spoiler_love_and_torch_crits(self):
        _, on = build(FLAGS, 7)
        self.assertTrue(on["meta"]["torchCrits"])
        _, nocrits = build(patch_flags(FLAGS, [(27, 0x10, 0)]), 7)   # Torch Crits off
        self.assertFalse(nocrits["meta"]["torchCrits"])
        self.assertNotIn("Gwaelin's Love", [k["item"] for k in on["keyItems"]])
        _, off = build(patch_flags(FLAGS, [(3, 0x0C, 0x00)]), 7)   # Torches in Battle off
        self.assertFalse(off["meta"]["torchCrits"])


    def test_new_flags_off_leave_the_code_out(self):
        """All 4 flags off (the default): torch_hit is jmp $E694 (its crit code freed), $E95D keeps the original
        lda $e2 : sec (no dl2_hit hook), and the idle call at $CB39 and the block draw at bank 0 $A9F8 keep their original bytes. The
        spoiler lists each flag as Off. With all 4 on, every one of those is patched."""
        import re as _re
        h = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common", "expansion.h"), encoding="utf-8").read()
        addr = lambda n: int(_re.search(n + r" = 0x([0-9A-F]+)", h).group(1), 16)
        fixed = lambda rom, cpu, n: rom[0x10 + 0x3C000 + cpu - 0xC000:0x10 + 0x3C000 + cpu - 0xC000 + n]
        names = ("Torch and Fairy Water Crits", "DL2 Damage Box", "Princess Coordinates", "X Search Spot")

        def listed(spoiler):
            found = {}
            def walk(v):
                if isinstance(v, dict):
                    if v.get("name") in names and "value" in v:
                        found[v["name"]] = v["value"]
                    for x in v.values():
                        walk(x)
                elif isinstance(v, list):
                    for x in v:
                        walk(x)
            walk(spoiler)
            return found

        rom, spoiler = build(patch_flags(FLAGS, [(27, 0x1E, 0)]), 12345)
        self.assertEqual(bytes(fixed(rom, addr("TORCH_HIT"), 3)), bytes([0x4C, 0x94, 0xE6]))
        self.assertEqual(bytes(fixed(rom, 0xE95D, 3)), bytes([0xA5, 0xE2, 0x38]))
        self.assertEqual(bytes(fixed(rom, 0xCB39, 4)), bytes([0x20, 0xF0, 0xC6, 0x00]))
        self.assertEqual(bytes(rom[0x10 + 0x29F8:0x10 + 0x29FC]), bytes([0xA6, 0x22, 0xA0, 0x00]))
        self.assertEqual(listed(spoiler), {n: "Off" for n in names})
        self.assertEqual(bytes(fixed(rom, 0xD3BC, 2)), bytes([0xA9, 0x08]))       # Gwaelin's Love kept: lda #8 at $D3BC

        for bit in (0x04, 0x02):                                                  # Princess Coordinates or X Search Spot alone
            rom, _ = build(patch_flags(FLAGS, [(27, 0x1E, bit)]), 12345)
            self.assertEqual(bytes(fixed(rom, 0xD3BC, 3)), bytes([0x4C, 0xEF, 0xD3]), f"bit {bit:#x}: Love not removed")

        rom, spoiler = build(FLAGS, 12345)
        self.assertNotEqual(bytes(fixed(rom, addr("TORCH_HIT"), 3)), bytes([0x4C, 0x94, 0xE6]))
        self.assertEqual(bytes(fixed(rom, 0xE95D, 3)), bytes([0x20, addr("DL2_HIT") & 0xFF, addr("DL2_HIT") >> 8]))
        self.assertNotEqual(bytes(fixed(rom, 0xCB39, 4)), bytes([0x20, 0xF0, 0xC6, 0x00]))
        self.assertNotEqual(bytes(rom[0x10 + 0x29F8:0x10 + 0x29FC]), bytes([0xA6, 0x22, 0xA0, 0x00]))
        self.assertEqual(listed(spoiler), {n: "On" for n in names})


if __name__ == "__main__":
    unittest.main()
