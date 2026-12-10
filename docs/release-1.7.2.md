# Dragon Warrior Randomizer, TheGobOne Remix 1.7.2 (draft)

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.7.1.

**Seeds change in 1.7.2.** Every seed gets a new checksum, so a 1.7.2 ROM does not match a 1.7.1 ROM for the same flags and seed. Race seeds should be built on 1.7.2.

## Charlock timer

- Running away from a battle no longer keeps the battle timer running. After a run, time walking around counted as Battles instead of Overworld, Caves or Charlock, so Charlock times were far too short.
- Time in Charlock still excludes fights there. Those count under Battles and D Lord.

## Themes and music

- Classic (DW) is a new theme. It keeps the Dragon Warrior look on the Zelda II map too. Plain Classic still switches to the Zelda II look there.
- Theme: Random on the site picks 1 of the 6 original themes, the same pool as the command line. Classic (DW) is not in the pool.
- Theme Music is Off, On or Random. Random picks Dragon Warrior II, III or IV, or Zelda II music from the seed, whatever the theme.
- Randomize Flute Music is a gameplay flag again, not a personal option, so it is part of the seed. With Theme Music on, the flute song stays the vanilla one.

## Zelda II map and shuffle

- Zelda II map, Shuffle and Lock Tantegel no longer say BETA in the command line race card, the build log, the spoiler log or the docs.
- With Open Charlock on a Generated Map, towns, caves, the token and the Return point no longer land inside Charlock's moat.

## Spoiler log

- The veiled Flags & Audio badge no longer shows how many flags are on when Theme or Theme Music is Random, so it does not reveal the roll.

## Fixes

- The fighter's ring and Death Necklace code are placed before any free space is claimed, so later patches cannot land on their bytes.
- The Theme Music log line names the theme music when that is what got dropped, not a music pack.
- The Standard preset text no longer calls Randomize Flute Music a personal option.
- Notes for free space and RAM are up to date.
