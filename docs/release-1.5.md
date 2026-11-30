# Dragon Warrior Randomizer, TheGobOne Remix 1.5

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

This is a hobby remix of [juef17's fork](https://github.com/juef17/dwrandomizer) of [mcgrew's randomizer](https://dwrandomizer.com/). Seeds and flags are not compatible with either.

Changes since 1.4.1. The 1.4.1 notes still describe the flags, the Zelda II map and the Archipelago tab.

## New map shapes

Pick a shape with Map Style: Generated and the Biome list. Each new biome works at Normal, Small and Very Small.

- Highlands: mountain ranges on high ground. Forest, desert and swamp fill the lower land, wetter ground getting more swamp.
- Provinces: land split into regions of one terrain each, with mountain ridges between some of them.
- Isles: islands joined by bridges. Charlock and the entrances stay off the bridges.
- Serpent: long winding roads of land that fork across the sea.
- Labyrinth: twisting corridors of land walled by mountains and lakes.
- Fjords: a round continent cut by branching sea inlets.
- Continents (Remix) replaces the original Continent. It grows new land from the coasts and mountain ranges of the vanilla map, in a new arrangement. `--biome continent` still picks it.

## Reworked biomes

- Caldera has 1 to 3 rings at random spots (up to 2 on Small, 1 on Very Small). Charlock is in 1 of them and Tantegel is outside every ring.
- Riverlands: the land comes from a heightmap, and rivers run downhill to the coast instead of straight across. Up to 48 rivers at Normal size.
- Wasteland: the land comes from the same heightmap as Riverlands.
- Big Swamp works on Highlands, Provinces, Isles, Serpent, Labyrinth, Fjords and Continents (Remix): the wettest third of the grass, desert and forest turns to swamp.
- Lake on Very Small no longer stalls while drawing a map.

## Site

- Map Style dropdown on the World tab: Generated, Vanilla, Zelda II (BETA), or Random (any of the above). It replaces the separate Random Map and Zelda II Map toggles.
- The 7 new biome choices are marked (new) in the Biome list.
- The Archipelago tab shows a green check when Archipelago accepts the flags and a red X when a flag that is on is refused.
- Download map is offered only when the build made a spoiler log, since the map shows every place.
- The site can be installed as an app, and an installed copy opens without the old link note.
- Site Look (was Site Color) has a Font choice: Pixel, Plain, Monospace or Dyslexia. Dyslexia uses OpenDyslexic, under the SIL Open Font License. The choice is kept in your browser and does not change the ROM.

## Sprites

- 53 more hero sprites, ported from sillydabbit's dabbit edition. The sprite menu has 140 entries.

## Fixes

- Rimuldar can no longer land on a land mass where no key is reachable.
- With Fast Text, the "searched the ground all about" line is no longer cut off.

## Seeds

Old flag codes with Biome Continent now build a Continents (Remix) map, so those seeds give a different map. Seeds with Big Swamp on one of the 7 biomes above also change.
