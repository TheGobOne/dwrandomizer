"""Release lint, no ROM needed, so CI runs it:
- every inline <script> in site/index.html and site/spoiler-template.html parses (node --check). A changelog string
  with an unescaped apostrophe ('ROM's') once broke the whole site script.
- the version agrees in common/dwr.h, README.md, the site title, CHANGELOG.md, the newest site CHANGELOG entry, and
  docs/release-<version>.md exists.
- common/spoiler_template.h matches what tools/build_spoiler_template.py makes from site/spoiler-template.html.
- a page that shows "Ctrl+K" in its text has a Ctrl+K keydown handler (#245 shipped the hint with no handler).
- the notes of the current release (1.8 on) have no Gob Standard, code names, addresses, finding numbers or backticks.
- site/dwrandomizer.src.sha256 matches the C sources (tools/wasm_stamp.py), so the wasm on the site is not older than the code.
"""
import importlib.util
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NODE = shutil.which("node")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def script_errors(html, name):
    """node --check on each inline <script>; returns the error texts. The spoiler data marker becomes {}."""
    errors = []
    with tempfile.TemporaryDirectory() as d:
        for i, body in enumerate(re.findall(r"<script(?![^>]*\bsrc=)[^>]*>(.*?)</script>", html, re.S)):
            path = os.path.join(d, f"{name}-{i}.js")
            with open(path, "w", encoding="utf-8") as f:
                f.write(body.replace("/*__DWR_SPOILER_DATA__*/", "{}"))
            run = subprocess.run([NODE, "--check", path], capture_output=True, text=True)
            if run.returncode:
                errors.append(f"{name} script {i}: {run.stderr.strip()[:600]}")
    return errors



# What a player's release notes must not hold (1.8 guardrail: notes list only what players saw, in plain words).
# Notes from 1.8 on only: released entries are frozen, and the older ones use these words.
NOTES_BANNED = [
    (r"Gob Standard", "a Gob Standard change (it is never in the notes)"),
    (r"\b[a-z]+(?:_[a-z0-9]+)+\b", "a snake_case code name"),
    (r"\b[A-Za-z_][A-Za-z0-9_]*\(\)", "a function name"),
    (r"\$[0-9A-Fa-f]{2,4}\b", "a ROM address"),
    (r"#\d{2,}\b", "a finding number"),
    (r"`", "code formatting"),
    (r"\b(?:second|third|first) form\b", "a spelled-out number (write 2nd form)"),
]


def notes_problems(text):
    return [f"{why}: {m.group(0)!r}" for pattern, why in NOTES_BANNED for m in re.finditer(pattern, text)]


