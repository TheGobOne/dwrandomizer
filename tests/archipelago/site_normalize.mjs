// Runs the site's own flag decode (State.setFlags, then State.flags) on flag codes, with no browser.
// The code is read out of site/index.html, not copied, so a site change is what gets tested.
// Usage: node tests/archipelago/site_normalize.mjs CODE [CODE ...]
// Prints "<odd> <code>" per input, like tests/c/normalize_check.c: odd is 1 when the site reported an
// unrecognized value or an unused bit, and code is the code the site builds from what it kept.
// Called by tests/archipelago/test_normalize_parity.py (G1).
import fs from 'fs';
import path from 'path';
import vm from 'vm';
import { fileURLToPath } from 'url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const html = fs.readFileSync(path.join(ROOT, 'site', 'index.html'), 'utf8');

function slice(from, to) {
  const a = html.indexOf(from), b = html.indexOf(to, a);
  if (a < 0 || b < 0) throw new Error(`site/index.html: cannot find ${a < 0 ? from : to}`);
  return html.slice(a, b);
}

// The flag tables and State, up to the DOM helpers, plus SELECT_NORMAL, which setFlags reads, and the DEPENDS
// listeners that clear or force flags (Free Charlock, Run Mechanics) when a code loads.
const src = slice("const T = 't'", '/* ---------- helpers') + slice('const SELECT_NORMAL=', '\n') +
  slice('const DEPENDS={', 'const TIPS={') + '\n;({State, TABS})';
const { State, TABS } = vm.runInNewContext(src, { window: {}, document: { addEventListener() {} }, Math, console, innerWidth: 0, innerHeight: 0 });

for (const code of process.argv.slice(2)) {
  TABS.forEach(t => t.items.forEach(it => { State.v[it[0]] = 0; }));
  State.bankLevel = 0; State.bankCap = 9; State.oddFlags = false; State.oddBits = false;
  if (!State.setFlags(code)) { console.log(`2 ${code}`); continue; }
  console.log(`${State.oddFlags || State.oddBits ? 1 : 0} ${State.flags(false)}`);
}
