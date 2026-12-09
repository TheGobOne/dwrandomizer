# Dragon Warrior Randomizer, TheGobOne Remix 1.7.1

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.7.

## Zelda II map

- Zelda II Map is no longer marked BETA on the site. Its options (Map Style, Shuffle and Lock Tantegel) have no BETA tags, and the Shuffle text no longer warns that seeds may change.
- Dragon Warrior III and Dragon Warrior IV themes draw roads in sand on the Zelda II map, so roads no longer read as sea. The sea keeps its blue.

## Themes and music

- Theme: Random can now pick Classic as well as Winter and the custom themes, and a seed always gets the same theme, even on a retry.
- Archipelago builds with Run Bank, Hurtmore Doors and Warp Whistle keep their theme music in most seeds.
- Fixed the music wait loop with Responsive Controls on.

## Seed generation

- Music draws use their own random stream, so music flags no longer change the rest of the seed.
- Fixed seeds where the swamp crossing could not get its keys. When Garinham stands on another land mass from Tantegel, the key check now counts both locked doors at the swamp.
- Begin a New Quest clears the play timer and stat counters.
- The "not enough space" message names only the flags that, turned off alone, make the seed fit. The command line explains which flags to turn off when a build runs out of room.

## Flags

- Swap Quick Spell, Modern Spell Names, Noir Mode, Show Death Counter, Show Key & Herb Counter, Shuffle Music and Randomize Flute Music are personal options. They change the ROM after the checksum, so they no longer change the seed.
- Summer Sale set to Random in an old flag code now reads as Random on the command line, the site and Archipelago.
- An old 40-letter code with Random biome now reads as Random over every biome on the command line, as it does on the site.
- Fixed a flag code whose biome bits were left over when the biome byte was set: the command line and the site now read it the same way.
- Flag codes in lowercase work from the command line, and the command line reports Zelda II flag values it does not recognize.
- Archipelago: Free Charlock clears the same 4 flags (Cursed Princess, Three's Company, Radish Finish, Disguised Dragonlord) as the site and the command line.

## Spoiler log

- Turning on the Spoiler Log gives a different world for the same flags and seed, so a racer cannot build a spoiler log for someone else's race seed.
- Spoiler floor maps draw the ROM's own tile art, with the ROM's palettes.
- The spoiler log shows the preset a seed was made with (built-in or your own) in the header, on the Flags panel and in the plain text copy.
- Veiled panels are shorter, so the panels below them stay in view. While veiled, the progress bars show only what you marked done, and All Flags moves its counts out of the title.
- The World Map is square, so it has no black band above it.
- Run odds in the Bestiary use the game's exact roll math. Alternate Running and Random Monster Stats both mark the odds as a guide, since the map sets them.
- Rows for the Charlock Inn and the Cantlin innkeeper match the ROM when the Disguised Dragonlord is on. Inns and key shops the Disguised Dragonlord took over leave the tables and the cheapest picks, and the Charlock Inn shows its real spot.
- The same key item in several places (such as Cursed Belt) is numbered: Cursed Belt 1, 2, 3.
- Empty panels say so (no Build Notes, no Summer Sale, vendors in their vanilla towns, no rotated floors, no spikes or guards).
- Press / to open the search, as well as Ctrl+K. The search list opens toward the side with room, and nav labels stay on 1 line.

## Site

- A flag search that starts with "personal" (4 letters or more) lists all personal options.
- Invisible Hero and No Numbers are in a Challenge section on the Quest tab.
- Flag text is clearer for Open Charlock, Short Charlock, Easy Charlock, Speed Hacks and Normalized Monster XP/Gold. The Standard preset texts say the published codes hold personal options.

## Fixes

- Fixed a bug in the Radish ending.
