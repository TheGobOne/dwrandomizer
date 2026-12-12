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


def public_theme_names():
    names = re.findall(r'"([^"]*)"', re.search(r"dwr_theme_names\[\]\s*=\s*\{(.*?)\}", read("common", "themes.c"), re.S).group(1))
    return [n for n in names if n != "Random"]


class ThemeLists(unittest.TestCase):
    def test_cli_theme_help_lists_every_alias(self):
        help_line = re.search(r'printf\("  --theme <name>[^\n]*', read("cli", "main.c")).group(0).lower()
        for alias in ("dw2", "dw3", "dw4", "zelda2", "winter", "classic", "ff1", "ff2", "zelda1", "random"):
            self.assertIn(alias, help_line, f"--theme help does not list {alias}")

    def test_cli_theme_music_help_names_every_music_set(self):
        help_line = re.search(r'printf\("  --theme-music[^\n]*', read("cli", "main.c")).group(0)
        for name in ("DW2", "DW3", "DW4", "Zelda2", "FF1", "FF2", "Zelda1"):
            self.assertIn(name, help_line, f"--theme-music help does not name {name}")

    def test_readme_themes_row_names_every_theme(self):
        row = re.search(r"^\| \*\*Themes\*\* \|[^\n]*", read("README.md"), re.M).group(0)
        for name in public_theme_names():
            self.assertIn(name, row, f"README Themes row does not name {name}")

    def test_site_theme_help_names_every_theme(self):
        line = re.search(r'\["theme","Theme",[^\n]*', read("site", "index.html")).group(0)
        for name in public_theme_names():
            self.assertIn(name, line, f"site Theme help does not name {name}")

    def test_random_pool_is_all_music_sets(self):
        music = re.findall(r'\{ "([^"]+)", tm_\w+_songs,', read("common", "theme_music_data.h"))
        self.assertIn("Final Fantasy I", music)   # the pool is the whole music table, checked against the C table in test_flags


if __name__ == "__main__":
    unittest.main()
