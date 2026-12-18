// The site's song picks, run in node: node tests/archipelago/music_picks.mjs <pack.json5> <out dir> <skip credits 0|1> <seed>...
// Writes <out dir>/picks_<seed>.json5, the pack the site would send for that seed with every slot on Random
// (what setPack gives a new pack), for tests/archipelago/test_music_pick_parity.py to compare with the CLI's own picks.
import fs from 'fs';
import path from 'path';
import vm from 'vm';
import { fileURLToPath } from 'url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const [packPath, outDir, skip, ...seeds] = process.argv.slice(2);
const html = fs.readFileSync(path.join(ROOT, 'site', 'index.html'), 'utf8');
const from = html.indexOf('const MUSIC_SLOTS={');
const to = html.indexOf('/* The ROM and music pack are kept in this browser');
const line = (name) => { const m = html.match(new RegExp('^const ' + name + '=.*$', 'm')); if (!m) { console.error('music_picks: no ' + name + ' in site/index.html'); process.exit(1); } return m[0]; };
if (from < 0 || to < from) { console.error('music_picks: the pack code in site/index.html moved; update the markers here'); process.exit(1); }
const text = fs.readFileSync(packPath, 'utf8');
const ctx = vm.createContext({ atob: (s) => Buffer.from(s, 'base64').toString('binary'), State: { v: { skipcredits: Number(skip) }, assign: {} } });
vm.runInContext(html.slice(from, to) + '\n' + line('slotKey') + '\n' + line('hasTag'), ctx);
vm.runInContext(`
  State.pack = { name: 'pack', text: ${JSON.stringify(text)}, songs: songsFromPack(${JSON.stringify(text)}) };
  Object.entries(MUSIC_SLOTS).forEach(([group, list]) => list.forEach(([name, tags]) => {
    if (State.pack.songs.some(s => hasTag(s, tags))) State.assign[slotKey(group, name)] = 'random'; }));`, ctx);
for (const seed of seeds) {
  const out = vm.runInContext(`chosenPack(${JSON.stringify(seed)})`, ctx);
  fs.writeFileSync(path.join(outDir, 'picks_' + seed + '.json5'), out.text);
  console.log(seed + ' ' + out.count + ' songs, ' + out.missed.length + ' missed');
}
