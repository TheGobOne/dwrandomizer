"""Unit tests for the music parts of archipelago/dwr/patch.py.

Run from the repo root:  python -m unittest tests/archipelago/test_patch.py
"""
import importlib.util
import os
import sys
import tempfile
import types
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_client  # noqa: E402  (stubs the Archipelago modules and loads dwrtest.data)

files = types.ModuleType("worlds.Files")
files.APAutoPatchInterface = type("APAutoPatchInterface", (), {"__init__": lambda self, *a, **k: None})
sys.modules["worlds.Files"] = files
spec = importlib.util.spec_from_file_location("dwrtest.patch", os.path.join(test_client.DWR_DIR, "patch.py"))
P = importlib.util.module_from_spec(spec)
sys.modules["dwrtest.patch"] = P
spec.loader.exec_module(P)

OUTPUT = """Setting up Archipelago mode...
Adding custom music...
  Credits      The Legend of Zelda: Ending (1630 bytes, bank 6)
Music bank 5: 8621 bytes for songs.
  Town         no room for its song, leaving it out.
  Hauksness    Super Mario Bros. 3: Toad's House (988 bytes, bank 4)
Setting player sprite to Loto...
"""


class Music(unittest.TestCase):
    def test_no_pack_means_no_args(self):
        self.assertEqual(P.music_args(""), [])

    def test_missing_pack_warns_and_skips(self):
        with self.assertLogs("DWR", level="WARNING") as log:
            self.assertEqual(P.music_args("C:/nowhere/none.json5"), [])
        self.assertIn("not found", log.output[0])

    def test_existing_pack_is_passed(self):
        with tempfile.NamedTemporaryFile(suffix=".json5", delete=False) as f:
            path = f.name
        try:
            self.assertEqual(P.music_args(path), ["--music", path])
        finally:
            os.remove(path)

    def test_song_list_stops_at_the_next_step(self):
        lines = P.music_lines(OUTPUT)
        self.assertEqual(lines[0], "Adding custom music...")
        self.assertEqual(len(lines), 5)
        self.assertFalse(any("sprite" in line for line in lines))

    def test_left_out_songs_are_logged_and_list_is_written(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "rom.music.txt")
            with self.assertLogs("DWR", level="WARNING") as log:
                P.report_music(OUTPUT, path)
            self.assertTrue(any("Town" in line for line in log.output))
            with open(path, encoding="utf-8") as f:
                self.assertIn("Hauksness", f.read())


class BuildReport(unittest.TestCase):
    def test_warnings_and_left_out_lines_are_kept(self):
        out = ("Making the controls responsive...\nNo room for Princess Coordinates; they are left out.\n"
               "Warning: unknown theme \"Foo\", using Classic.\nChecksum: 1234\n")
        self.assertEqual(P.build_warnings(out), ["No room for Princess Coordinates; they are left out.",
                                                 "Warning: unknown theme \"Foo\", using Classic."])
        self.assertEqual(P.build_warnings(OUTPUT.replace("no room for its song, leaving it out.", "fits")), [])

    def test_a_failure_shows_the_last_10_lines_not_6000(self):
        result = types.SimpleNamespace(stdout="Compressed map is too large (2300)\n" * 6000 + "Could not draw a map.\n",
                                       stderr="If the build said it could not draw a map: try Small.")
        text = P.last_lines(result)
        self.assertEqual(len(text.splitlines()), 10)
        self.assertTrue(text.endswith("try Small."))
        self.assertIn("Could not draw a map.", text)

    def test_a_patch_opened_from_a_file_reads_its_manifest_first(self):
        """Archipelago's room page writes the server address into the manifest; patch() used to open the zip itself and skip it."""
        seen = []
        settings = sys.modules["settings"]
        settings.get_settings = lambda: types.SimpleNamespace(dwr_options=types.SimpleNamespace(
            rom_file="C:/nowhere/rom.nes", randomizer="C:/nowhere/dwrandomizer"))
        patch = P.DWRPatch()
        patch.path = "room.apdwr"
        patch.read = lambda: seen.append("read")
        with self.assertRaises(RuntimeError):   # the files are missing, which comes after the manifest is read
            patch.patch("out.nes")
        self.assertEqual(seen, ["read"])


