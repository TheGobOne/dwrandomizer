"""Every place that names the themes lists all of them (the CLI help, the README row and the site help).

Run from the repo root:  python -m unittest tests/archipelago/test_theme_lists.py
Guardrail: "Unhiding a theme reaches every list that names themes" (CLAUDE.md, Post-1.7.2).
docs/FLAGS.md is not checked here: its theme section is parked for the next release.
"""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def all_theme_names():
    return re.findall(r'"([^"]*)"', re.search(r"dwr_theme_names\[\]\s*=\s*\{(.*?)\}", read("common", "themes.c"), re.S).group(1))


def public_theme_names():
    return [n for n in all_theme_names() if n != "Random"]


def theme_alias(name):
    """Canonical short CLI alias derived from a theme name in dwr_theme_names[] / theme_music_data.h."""
    s = name.replace("Dragon Warrior ", "DW").replace("Final Fantasy ", "FF").replace(" ", "")
    for roman, digit in (("IV", "4"), ("III", "3"), ("II", "2"), ("I", "1")):
        if s.endswith(roman):
            s = s[:-len(roman)] + digit
            break
    return s


class ThemeLists(unittest.TestCase):
    def test_cli_theme_help_lists_every_alias(self):
        help_line = re.search(r'printf\("  --theme <name>[^\n]*', read("cli", "main.c")).group(0).lower()
        for name in all_theme_names():
            alias = theme_alias(name).lower()
            self.assertIn(alias, help_line, f"--theme help does not list {alias} (for {name})")

    def test_cli_theme_music_help_names_every_music_set(self):
        help_line = re.search(r'printf\("  --theme-music[^\n]*', read("cli", "main.c")).group(0)
        music = re.findall(r'\{ "([^"]+)", tm_\w+_songs,', read("common", "theme_music_data.h"))
        self.assertTrue(music, "no music sets found in common/theme_music_data.h")
        for name in music:
            alias = theme_alias(name)
            self.assertIn(alias, help_line, f"--theme-music help does not name {alias} (for {name})")

    def test_readme_themes_row_names_every_theme(self):
        row = re.search(r"^\| \*\*Themes\*\* \|[^\n]*", read("README.md"), re.M).group(0)
        for name in public_theme_names():
            self.assertIn(name, row, f"README Themes row does not name {name}")

    def test_site_theme_help_names_every_theme(self):
        line = re.search(r'\["theme","Theme",[^\n]*', read("site", "index.html")).group(0)
        for name in public_theme_names():
            self.assertIn(name, line, f"site Theme help does not name {name}")

    def test_readme_random_soundtrack_count(self):
        # Random Theme Music picks every set in the C table (test_flags checks the C side), and the README says how many.
        music = re.findall(r'\{ "([^"]+)", tm_\w+_songs,', read("common", "theme_music_data.h"))
        row = re.search(r"\| \*\*Themes\*\* \|[^\n]*", read("README.md")).group(0)
        self.assertIn(f"pick 1 of those {len(music)} soundtracks or Classic", row)

    def test_road_sub3_is_theme_data(self):
        # Guardrail "Per-theme behavior is theme data" (#224, #252): the header's road_sub3 matches the generator's
        # ROAD_SUB3_THEMES, and themes.c picks no per-theme behavior by index.
        gen = re.search(r"ROAD_SUB3_THEMES = \{([^}]*)\}", read("tools", "build_themes.py")).group(1)
        want = set(re.findall(r'"([^"]+)"', gen))
        entries = re.findall(r'\{ "([^"]+)",.*?theme_tiles_\w+, \d+, [^,]+, \d+, (\d+), (\d+), (\d+), (\d+), (\d+) \},',
                             read("common", "themes_data.h"), re.S)
        self.assertTrue(entries, "themes_data.h has no road_sub3 field; run tools/build_themes.py")
        self.assertEqual({name for name, _h, _f, r3, _t, _b in entries if r3 == "1"}, want)
        town0 = set(re.findall(r'"([^"]+)"', re.search(r"TOWN_SUB0_THEMES = \{([^}]*)\}", read("tools", "build_themes.py")).group(1)))
        self.assertEqual({name for name, _h, _f, _r, ts, _b in entries if ts == "0"}, town0)
        self.assertEqual({ts for _n, _h, _f, _r, ts, _b in entries} - {"0"}, {"1"})
        black = set(re.findall(r'"([^"]+)"', re.search(r"BLACK_BG_TOWN_THEMES = \{([^}]*)\}", read("tools", "build_themes.py")).group(1)))
        self.assertEqual({name for name, _h, _f, _r, _t, tb in entries if tb == "0"}, black)
        self.assertNotRegex(read("common", "themes.c"), r"idx == THEME_FIRST_CUSTOM \+")


if __name__ == "__main__":
    unittest.main()
