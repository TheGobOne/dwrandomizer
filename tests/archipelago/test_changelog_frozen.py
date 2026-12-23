"""A tagged release's site changelog entry may lose lines but gain none (CLAUDE.md, Post-1.7.2; #236).
New lines belong in the next release's entry.

Run from the repo root:  python -m unittest tests/archipelago/test_changelog_frozen.py
"""
import os
import re
import subprocess
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def entries(site):
    """{version: set of note lines} for every entry in the site CHANGELOG."""
    return {v: set(re.findall(r"'((?:[^'\\]|\\.)*)'", notes)) for v, notes in
            re.findall(r"\{id:'[^']*',title:'Version (\d+(?:\.\d+)+)',notes:\[(.*?)\]\}", site, re.S)}


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, encoding="utf-8").stdout


class ChangelogFrozen(unittest.TestCase):
    def test_tagged_entries_gain_no_lines(self):
        """Every tagged entry since 1.8, so the check still runs while the newest entry is not tagged yet."""
        with open(os.path.join(ROOT, "site", "index.html"), encoding="utf-8") as f:
            now = entries(f.read())
        tagged = [v for v in now if "v" + v in git("tag").split() and tuple(map(int, v.split("."))) >= (1, 8)]
        if not tagged:
            self.skipTest("no tags in this clone")
        for v in tagged:
            added = now[v] - entries(git("show", f"v{v}:site/index.html"))[v]
            self.assertFalse(added, f"lines added to the tagged v{v} entry: {sorted(added)}")


if __name__ == "__main__":
    unittest.main()
