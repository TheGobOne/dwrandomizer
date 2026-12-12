"""The flags the APWorld rejects (archipelago/dwr/flags.py) and the site's Archipelago line
(AP_REJECT in site/index.html) must name the same options with the same bits.

Run from the repo root:  python -m unittest tests/archipelago/test_flags.py
"""
import importlib.util
import json
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
spec = importlib.util.spec_from_file_location("dwr_flags", os.path.join(ROOT, "archipelago", "dwr", "flags.py"))
flags = importlib.util.module_from_spec(spec)
spec.loader.exec_module(flags)
SITE = open(os.path.join(ROOT, "site", "index.html"), encoding="utf-8").read()


def site_json(name):
    """A top-level `const NAME = ...;` value from the site, parsed as JSON."""
    m = re.search(r"const " + name + r"\s*=\s*(.*?);\r?\n", SITE, re.S)
    text = m.group(1)
    if text.startswith("['"):
        text = text.replace("'", '"')   # a JS list of single-quoted ids
    return json.loads(text)


class RejectedFlags(unittest.TestCase):
    def test_site_and_apworld_reject_the_same_bits(self):
        reject = site_json("AP_REJECT")
        flag_map = site_json("FLAG_MAP")
        labels = {it[0]: it[1] for tab in site_json("TABS") for it in tab["items"]}
        site_bits = set()
        for opt in reject:
            # FLAG_MAP is keyed by option id (older sites keyed it by label text).
            f = flag_map[opt] if opt in flag_map else flag_map[labels[opt]]
            site_bits.add((labels[opt], f["byte"], f["mask"] << f["shift"]))
        apworld_bits = {(name, byte, mask) for name, byte, mask, *_ in flags.UNSUPPORTED}
        self.assertEqual(site_bits, apworld_bits)


GOB_STANDARD = "IVIAAFSEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QW"


def with_bits(code, byte, mask, value):
    """The code with flag byte `byte` set to value under mask, re-encoded at the same length."""
    data = flags.decode(code) + [0] * 2
    data[byte] = (data[byte] & ~mask) | value
    bits = "".join(format(b, "08b") for b in data)[:len(code) * 5]
    return "".join(flags.BASE32[int(bits[i:i + 5], 2)] for i in range(0, len(bits), 5))


class RandomOff(unittest.TestCase):
    def test_gob_standard_is_accepted(self):
        self.assertEqual(flags.unsupported(GOB_STANDARD), [])
        self.assertEqual(flags.random_off(GOB_STANDARD), (GOB_STANDARD, []))

    def test_random_flags_are_turned_off(self):
        for name, byte, mask, on, _ in flags.UNSUPPORTED:
            maybe = mask & ~on
            if not maybe:   # a 1-bit flag (Zelda II Map) has no Random
                continue
            code = with_bits(GOB_STANDARD, byte, mask, maybe)
            out, names = flags.random_off(code)
            self.assertEqual(names, [name])
            self.assertEqual(out, GOB_STANDARD)
            self.assertEqual(flags.unsupported(out), [])

    def test_flags_that_are_on_stay_rejected(self):
        for name, byte, mask, *_ in flags.UNSUPPORTED:
            base = with_bits(GOB_STANDARD, 0, 0x03, 0) if name == "Zelda II Map" else GOB_STANDARD
            code = with_bits(base, byte, mask, mask & 0x55)
            out, names = flags.random_off(code)
            self.assertEqual((out, names), (code, []))
            self.assertEqual(len(flags.unsupported(out)), 1)

    def test_zelda2_with_random_map_is_not_rejected(self):
        # Random/Generated Map overrides Zelda II Map in DWR (dwr_normalize_flags), so AP allows it.
        code = with_bits(GOB_STANDARD, 26, 0x10, 0x10)
        self.assertEqual(flags.unsupported(code), [])

    def test_default_option_is_gob_standard(self):
        with open(os.path.join(ROOT, "archipelago", "dwr", "options.py"), encoding="utf-8") as f:
            text = f.read()
        self.assertIn('default = "' + GOB_STANDARD + '"', text)



def _with(code, byte, clear, value):
    """The flag string with the bits in `clear` of one byte replaced by `value`, preserving code length."""
    data = flags.decode(code) + [0] * 2
    data[byte] = (data[byte] & ~clear & 0xFF) | value
    bits = "".join(f"{b:08b}" for b in data)[:len(code) * 5]
    return "".join(flags.BASE32[int(bits[i:i + 5], 2)] for i in range(0, len(bits), 5))


