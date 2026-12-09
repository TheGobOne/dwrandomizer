"""The site's FLAG_MAP and the flag bytes in archipelago/dwr/flags.py are copied by hand from the flag macros in
common/dwr.h. This reads all three and checks that every bit one side uses is a bit the other side knows (#185).
Needs no ROM."""
import importlib.util
import json
import os
import re
import unittest

_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
_spec = importlib.util.spec_from_file_location("dwr_flags", os.path.join(_ROOT, "archipelago", "dwr", "flags.py"))
flags = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(flags)

# Bits that have a macro but no site checkbox of their own: they are written by other controls or in other ways.
NOT_IN_FLAG_MAP = {
    "QUICK_SPELL_SWAP",   # a sub-option of Quick Spell, read from its own control
    "ENCOUNTER_RATE",     # built from 2 bits (bytes 3 and 6) by the Encounter Rate control
    "RUN_BANK_CAP",       # byte 12 is the Run Bank cap number, set by --bank-cap or its number box
    "RUN_BANK_LEVEL",
}
# Site entries with no single macro: the biome spans byte 2 and byte 25 (BIOME() in dwr.h).
NOT_A_MACRO = {"biome"}


def _macros():
    text = open(os.path.join(_ROOT, "common", "dwr.h"), encoding="utf-8").read()
    found = [(m.group(1), int(m.group(2)), int(m.group(3), 16)) for m in re.finditer(
        r"#define\s+(\w+)\(x\)\s*[(!]*\s*x->flags\[\s*(\d+)\]\s*&\s*(0x[0-9a-fA-F]+)", text)]
    assert len(found) > 90, "the dwr.h macro pattern no longer matches"
    return found


def _flag_map():
    text = open(os.path.join(_ROOT, "site", "index.html"), encoding="utf-8").read()
    m = re.search(r"const FLAG_MAP = (\{.*?\});", text)
    assert m, "FLAG_MAP not found in site/index.html"
    return {k: (v["byte"], (v["mask"] << v["shift"]) & 0xFF) for k, v in json.loads(m.group(1)).items()}


class FlagMapParity(unittest.TestCase):
    def test_every_site_entry_has_a_macro(self):
        macros = _macros()
        missing = [k for k, (byte, mask) in _flag_map().items()
                   if k not in NOT_A_MACRO and not any(b == byte and m & mask for _, b, m in macros)]
        self.assertEqual(missing, [], "FLAG_MAP entries with no dwr.h macro on those bits")

    def test_every_macro_has_a_site_entry(self):
        site = list(_flag_map().values())
        missing = [n for n, b, m in _macros()
                   if n not in NOT_IN_FLAG_MAP and not any(b == byte and m & mask for byte, mask in site)]
        self.assertEqual(missing, [], "dwr.h macros with no FLAG_MAP entry on those bits")

    def test_flags_py_bytes_match_macros(self):
        macros = _macros()
        pairs = [flags.FREE_CHARLOCK, flags.NO_ARMOR_IN_CHARLOCK, flags.NO_SWORD_IN_CHARLOCK]
        pairs += [(byte, mask) for _, byte, mask, _, _ in flags.UNSUPPORTED]
        bad = [p for p in pairs if not any(b == p[0] and m & p[1] for _, b, m in macros)]
        self.assertEqual(bad, [], "flags.py byte and mask pairs with no dwr.h macro")


if __name__ == "__main__":
    unittest.main()
