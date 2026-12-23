// What the site keeps in the browser, run in node: node tests/archipelago/site_state.mjs
// Slices the page's own code out of site/index.html and runs it against a fake localStorage. Exits 1 on the first failed
// check. tests/archipelago/test_site_state.py runs it.
import assert from 'node:assert/strict';
import fs from 'fs';
import path from 'path';
import vm from 'vm';
import { fileURLToPath } from 'url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const html = fs.readFileSync(path.join(ROOT, 'site', 'index.html'), 'utf8');
const between = (from, to) => {
  const a = html.indexOf(from), b = html.indexOf(to, a + from.length);
  if (a < 0 || b < 0) { console.error('site_state: "' + (a < 0 ? from : to) + '" moved in site/index.html; update the markers here'); process.exit(1); }
  return html.slice(a, b);
};
const storage = () => { const m = new Map(); return { m, getItem: k => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: k => m.delete(k) }; };
let n = 0;
const ok = (name, fn) => { fn(); n++; console.log('ok ' + name); };

/* Default presets: an untouched default moves to a new code, an edited or deleted one stays as the player left it. */
const presetCode = between('const PRESET_KEY=', '\nseedDefaultPresets();');
const preset = (seeded, list) => {
  const localStorage = storage();
  if (seeded) localStorage.setItem('dwrSeededPresets', JSON.stringify(seeded));
  if (list) localStorage.setItem('dwrSavedPresets', JSON.stringify(list));
  const ctx = vm.createContext({ localStorage });
  vm.runInContext(presetCode, ctx);
  const run = () => vm.runInContext('seedDefaultPresets()', ctx);
  const now = () => JSON.parse(localStorage.getItem('dwrSavedPresets') || 'null');
  return { run, now, ctx, localStorage, current: vm.runInContext('DEFAULT_PERSONAL_PRESETS[0].flags', ctx) };
};
ok('a new browser gets the default preset', () => {
  const t = preset(); t.run();
  assert.deepEqual(t.now(), [{ name: 'Gob Standard', flags: t.current }]);
});
ok('an untouched default moves to the new code', () => {
  const t = preset(['gob standard:OLDCODE'], [{ name: 'Gob Standard', flags: 'OLDCODE' }]); t.run();
  assert.deepEqual(t.now(), [{ name: 'Gob Standard', flags: t.current }]);
});
ok('a preset the player changed stays theirs', () => {
  const t = preset(['gob standard:OLDCODE'], [{ name: 'Gob Standard', flags: 'MINE' }]); t.run();
  assert.deepEqual(t.now(), [{ name: 'Gob Standard', flags: 'MINE' }]);
});
ok('a default the player deleted stays deleted', () => {
  const t = preset(['gob standard:OLDCODE'], []); t.run();
  assert.deepEqual(t.now(), []);
});
ok('seeding twice changes nothing more', () => {
  const t = preset(['gob standard:OLDCODE'], [{ name: 'Gob Standard', flags: 'OLDCODE' }]); t.run();
  const once = t.localStorage.getItem('dwrSavedPresets'); t.run();
  assert.equal(t.localStorage.getItem('dwrSavedPresets'), once);
});

/* Saved music picks: a pick is a position in the pack, so the title saved with it finds the song after the pack is edited. */
const pickCode = between('const MUSIC_SLOTS={', '/* The ROM and music pack are kept in this browser') + '\n' + between('const PICKS_KEY=', '\nconst hasTag=') + '\nconst hasTag=(song,tags)=>song.uses.some(u=>tags.some(t=>t.toLowerCase()===String(u).toLowerCase()));';
const song = (name, ...uses) => ({ name, uses });
const picks = () => {
  const localStorage = storage();
  const State = { assign: {}, pack: null, packId: 0, emit() {} };
  const ctx = vm.createContext({ localStorage, State });
  vm.runInContext(pickCode, ctx);
  return { State, localStorage, ctx, setPack: p => vm.runInContext('setPack', ctx)(p), savePicks: () => vm.runInContext('savePicks', ctx)() };
};
const KEY = 'Tracks/Town';
ok('a saved pick keeps its song when the pack gains a song in front', () => {
  const t = picks(); t.setPack({ name: 'p', songs: [song('A'), song('B'), song('C')] });
  t.State.assign[KEY] = '1'; t.savePicks();
  t.setPack({ name: 'p', songs: [song('X'), song('A'), song('B'), song('C')] });
  assert.equal(t.State.assign[KEY], '2');
});
ok('a saved pick whose song is gone goes back to the slot default', () => {
  const t = picks(); t.setPack({ name: 'p', songs: [song('A', 'Town'), song('B')] });
  t.State.assign[KEY] = '1'; t.savePicks();
  t.setPack({ name: 'p', songs: [song('A', 'Town'), song('C')] });
  assert.equal(t.State.assign[KEY], 'random');
  const u = picks(); u.setPack({ name: 'p', songs: [song('A'), song('B')] });
  u.State.assign[KEY] = '1'; u.savePicks();
  u.setPack({ name: 'p', songs: [song('A'), song('C')] });
  assert.equal(u.State.assign[KEY], undefined);
});
ok('picks saved before titles were kept still load', () => {
  const t = picks(); t.localStorage.setItem('dwrMusicPicks', JSON.stringify({ name: 'p', assign: { [KEY]: '1' } }));
  t.setPack({ name: 'p', songs: [song('A'), song('B')] });
  assert.equal(t.State.assign[KEY], '1');
});
ok('random and unchanged picks are left alone', () => {
  const t = picks(); t.setPack({ name: 'p', songs: [song('A', 'Town'), song('B')] });
  t.State.assign['Tracks/Cave'] = '0'; t.savePicks();
  t.setPack({ name: 'p', songs: [song('A', 'Town'), song('B')] });
  assert.equal(t.State.assign[KEY], 'random'); assert.equal(t.State.assign['Tracks/Cave'], '0');
});

