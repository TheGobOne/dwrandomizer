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


# Site fields whose single mask spans multiple individual macros (or includes a random bit resolved in C).
COMPOSITE_SITE_FIELDS = {"levelspeed", "nosword"}


def _macro_union_by_byte(macros):
    by_byte = {}
    for _, b, m in macros:
        by_byte[b] = by_byte.get(b, 0) | m
    return by_byte


class FlagMapParity(unittest.TestCase):
    def test_every_site_entry_has_a_macro(self):
        macros = _macros()
        union = _macro_union_by_byte(macros)
        missing = []
        for k, (byte, mask) in _flag_map().items():
            if k in NOT_A_MACRO:
                continue
            if k in COMPOSITE_SITE_FIELDS:
                if not (union.get(byte, 0) & mask):
                    missing.append(k)
            elif not any(b == byte and m == mask for _, b, m in macros):
                missing.append(k)
        self.assertEqual(missing, [], "FLAG_MAP entries with no exact dwr.h macro on those bits")

    def test_every_macro_has_a_site_entry(self):
        site = list(_flag_map().values())
        missing = [n for n, b, m in _macros()
                   if n not in NOT_IN_FLAG_MAP and not any(b == byte and (m == mask or (m & mask) == m) for byte, mask in site)]
        self.assertEqual(missing, [], "dwr.h macros with no FLAG_MAP entry covering all of their bits")

    def test_flags_py_bytes_match_macros(self):
        macros = _macros()
        site = set(_flag_map().values())
        pairs = [flags.FREE_CHARLOCK, flags.NO_ARMOR_IN_CHARLOCK, flags.NO_SWORD_IN_CHARLOCK]
        pairs += [(byte, mask) for _, byte, mask, _, _ in flags.UNSUPPORTED]
        bad = [p for p in pairs if p not in site or not any(b == p[0] and m & p[1] for _, b, m in macros)]
        self.assertEqual(bad, [], "flags.py byte and mask pairs not matching both FLAG_MAP and dwr.h")


if __name__ == "__main__":
    unittest.main()