class RomVersion(unittest.TestCase):
    def rom(self, sig: bytes) -> str:
        with tempfile.NamedTemporaryFile(suffix=".nes", delete=False) as f:
            f.write(bytes(P.SIGNATURE_AT) + sig + bytes(32))
            return f.name

    def check(self, sig: bytes) -> None:
        path = self.rom(sig)
        try:
            P.check_rom_version(path, "dwrandomizer.exe")
        finally:
            os.remove(path)

    def test_current_version_passes(self):
        self.check(b"DWRAP005")
        self.check(b"DWRAP006")

    def test_older_cli_stops_the_build(self):
        with self.assertRaises(RuntimeError) as err:
            self.check(b"DWRAP004")
        self.assertIn("version 004", str(err.exception))

    def test_rom_without_a_signature_stops_the_build(self):
        with self.assertRaises(RuntimeError):
            self.check(b"NOTDWR00")


_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# Same CLI, ROM and DWR_REQUIRE_CLI rules as test_normalize_parity.py and test_guillotine.py.
# DWR_EXE picks another CLI, as in tests/site_parity.mjs.
EXE = os.environ.get("DWR_EXE") or next((p for p in (os.path.join(_ROOT, "build", "dwrandomizer.exe"), os.path.join(_ROOT, "build", "dwrandomizer"))
            if os.path.isfile(p)), "")
VANILLA = os.environ.get("DWR_VANILLA", "C:/ROMs/vanilla/Dragon Warrior.nes")
if not (EXE and os.path.isfile(VANILLA)) and os.environ.get("DWR_REQUIRE_CLI"):
    raise RuntimeError(f"FoundText needs the built CLI and {VANILLA}")


def dw_text(s):
    """The game's letter codes for digits, letters and spaces."""
    out = bytearray()
    for c in s:
        if c.isdigit():
            out.append(ord(c) - 48)
        elif c.islower():
            out.append(0x0a + ord(c) - 97)
        elif c.isupper():
            out.append(0x24 + ord(c) - 65)
        else:
            out.append(0x5f)
    return bytes(out)


@unittest.skipUnless(EXE and os.path.isfile(VANILLA), "needs build/dwrandomizer and the vanilla ROM")
class FoundText(unittest.TestCase):
    """The CLI puts "Thou hast found the" in front of item names from older patches, and never in front of a sentence."""
    HEADER = "slot Gob-DWR\nflags IVIAAV2EKADECMAAAACYKEBWAAAJACAEAAIBQAAM75QA\nseed 8405305744900762302\nfree_charlock 0\n"

    def build(self, lines):
        import glob
        import subprocess
        with tempfile.TemporaryDirectory() as work:
            path = os.path.join(work, "dwr.txt")
            with open(path, "w", encoding="utf-8") as f:
                f.write(self.HEADER + lines)
            r = subprocess.run([EXE, "--ap-patch", path, VANILLA, work], capture_output=True, text=True)
            built = glob.glob(os.path.join(work, "DWR.*.nes"))
            self.assertTrue(built, r.stdout + r.stderr)
            with open(built[0], "rb") as f:
                return f.read()

    def test_sentences_without_the_text_2_line_are_not_doubled(self):
        rom = self.build("loc d0002 Thou hast found the Herb.\nloc d0003 Flute for Alex.\n")
        self.assertEqual(rom.count(dw_text("found the Thou")), 0)
        self.assertEqual(rom.count(dw_text("Thou hast found the Herb")), 1)

    def test_sentences_with_the_text_2_line(self):
        rom = self.build("text 2\nloc d0002 Thou hast found the Herb.\n")
        self.assertEqual(rom.count(dw_text("found the Thou")), 0)
        self.assertEqual(rom.count(dw_text("Thou hast found the Herb")), 1)

    def test_item_names_from_an_older_patch_get_the_sentence(self):
        rom = self.build("loc d0002 Herb\n")
        self.assertEqual(rom.count(dw_text("Thou hast found the Herb")), 1)


if __name__ == "__main__":
    unittest.main()
