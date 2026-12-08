# Dragon Warrior Randomizer, TheGobOne Remix 1.6

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.5.2.

## Visual themes

Pick a look from the new Theme menu (personal option, does not change the checksum):

- 4 new themes alongside Classic, Winter, and Random: Dragon Warrior II, Dragon Warrior III, Dragon Warrior IV, and Zelda II.
- Each theme updates overworld, town, and cave tiles and palettes.
- Dragon Warrior II, Dragon Warrior III, and Dragon Warrior IV also replace town NPCs and the Dragonlord while keeping custom hero sprites and Princess Gwaelin intact.
- Classic on the Zelda II map automatically uses Zelda II overworld tiles.

## Theme music and sound effects

- Built-in Theme Music (personal option under Theme) adds full custom soundtracks for Dragon Warrior II, Dragon Warrior III, Dragon Warrior IV, and Zelda II, leveled cleanly to -19 dB.
- Dragon Warrior II, Dragon Warrior III, and Dragon Warrior IV also include matching jingles and sound effects.
- If you load a custom music pack, your pack stays active on Theme: Random and Classic on the Zelda II map. Picking a theme with Theme Music on plays that theme's soundtrack unless you turn Theme Music off.

## Interactive spoiler log

- Spoiler logs now generate as a self-contained HTML viewer instead of a plain text file.
- Includes interactive overworld and dungeon maps, search, chests, shops, shuffled vendors, bestiary, spell and level tables, a hero-name build calculator, corrected hints, and custom music track lists.
- Veil mode blurs every panel, hides rolled counts in headings, and blocks Ctrl+F until you reveal a section.
- Spoiler Log changes the checksum so spoiler and non-spoiler builds stay distinct; Copy text, seed history, and the CLI race card now note when Spoiler Log was on.

## Gameplay and quality of life

- **Auto Doors** (new flag, `--auto-doors on`): walk into a locked door to open it automatically when you hold a key (or with Don't Require Magic Keys on).
- **Text speed and Instant Text**: Fast Text is renamed to Instant Text. The in-game message speed menu now offers 3 speeds: Normal, Fast, and Faster (2 letters per frame, with a cleaner letter blip); Slow is removed. Build Options defaults to Faster text when Instant Text is off.
- **North-south bridge art**: vertical bridges now draw rotated 90 degrees instead of reusing the horizontal bridge tile.
- **Stat scroll**: expanded post-credits end screens (area times, item discovery timestamps, and spell learning timestamps, credited to [sillydabbit's dabbit edition](https://github.com/sillydabbit/dwrandomizer)), with improved ending music sync, no stall with Skip Original Credits, and timer/timestamp resets when starting a new quest on an existing save.
- **Tuxedo Sam**: added as a new player sprite.

## Site and presets

- Personal Presets now save and restore Theme, Theme Music, Player Sprite, and Spoiler Log alongside your gameplay flags.
- Added **Gob Standard** as a default Personal Preset on first visit.
- Theme Music appears as an indented toggle under Theme and activates only for themes that include music.

## Archipelago

- Added `theme` and `theme_music` options to the player YAML, APWorld, and CLI `--ap-patch`.
- Fixed a critical map-generation issue where shuffled Archipelago maps could lock Magic Keys behind a door because map validation assumed DWR chest keys were still present.
- Zelda II Map paired with Random Map is no longer rejected by the APWorld.

## Fixes

- Disable Red Flashes no longer changes the checksum when Bonk Damage is on.
- Bonk Damage "Current HP / 2" now stops at 1 HP instead of killing the hero.
- Fixed a Dragonlord fire-breath sound glitch when playing with custom music or Theme Music.
- Fixed Zelda II map reachability edge cases and improved cave/forest/palace tiles.

## Seeds and saves

- Saves from an older version keep their saved text speed number, so Fast loads as Normal, Normal as Fast, and Slow as Faster.
- Flag codes using Auto Doors are 44 characters; older 40 and 42 character codes still work.
