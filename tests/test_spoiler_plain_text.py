"""The spoiler's plain-text export (Copy Text) as a browser builds it: runs buildPlainText() in headless Edge on
spoilers from the CLI and checks the torch crit tag (on only with the Torch Crits flag) and that Gwaelin's Love is gone from key items.

Skips without Edge, the CLI or the vanilla ROM.
"""
import glob
import html
import os
import re
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM = os.environ.get("DWR_VANILLA", "C:/ROMs/Vanilla/Dragon Warrior.nes")
EXE = os.environ.get("DWR_EXE", os.path.join(ROOT, "build", "dwrandomizer" + (".exe" if os.name == "nt" else "")))
EDGE = os.environ.get("DWR_EDGE", "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe")
TORCH = "IVIAAV2EKADEAMAACADQAEBWAAALACAAAAIBQAAA"        # Torches in Battle on, crit chance Always, Torch Crits off
TORCH_CRITS = "IVIAAV2EKADEAMAACADQAEBWAAALACAAAAIBQAAAAAAB"  # the same with Torch Crits on (byte 27 bit 0x10)
NO_TORCH = "IVIAAESEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QW"  # Gob Standard, Torches in Battle off
TAG = "(Torches and Fairy Water too)"


def plain_text(flags, seed, work):
    d = os.path.join(work, flags)
    os.makedirs(d)
    run = subprocess.run([EXE, "--spoiler", "on", ROM, flags, seed, d], capture_output=True, text=True, timeout=120)
    assert run.returncode == 0, run.stdout + run.stderr
    src = glob.glob(os.path.join(d, "*.spoiler.html"))[0]
    page = open(src, encoding="utf-8").read()
    assert page.count("function buildPlainText() {") == 1
    page = page.replace("function buildPlainText() {", "window.__bpt = () => buildPlainText();\nfunction buildPlainText() {")
    page = page.replace("</body>", '<script>setTimeout(() => { const p = document.createElement("pre"); p.id = "__txt";'
                        ' try { p.textContent = __bpt() } catch (e) { p.textContent = "ERR " + e.stack }'
                        ' document.body.appendChild(p) }, 500)</script></body>')
    test = os.path.join(d, "t.html")
    open(test, "w", encoding="utf-8").write(page)
    dom = subprocess.run([EDGE, "--headless", "--disable-gpu", "--virtual-time-budget=5000", "--dump-dom",
                          "file:///" + test.replace("\\", "/")], capture_output=True, text=True, encoding="utf-8", timeout=120).stdout
    m = re.search(r'<pre id="__txt">(.*?)</pre>', dom, re.S)
    assert m, "no plain text in the page"
    text = html.unescape(m.group(1))
    assert not text.startswith("ERR"), text
    return text


@unittest.skipUnless(all(os.path.exists(p) for p in (ROM, EXE, EDGE)), f"needs {ROM}, {EXE} and {EDGE}")
class PlainText(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix="dwr_pt_")
        cls.torch = plain_text(TORCH_CRITS, "12345", cls.tmp.name)
        cls.nocrits = plain_text(TORCH, "12345", cls.tmp.name)
        cls.notorch = plain_text(NO_TORCH, "1", cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def crit_line(self, text):
        return next(l for l in text.splitlines() if l.startswith("Crit Chance:"))

    def test_torch_tag(self):
        self.assertIn(TAG, self.crit_line(self.torch))
        self.assertNotIn(TAG, self.crit_line(self.notorch))
        self.assertNotIn(TAG, self.crit_line(self.nocrits))

    def test_no_love(self):
        for text in (self.torch, self.notorch):
            self.assertNotIn("Gwaelin's Love", text)


if __name__ == "__main__":
    unittest.main()
