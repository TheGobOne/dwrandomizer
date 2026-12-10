"""The spoiler's Cosmetic tab holds personal options only: every flag row there must be in the site's PERSONAL list.
A flag that changes play (1.7.2: Randomize Flute Music) belongs on a gameplay tab (#219)."""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SPOILER = open(os.path.join(ROOT, "common", "spoiler.c"), encoding="utf-8").read()
SITE = open(os.path.join(ROOT, "site", "index.html"), encoding="utf-8").read()

# Cosmetic rows that are not a flag bit (they come from the CLI or site settings, all personal).
NOT_FLAGS = {"Theme", "Theme Music", "Custom Music Pack"}
# Spoiler row names that differ from the site label.
SITE_ID = {"Randomize Music": "shufflemusic"}


class CosmeticTabIsPersonal(unittest.TestCase):
    def test_every_cosmetic_flag_is_personal(self):
        rows = re.findall(r'emit_\w+\(sb, &first, (?:rom, )?"Cosmetic", "([^"]+)"', SPOILER)
        self.assertGreater(len(rows), 5, "the Cosmetic row parser found too few rows")
        personal = re.findall(r"'([^']+)'", re.search(r"const PERSONAL = \[([^\]]*)\]", SITE).group(1))
        labels = {label: fid for fid, label in re.findall(r'\["([a-z0-9]+)","([^"]+)"', SITE)}
        for name in rows:
            if name in NOT_FLAGS:
                continue
            fid = SITE_ID.get(name) or labels.get(name)
            self.assertIsNotNone(fid, f'spoiler Cosmetic row "{name}" has no site flag with that label')
            self.assertIn(fid, personal, f'spoiler Cosmetic row "{name}" ({fid}) is not a personal option')


if __name__ == "__main__":
    unittest.main()
