"""A tagged release's site changelog entry may lose lines but gain none (CLAUDE.md, Post-1.7.2; #236).
New lines belong in the next release's entry.

Run from the repo root:  python -m unittest tests/archipelago/test_changelog_frozen.py
"""
import os
import re
import subprocess
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def entry_notes(site):
    m = re.search(r"\{id:'[^']*',title:'Version (\d+\.\d+\.\d+)',notes:\[(.*?)\]\}", site, re.S)
    return m.group(1), set(re.findall(r"'((?:[^'\\]|\\.)*)'", m.group(2)))


class ChangelogFrozen(unittest.TestCase):
    def test_tagged_entry_gains_no_lines(self):
        with open(os.path.join(ROOT, "site", "index.html"), encoding="utf-8") as f:
            version, now = entry_notes(f.read())
        tag = "v" + version
        tags = subprocess.run(["git", "tag", "--list", tag], cwd=ROOT, capture_output=True, text=True).stdout.split()
        if not tags:
            self.skipTest(f"{tag} is not tagged yet")
        then = entry_notes(subprocess.run(["git", "show", f"{tag}:site/index.html"], cwd=ROOT,
                                          capture_output=True, text=True, encoding="utf-8").stdout)[1]
        added = now - then
        self.assertFalse(added, f"lines added to the tagged {tag} entry: {sorted(added)}")


if __name__ == "__main__":
    unittest.main()