class UnknownValues(unittest.TestCase):
    GOB = "IVIAAFSEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QW"

    def test_a_normal_code_has_none(self):
        self.assertEqual(flags.unknown_values(self.GOB), [])

    def test_each_unknown_dropdown_value_is_named(self):
        cases = [("Build Options", 24, 0x1C, 6 << 2), ("Run Mechanics", 21, 0xE0, 5 << 5),
                 ("Run Mechanics", 21, 0xE0, 6 << 5), ("Gold Chest", 21, 0x1C, 7 << 2),
                 ("Leveling Speed", 13, 0x30, 0x30), ("Crit Chance", 17, 0x70, 7 << 4)]
        for name, byte, clear, value in cases:
            found = flags.unknown_values(_with(self.GOB, byte, clear, value))
            self.assertEqual(len(found), 1, name)
            self.assertTrue(found[0].startswith(name), found)

    def test_known_values_are_not_named(self):
        for byte, clear, value in ((24, 0x1C, 4 << 2), (21, 0xE0, 4 << 5), (21, 0x1C, 5 << 2), (17, 0x70, 6 << 4)):
            self.assertEqual(flags.unknown_values(_with(self.GOB, byte, clear, value)), [])

    def test_unknown_biome_pattern_counts_only_without_byte_25(self):
        odd = _with(_with(self.GOB, 25, 0xFF, 0), 2, 0x33, 0x12)
        data = flags.decode(odd)
        self.assertEqual(data[25], 0)
        self.assertEqual(len(flags.unknown_values(odd)), 1)
        self.assertTrue(flags.unknown_values(odd)[0].startswith("Biome"))
        # With a biome in byte 25 the byte 2 bits are left over: named, then cleared (#171, as dwr_normalize_flags does).
        self.assertEqual(flags.unknown_values(_with(odd, 25, 0xFF, 1)), ["Old biome bits (used as the biome in byte 25)"])
        self.assertEqual(flags.unknown_values(self.GOB), [])   # the Gob preset has a biome in byte 25

    def test_invalid_lengths_rejected(self):
        for bad_len in (39, 41, 43, 45):
            with self.assertRaises(ValueError):
                flags.decode("A" * bad_len)

    def test_charlock_item_exclusion_helpers(self):
        base = "IVIAAVCEKACAAAAAAAAAAEAUAAQBAAAAABYCAAAA"
        self.assertFalse(flags.no_armor_in_charlock(base))
        self.assertFalse(flags.no_sword_in_charlock(base))
        self.assertTrue(flags.no_armor_in_charlock(_with(base, 10, 0x30, 0x10)))
        # Gob Standard has it on, so check the off case too: a no-op write must not pass.
        self.assertFalse(flags.no_sword_in_charlock(_with(self.GOB, 27, 0xC0, 0x00)))
        self.assertTrue(flags.no_sword_in_charlock(_with(self.GOB, 27, 0xC0, 0x40)))

class HandCopies(unittest.TestCase):
    """Lists the site and APWorld copy by hand must match their source."""

    def test_site_theme_lists_match_c(self):
        src = open(os.path.join(ROOT, "common", "themes.c"), encoding="utf-8").read()
        c_names = [n for n in re.findall(r'"([^"]*)"', re.search(r"dwr_theme_names\[\]\s*=\s*\{(.*?)\}", src, re.S).group(1))
                   if n != "Random"]   # Random's place in the list differs per layer, so compare without it
        options = [n for n in re.findall(r'"([^"]*)"', re.search(r'\["theme","Theme",.*?"s",\[([^\]]*)\]\]', SITE).group(1)) if n != "Random"]
        slugs = [n for n in re.findall(r"'([^']*)':", re.search(r"AP_THEME_SLUG=\{([^}]*)\}", SITE).group(1)) if n != "Random"]
        self.assertEqual(options, c_names)
        self.assertEqual(slugs, c_names)

    def test_site_theme_music_sets_match_c(self):
        src = open(os.path.join(ROOT, "common", "theme_music_data.h"), encoding="utf-8").read()
        c_sets = re.findall(r'\{ "([^"]+)", tm_\w+_songs,', re.search(r"dwr_theme_music_sets\[\]\s*=\s*\{(.*?)\n\};", src, re.S).group(1))
        site = re.findall(r"'([^']*)'", re.search(r"THEME_MUSIC_THEMES=new Set\(\[([^\]]*)\]\)", SITE).group(1))
        public = int(re.search(r"#define DWR_THEME_MUSIC_RANDOM_COUNT (\d+)", src).group(1))   # Random picks every set in the table
        self.assertEqual(public, len(c_sets))   # Random picks every set in the table
        self.assertEqual(sorted(site), sorted(c_sets))   # every set is an explicit theme; Random picks the first `public`

    def test_gob_standard_copies_match(self):
        site = re.search(r"\{name:'Gob Standard',flags:'([A-Z2-7]+)'\}", SITE).group(1)
        options = open(os.path.join(ROOT, "archipelago", "dwr", "options.py"), encoding="utf-8").read()
        ap = re.search(r'default = "([A-Z2-7]+)"\s*#\s*Gob Standard', options).group(1)
        doc = open(os.path.join(ROOT, "docs", "ARCHIPELAGO_SETUP.md"), encoding="utf-8").read()
        self.assertEqual(site, ap)
        # every 44-letter code in the doc is a Gob Standard copy, so each one must match
        copies = re.findall(r"(?<![A-Z2-7])[A-Z2-7]{44}(?![A-Z2-7])", doc)
        self.assertGreaterEqual(len(copies), 3)
        self.assertEqual(set(copies), {ap})

    def test_standard_copies_match(self):
        """The 40-letter Standard code: dwr.h default, the site's Standard preset and its test-ROM link."""
        header = open(os.path.join(ROOT, "common", "dwr.h"), encoding="utf-8").read()
        c = re.search(r'#define DEFAULT_FLAGS "([A-Z2-7]+)"', header).group(1)
        preset = re.search(r"name:'Standard',[^\n]*?flags:'([A-Z2-7]+)'", SITE).group(1)
        link = re.search(r"const flags='([A-Z2-7]+)', file='/DWR\.1\.", SITE).group(1)
        self.assertEqual(len(c), 40)
        self.assertEqual(preset, c)
        self.assertEqual(link, c)


if __name__ == "__main__":
    unittest.main()
