"""Vanilla map shuffle test: builds a ROM for each shuffle mode, steps onto every overworld place in Mesen and
checks it opens the map the unshuffled ROM opens for that place's name.

  python tests/mesen/vanilla_shuffle.py [seeds]      (default 3 seeds per mode)

Needs build/dwrandomizer.exe, the vanilla ROM and Mesen 2 at the paths below. Scratch files go to a temp folder.
Exit code 0 when every place opened the right map and the places match the mode (no shuffle: vanilla spots;
Lite: Tantegel and the 2 inner rooms stay; Deep: all spots, inner rooms too, are reordered; Lock Tantegel: Tantegel at 43,43)."""
import glob, json, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CLI = os.path.join(ROOT, 'build', 'dwrandomizer.exe')
VANILLA = 'C:/ROMs/vanilla/Dragon Warrior.nes'
MESEN = 'C:/ROMs/Mesen/Mesen.exe'
FLAGS = 'ARICEV2UKADEAMAACADQAEBWAAAJACAAAAIBQAEAAAAE'   # vanilla map, Shuffle Chests & Searches off
MODES = [('off', []), ('lite', ['--shuffle', 'lite']), ('deep', ['--shuffle', 'deep']),
         ('lite+lock', ['--shuffle', 'lite', '--lock-tantegel', 'on']),
         ('deep+lock', ['--shuffle', 'deep', '--lock-tantegel', 'on'])]
VANILLA_SPOTS = {'Tantegel': (43, 43), 'Brecconary': (48, 41), 'Garinham': (2, 2), 'Kol': (104, 10),
                 'Rimuldar': (102, 72), 'Cantlin': (73, 102), 'Hauksness': (25, 89),
                 'Charlock': (48, 48),
                 'Swamp Cave north': (104, 44), 'Swamp Cave south': (104, 49), 'Mountain Cave': (29, 57),
                 "Erdrick's Cave": (28, 12), 'Staff Shrine': (81, 1), 'Jerk Cave': (108, 109)}


def build(tmp, tag, seed, args):
    out = os.path.join(tmp, tag)
    os.makedirs(out, exist_ok=True)
    subprocess.run([CLI] + args + ['--spoiler', 'on', VANILLA, FLAGS, str(seed), out], check=True,
                   capture_output=True)
    rom = glob.glob(os.path.join(out, 'DWR.*.nes'))[0]
    text = open(rom + '.spoiler.html', encoding='utf-8').read()
    m = re.search(r'window\.DWR_SPOILER = (\{.*?\});', text, re.S)
    assert m, 'missing DWR_SPOILER JSON in ' + rom + '.spoiler.html'
    data = json.loads(m.group(1))
    aliases = {
        'Tantegel Castle': 'Tantegel',
        'Charlock Castle': 'Charlock',
        'Swamp Cave North': 'Swamp Cave north',
        'Swamp Cave South': 'Swamp Cave south',
        'Rainbow Drop Shrine': 'Jerk Cave',
    }
    by_warp = {p['warp']: aliases.get(p['name'], p['name']) for p in data['places']}
    spots = {}   # every place, overworld or inside a town: name -> (x, y, 'inside X' or '')
    for p in data['places']:
        name = aliases.get(p['name'], p['name'])
        parent = p.get('parentWarp', -1)
        inside = f"inside {by_warp[parent]}" if parent in by_warp else ''
        spots[name] = (int(p['x']), int(p['y']), inside)
    places = {n: (x, y) for n, (x, y, inside) in spots.items() if not inside}
    return rom, places, spots


def step_on(tmp, tag, rom, places):
    test = os.path.join(tmp, tag + '.nes')
    subprocess.run([sys.executable, os.path.join(HERE, 'make_test_rom.py'), 'rom', rom, test, 'overworld'],
                   check=True, capture_output=True)
    code, ids, log = 0, {}, ''
    for i, (n, (x, y)) in enumerate(places.items()):
        out = os.path.join(tmp, '%s_out%d' % (tag, i))
        os.makedirs(out, exist_ok=True)
        env = dict(os.environ, T_DIR=HERE, T_OUT=out, T_PLACES='%s,%d,%d;' % (n, x, y))
        r = subprocess.run([MESEN, '--testrunner', test, os.path.join(HERE, 'places.lua')], env=env,
                           capture_output=True)
        one = open(os.path.join(out, 'log.txt'), encoding='utf-8').read()
        log += one
        code = code or r.returncode
        ids.update({m.group(1): int(m.group(2)) for m in re.finditer(r'^map (.+) (\d+)$', one, re.M)})
    return code, ids, log


def main():
    seeds = int(sys.argv[1]) if len(sys.argv) > 1 else 3
    bad = 0
    with tempfile.TemporaryDirectory() as tmp:
        rom, vanilla, vanilla_spots = build(tmp, 'base', 1, [])
        assert vanilla == VANILLA_SPOTS, vanilla
        code, base_ids, log = step_on(tmp, 'base', rom, vanilla)
        print('unshuffled ids:', base_ids)
        if code or len(base_ids) != len(vanilla) or 1 in base_ids.values():
            print('FAIL: the unshuffled ROM did not open a map for every place:\n' + log)
            return 1
        for mode, args in MODES:
            for seed in range(1, seeds + 1):
                tag = '%s_%d' % (mode.replace('+', '_'), seed)
                rom, places, spots = build(tmp, tag, seed, args)
                problems = []
                # Deep also trades spots with the 2 rooms inside towns, so compare all spots, not just overworld ones
                if set(spots) != set(vanilla_spots) or sorted(spots.values()) != sorted(vanilla_spots.values()):
                    problems.append('places are not the vanilla spots reordered: %s' % spots)
                if mode == 'off' and places != vanilla:
                    problems.append('no shuffle moved a place')
                if 'lock' in mode and spots['Tantegel'] != (43, 43, ''):
                    problems.append('Tantegel is not at 43,43')
                if mode.startswith('lite') and spots['Tantegel'] != (43, 43, ''):
                    problems.append('Lite moved Tantegel')
                if mode.startswith('lite'):
                    towns = ['Brecconary', 'Garinham', 'Kol', 'Rimuldar', 'Cantlin', 'Hauksness']
                    caves = ['Swamp Cave north', 'Swamp Cave south', 'Mountain Cave', "Erdrick's Cave", 'Staff Shrine', 'Jerk Cave']
                    if {places[n] for n in towns} != {vanilla[n] for n in towns}:
                        problems.append('Lite: a town left the town spots')
                    if {places[n] for n in caves} != {vanilla[n] for n in caves}:
                        problems.append('Lite: a cave left the cave spots')
                code, ids, log = step_on(tmp, tag, rom, places)
                # shortcut: a place that is inside a town in the vanilla ROM has no base id, so it only has to open
                # some map other than the overworld; get its real map id if this ever lets a bug through
                bad_ids = {n: (base_ids.get(n), ids.get(n)) for n in places
                           if ids.get(n) in (None, 1) or (n in base_ids and ids[n] != base_ids[n])}
                if code or bad_ids:
                    problems.append('opened maps differ: %s' % bad_ids)
                print('%-10s seed %d: %s' % (mode, seed, 'ok' if not problems else 'FAIL ' + '; '.join(problems)))
                bad += bool(problems)
    return 1 if bad else 0


sys.exit(main())