class ReleaseLint(unittest.TestCase):
    @unittest.skipUnless(NODE, "needs node")
    def test_site_scripts_parse(self):
        errors = []
        for name in ("index.html", "spoiler-template.html"):
            errors += script_errors(read("site", name), name)
        self.assertEqual(errors, [])

    @unittest.skipUnless(NODE, "needs node")
    def test_lint_catches_a_broken_string(self):
        """The check must fail on the bug it was written for, or it guards nothing."""
        html = read("site", "index.html").replace("const CHANGELOG=[", "const CHANGELOG=['the ROM's art',", 1)
        self.assertTrue(script_errors(html, "index.html"))

    def test_ctrl_k_hint_has_handler(self):
        def has_handler(html):
            return re.search(r"e\.key[^\n]{0,60}\[?[kK]|e\.key\.toLowerCase\(\) === \"k\"", html) and "ctrlKey" in html

        for name in ("index.html", "spoiler-template.html"):
            html = read("site", name)
            if "Ctrl+K" in html:
                self.assertTrue(has_handler(html), f"site/{name} names Ctrl+K but has no Ctrl+K keydown handler")
        # The check must fail when the handler is gone, or it guards nothing.
        bare = re.sub(r"document\.addEventListener\('keydown'.*", "", read("site", "index.html"))
        self.assertFalse(has_handler(bare))

    def test_version_agrees(self):
        version = re.search(r'#define DWR_VERSION "TheGobOne Remix v([0-9.]+)"', read("common", "dwr.h")).group(1)
        site = read("site", "index.html")
        found = {
            "README.md": re.search(r"What's New in v([0-9.]+)", read("README.md")).group(1),
            "site title": re.search(r"REMIX V([0-9.]+)'", site).group(1),
            "CHANGELOG.md": re.search(r"^# ([0-9.]+) ", read("CHANGELOG.md"), re.M).group(1),
            "site CHANGELOG": re.search(r"const CHANGELOG=\[\s*\{id:'[^']*',title:'Version ([0-9.]+)'", site).group(1),
        }
        self.assertEqual({k: v for k, v in found.items() if v != version}, {}, f"dwr.h says {version}")
        self.assertTrue(os.path.exists(os.path.join(ROOT, "docs", f"release-{version}.md")), f"docs/release-{version}.md")

    def test_release_notes_are_plain(self):
        version = re.search(r'#define DWR_VERSION "TheGobOne Remix v([0-9.]+)"', read("common", "dwr.h")).group(1)
        if tuple(int(x) for x in version.split(".")) < (1, 8):
            self.skipTest("the notes rule starts with 1.8")
        site = read("site", "index.html")
        entry = re.search(r"const CHANGELOG=\[\s*\{id:'[^']*',title:'Version [0-9.]+',notes:\[(.*?)\n  \]\}", site, re.S).group(1)
        changelog = re.search(r"^# " + re.escape(version) + r" .*?(?=^# |\Z)", read("CHANGELOG.md"), re.M | re.S).group(0)
        found = {name: notes_problems(text) for name, text in (("docs/release-" + version + ".md", read("docs", f"release-{version}.md")),
                                                               ("CHANGELOG.md", changelog), ("site CHANGELOG", entry))}
        self.assertEqual({k: v for k, v in found.items() if v}, {})

    def test_notes_lint_catches_what_it_bans(self):
        bad = "Gob Standard now has 4 flags. Fixed follow_warp() and the $D3BF block (#290) in `dwr.c` for the second form."
        self.assertEqual(len(notes_problems(bad)), 8)   # the 2 backticks count apart
        self.assertEqual(notes_problems("Torch and Fairy Water Crits can crit the Dragonlord's 2nd form."), [])

    def test_spoiler_header_is_fresh(self):
        spec = importlib.util.spec_from_file_location("bst", os.path.join(ROOT, "tools", "build_spoiler_template.py"))
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        with tempfile.TemporaryDirectory() as d:
            mod.OUT = os.path.join(d, "spoiler_template.h")
            mod.main()
            with open(mod.OUT, encoding="utf-8") as f:
                fresh = f.read()
        self.assertTrue(fresh == read("common", "spoiler_template.h").replace("\r\n", "\n"),
                        "common/spoiler_template.h is stale: run tools/build_spoiler_template.py and rebuild the wasm")

    def test_wasm_is_not_older_than_the_sources(self):
        spec = importlib.util.spec_from_file_location("ws", os.path.join(ROOT, "tools", "wasm_stamp.py"))
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        self.assertEqual(read("site", "dwrandomizer.src.sha256").strip(), mod.source_hash(),
                         "common/ or CMakeLists.txt changed since the wasm was built: rebuild site/dwrandomizer.wasm "
                         "(plain Release), then run tools/wasm_stamp.py")

    def test_themes_header_is_fresh(self):
        spec = importlib.util.spec_from_file_location("bt", os.path.join(ROOT, "tools", "build_themes.py"))
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        with tempfile.TemporaryDirectory() as d:
            mod.OUT_H = os.path.join(d, "themes_data.h")
            mod.write_header(mod.build_theme_tiles(), mod.build_theme_npcs())
            with open(mod.OUT_H, encoding="utf-8") as f:
                fresh = f.read()
        self.assertTrue(fresh == read("common", "themes_data.h").replace("\r\n", "\n"),
                        "common/themes_data.h is stale: run tools/build_themes.py")

    def test_poptracker_pack_matches_apworld(self):
        import json, sys, types
        fake = types.ModuleType("BaseClasses")
        fake.ItemClassification = types.SimpleNamespace(progression="progression", useful="useful", filler="filler")
        old = sys.modules.get("BaseClasses")
        sys.modules["BaseClasses"] = fake
        try:
            scope = {}
            data_path = os.path.join(ROOT, "archipelago", "dwr", "data.py")
            with open(data_path, encoding="utf-8") as f:
                exec(compile(f.read(), data_path, "exec"), scope)
        finally:
            if old is None:
                sys.modules.pop("BaseClasses", None)
            else:
                sys.modules["BaseClasses"] = old
        items = json.loads(read("archipelago", "poptracker", "dwr_ap", "items", "items.json"))
        locs = json.loads(read("archipelago", "poptracker", "dwr_ap", "locations", "locations.json"))
        mapping = read("archipelago", "poptracker", "dwr_ap", "scripts", "mapping.lua")
        for sub in ("manifest.json", "maps/maps.json", "layouts/tracker.json"):
            json.loads(read("archipelago", "poptracker", "dwr_ap", *sub.split("/")))
        self.assertEqual({e["name"] for e in items}, set(scope["ITEMS"].keys()))
        mapped_items = {int(m) for m in re.findall(r"\[(\d+)\]\s*=\s*\{", mapping)}
        mapped_locs = {int(m) for m in re.findall(r'\[(\d+)\]\s*=\s*"@', mapping)}
        self.assertEqual(mapped_items, {it.code for it in scope["ITEMS"].values()})
        self.assertEqual(mapped_locs, set(scope["LOCATION_NAME_TO_ID"].values()))
        section_count = sum(len(c["sections"]) for area in locs for c in area["children"])
        self.assertEqual(section_count, len(scope["LOCATION_NAME_TO_ID"]))


if __name__ == "__main__":
    unittest.main()
