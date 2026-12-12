"""The theme index arithmetic in themes.c may not grow. Each `THEME_FIRST_CUSTOM +` is a per-theme choice
that belongs in the theme data (CLAUDE.md, Post-1.7.2: per-theme behavior is theme data, #224).
Lower MAX when one is moved; do not raise it.

Run from the repo root:  python -m unittest tests/archipelago/test_theme_index_frozen.py
"""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAX = 13   # the count when this check was added (2026-12-11)


class ThemeIndexFrozen(unittest.TestCase):
    def test_no_new_index_arithmetic(self):
        with open(os.path.join(ROOT, "common", "themes.c"), encoding="utf-8") as f:
            count = len(re.findall(r"THEME_FIRST_CUSTOM \+", f.read()))
        self.assertLessEqual(count, MAX, "new THEME_FIRST_CUSTOM + checks: put the choice in the theme data instead")


if __name__ == "__main__":
    unittest.main()
