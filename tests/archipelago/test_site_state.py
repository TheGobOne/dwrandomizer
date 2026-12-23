"""What the site keeps in the browser and what it copies from C (1.8.2 review findings).

- site_state.mjs runs the page's own code for default presets, saved music picks and comfort options in node.
- The song room figures in site/index.html are numbers the page copies from FT_SONGS (common/ft_driver.h) and the
  bank edges in common/custom_music.c. When the driver moved 12 bytes, the page kept the old figures for 2 releases.
- pages.yml writes the commit into 2 places in site/index.html (the script address and DWR_BUILD) so a browser never
  pairs a new page with an old dwrandomizer.js or wasm. Each place must exist once and match what the workflow replaces.

Needs node for the first; CI runs the rest. DWR_REQUIRE_CLI=1 fails instead of skipping.
"""
import os
import re
import shutil
import subprocess
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NODE = shutil.which("node")
if os.environ.get("DWR_REQUIRE_CLI") == "1" and not NODE:
    raise SystemExit("test_site_state: needs node")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


@unittest.skipUnless(NODE, "needs node")
class SiteState(unittest.TestCase):
    def test_presets_picks_and_comfort_options(self):
        run = subprocess.run([NODE, os.path.join(ROOT, "tests", "archipelago", "site_state.mjs")], capture_output=True, text=True, timeout=60)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


class RoomFigures(unittest.TestCase):
    def test_page_matches_c(self):
        page, music, driver = read("site", "index.html"), read("common", "custom_music.c"), read("common", "ft_driver.h")
        ft = int(re.search(r"#define FT_SONGS (0x[0-9a-fA-F]+)", driver).group(1), 16)
        c_high = int(re.search(r"#define BANK4_HIGH (0x[0-9a-fA-F]+)", music).group(1), 16)
        c_min = int(re.search(r"#define MIN_SONG_SIZE (\d+)", music).group(1))
        c_giant_end = int(re.search(r"#define GIANT_CREDITS_END (0x[0-9a-fA-F]+)", music).group(1), 16)

        def figure(name):
            return int(re.search(r"\b" + name + r"=(\d+)", page).group(1))

        # BANK_ROOM is a full 16 KB bank from FT_SONGS; the page takes 40 off even banks and 6 off odd ones.
        self.assertEqual(figure("BANK_ROOM"), 0xC000 - ft)
        self.assertEqual(figure("BANK5_ROOM"), 0xBFFA - ft)
        self.assertEqual(figure("BANK4_LOW"), 0xA000 - ft)
        self.assertEqual(figure("BANK4_HIGH"), 0xBFD8 - c_high)
        self.assertEqual(figure("GIANT_CREDITS_ROOM"), c_giant_end - ft)
        self.assertEqual(figure("MIN_SONG_SIZE"), c_min)
        self.assertIn("BANK_ROOM-40,BANK_ROOM-40,BANK_ROOM-6,", page)   # banks 6, 8, 9: the stubs at $BFD8 and $BFFA


class PagesStamp(unittest.TestCase):
    def test_placeholders_match_the_workflow(self):
        page, flow = read("site", "index.html"), read(".github", "workflows", "pages.yml")
        self.assertEqual(page.count('src="dwrandomizer.js"'), 1)
        self.assertEqual(page.count("var DWR_BUILD='';"), 1)
        # the workflow's sed edits exactly these strings and then checks each was replaced once
        self.assertIn(r'src=\"dwrandomizer.js\"|src=\"dwrandomizer.js?v=$sha\"', flow)
        self.assertIn("var DWR_BUILD='';|var DWR_BUILD='$sha';", flow)
        self.assertIn("locateFile:(p,dir)=>dir+p+(DWR_BUILD?'?v='+DWR_BUILD:'')", page)   # the wasm gets the commit too


if __name__ == "__main__":
    unittest.main()
