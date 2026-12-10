# Dragon Warrior Randomizer, TheGobOne Remix 1.7.2

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.7.1.

**Seeds change in 1.7.2.** Every seed gets a new checksum, so a 1.7.2 ROM does not match a 1.7.1 ROM for the same flags and seed. Race seeds should be built on 1.7.2.

## Charlock timer

- Running away from a battle no longer keeps the battle timer running. After a run, time walking around counted as Battles instead of Overworld, Caves or Charlock, so Charlock times were far too short.
- Time in Charlock still excludes fights there. Those count under Battles and D Lord.

## Themes and music

- Classic keeps the Dragon Warrior look on the Zelda II map. Before, Classic switched to the Zelda II tiles and music there. Pick the Zelda II theme for that look.
- The site's Theme list has Random. It picks 1 of the 6 themes from the seed, the same pool as the command line.
- Theme Music is Off, On or Random. Random picks Dragon Warrior II, III or IV, or Zelda II music, or the original music (Classic), from the seed, whatever the theme. The spoiler log shows it as Random: <soundtrack>.
- Archipelago: `theme_music: random_set` picks the same way.
- Randomize Flute Music is a gameplay flag again, not a personal option, so it is part of the seed (the songs differ in length). Theme Music never replaces the flute song, so a Randomize Flute Music song still plays.

## Generated map

- With Open Charlock, towns, caves and the token no longer land in Charlock's moat.

## Spoiler log

- Veiled Chests & Search Spots, Overworld Places and All Town Shops panels no longer show their counts in the title. The counts are inside the veil.

## Fixes

- The fighter's ring and Death Necklace code are placed before any free space is claimed, so later patches cannot land on their bytes.
- Return to Town and Warp Whistle code moves to bank 7 when it has room, leaving the fixed bank room for the music wait loop.
- The out-of-room log line names the theme music when that is what got dropped, not a music pack.
- The Standard preset text no longer calls Randomize Flute Music a personal option.
- Archipelago on Linux: the host default now points to a Linux randomizer build, and the setup guide has the build steps.