/* A hand pick the loader would refuse (under 256 bytes, or over 1 bank; the Stat Scroll may use 24780) is left out and listed,
   and the picks that can be placed stay. It used to make the build reject the whole pack. */
ok('hand picks the loader refuses are listed, the others stay', () => {
  const hex = n => 'hex:' + 'aa'.repeat(n);
  const text = JSON.stringify({ single: [{ title: 'Tiny', data: hex(100) }, { title: 'Big', data: hex(9000) }, { title: 'Fine', data: hex(2000) }] });
  const t = picks(); t.setPack({ name: 'p', text, songs: vm.runInContext('songsFromPack', t.ctx)(text) });
  Object.assign(t.State.assign, { 'Tracks/Town': '0', 'Tracks/Overworld': '1', 'Tracks/Cave': '2', 'Tracks/Stat Scroll': '1' });
  t.State.v = {};
  const out = vm.runInContext('chosenPack', t.ctx)('1');
  assert.deepEqual(Array.from(out.missed, m => m.name).sort(), ['Overworld', 'Town']);
  assert.deepEqual(Array.from(out.list, l => l.key).sort(), ['Tracks/Cave', 'Tracks/Stat Scroll']);
});

/* The page's address changes: only a hash with flags or a seed reloads the page, so an in-page anchor does not. */
ok('a hash reloads the page only when it carries flags or a seed', () => {
  const line = html.split('\n').find(l => l.startsWith("window.addEventListener('hashchange'"));
  assert.ok(line, 'the hashchange handler moved');
  let handler, reloads = 0;
  const location = { hash: '', reload() { reloads++; } };
  vm.runInContext(line, vm.createContext({ window: { addEventListener: (type, f) => { handler = f; } }, location, URLSearchParams }));
  for (const [hash, reload] of [['#top', 0], ['', 0], ['#f=IVIAAVCEKACAAAAAAAAAAEAUAAQBAAAAABYCAAAA&s=5&v=1.8.2', 1], ['#s=12', 1]]) {
    reloads = 0; location.hash = hash; handler();
    assert.equal(reloads, reload, 'hash ' + JSON.stringify(hash));
  }
});

/* Comfort options: a tab writes only what it changed, so a 2nd tab with older values cannot undo the 1st. */
const comfortCode = between('let comfortSeen=', "State.on(()=>{ try{ localStorage.setItem('dwrSprite'");
const tab = (localStorage, v) => {
  const handlers = [], State = { v, on: f => handlers.push(f) };
  const ctx = vm.createContext({ localStorage, State, COMFORT: ['flash', 'shake', 'rain'], COMFORT_KEY: 'dwrComfort' });
  vm.runInContext(comfortCode, ctx);
  return { State, fire: () => handlers.forEach(f => f()) };
};
ok('a tab with older comfort values does not undo another tab', () => {
  const localStorage = storage(); localStorage.setItem('dwrComfort', JSON.stringify({ flash: 0, shake: 0, rain: 0 }));
  const one = tab(localStorage, { flash: 0, shake: 0, rain: 0 }), two = tab(localStorage, { flash: 0, shake: 0, rain: 0 });
  one.State.v.flash = 1; one.fire();
  assert.deepEqual(JSON.parse(localStorage.getItem('dwrComfort')), { flash: 1, shake: 0, rain: 0 });
  two.fire();
  assert.deepEqual(JSON.parse(localStorage.getItem('dwrComfort')), { flash: 1, shake: 0, rain: 0 });
  two.State.v.rain = 1; two.fire();
  assert.deepEqual(JSON.parse(localStorage.getItem('dwrComfort')), { flash: 1, shake: 0, rain: 1 });
});
ok('a change back to the first value is written too', () => {
  const localStorage = storage(), t = tab(localStorage, { flash: 1, shake: 0, rain: 0 });
  t.State.v.flash = 0; t.fire();
  assert.deepEqual(JSON.parse(localStorage.getItem('dwrComfort')), { flash: 0 });
});
console.log(n + ' checks passed');
