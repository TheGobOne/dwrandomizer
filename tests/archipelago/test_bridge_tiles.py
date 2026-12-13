"""The vertical bridge tiles are spare background tiles. No theme may redraw them, and they may not be the
4-tile forest tiles that themes redraw (CLAUDE.md, Post-1.7.2; 67f070c, #229).

Run from the repo root:  python -m unittest tests/archipelago/test_bridge_tiles.py
"""
import os
import re
import unittest

VANILLA = os.environ.get("DWR_VANILLA", "C:/ROMs/vanilla/Dragon Warrior.nes")

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FOREST_TILES = {0x78, 0x79}   # 4-tile forest art, redrawn by themes with forest_4tile


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


class BridgeTiles(unittest.TestCase):
    def test_bridge_tiles_are_one_list(self):
        m = re.search(r"const uint8_t tiles\[4\] = \{([^}]*)\}", read("common", "dwr.c"))
        self.assertIsNotNone(m)
        tiles = {int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", m.group(1))}
        self.assertEqual(len(tiles), 4)
        self.assertFalse(tiles & FOREST_TILES, "a bridge tile is a 4-tile forest tile")

    def test_no_theme_redraws_a_bridge_tile(self):
        src = read("common", "themes_data.h")
        m = re.search(r"const uint8_t tiles\[4\] = \{([^}]*)\}", read("common", "dwr.c"))
        bridge = {int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", m.group(1))}
        for block in re.finditer(r"static const dwr_theme_tile (theme_tiles_\w+)\[\d+\] = \{(.*?)\n\};", src, re.S):   # background tiles; theme_npcs_* are sprites
            ids = {int(x, 16) for x in re.findall(r"\{ (0x[0-9a-fA-F]+), \{", block.group(2))}   # tile id, then its pixel bytes
            clash = ids & bridge
            self.assertFalse(clash, f"{block.group(1)} redraws bridge tile(s) {sorted(hex(t) for t in clash)}")

    @unittest.skipUnless(os.path.exists(VANILLA), "needs the vanilla ROM")
    def test_vanilla_users_of_the_bridge_tiles(self):
        # vertical_bridges rewrites the battle backdrop's $E3 at $1CCC-$1CCE, so that must be its only metatile use,
        # and $51 must not be a text character in bank 2 (dialogue).
        rom = open(VANILLA, "rb").read()[16:]
        bank0 = rom[0:0x4000]
        self.assertEqual([i for i in range(len(bank0)) if bank0[i] == 0xE3 and 0x1C00 <= i < 0x1D00], [0x1CCC, 0x1CCD, 0x1CCE])
        self.assertNotIn(0x51, rom[0x8000:0xC000])


if __name__ == "__main__":
    unittest.main()
