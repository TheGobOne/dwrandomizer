# 1.8.2 - Riverlands, chest, throne room stairs and Archipelago fixes #

* Fixed Riverlands maps at Normal size failing to build. With Auto Doors, Responsive Controls and Hurtmore Doors on, more than half of the builds failed after waiting over a minute. They now build in a few seconds, and a map that still fails suggests a smaller map size.
* Fixed chests paying out again on every TAKE after 8 chests were opened in 1 trip. Stair Shuffle and Random Chest Locations can put more than 8 chests in 1 trip. The newest chest now always closes, and an older one can show again when you return to its floor.
* Fixed the stairs between the throne room and the castle floor below leading nowhere with Random Chest Locations or Stair Shuffle on.
* Fixed Normalized XP/Gold with Random Enemy Stats: the weak enemy in the early zones could pay 100 or more XP. It keeps the small XP it is meant to give.
* Fixed Random Key Carry rolling 1 key too few when the swamp cave crossing opens locked doors, which happened mainly in Archipelago.
* Archipelago: a hard reset no longer sends the goal, a patch opened from a room page connects by itself, the Silver Harp is no longer lost for good when you leave the Staff of Rain shrine without opening its chest, and the build shows its warnings and the reason for a failure.
* Site: a race link pasted into an open tab now loads, a refresh after an update no longer mixes the new page with the old randomizer, 2 open tabs no longer undo each other's flash and shake options, a hand-picked song that cannot fit is left out and listed instead of stopping the build, and saved music picks stay on their song when the pack changes.

# 1.8.1 - Chest, OUTSIDE and townspeople fixes #

* Fixed chests that could not be seen or opened: with Random Chest Locations and Randomly Rotate/Mirror Dungeons on, a chest could land in the top left corner of a dungeon floor.
* Fixed OUTSIDE in Charlock with Stair Shuffle on: it could put you back on the throne room stairs, and now it takes you outside Charlock. Ported from [sillydabbit](https://github.com/sillydabbit/dwrandomizer)'s dabbit edition.
* Fixed townspeople drawn off their tile and walking out of step after a Treasure Guards fight in a town. Ported from [sillydabbit](https://github.com/sillydabbit/dwrandomizer)'s dabbit edition.

# 1.8 - Torch crits, DL2 Damage Box, Princess Coordinates and X Search Spot #

* 4 new flags: Torch and Fairy Water Crits, DL2 Damage Box, Princess Coordinates and X Search Spot.
* Princess Coordinates and X Search Spot replace Gwaelin's Love. With Cursed Princess she still gives it.
* With Theme on Random and Theme Music on, the theme the seed picks plays its own music, even with a custom music pack loaded. The pack plays when the seed picks Classic or Winter.
* Torches and Fairy Water thrown in battle count in the Attacks counter.
* Archipelago: No Numbers is no longer allowed, and the Cantlin hint always gives directions to the search spot.
* Fixed Stair Shuffle seeds that could not be beaten, and swamp crossing seeds that counted 1 key twice.
* Fixed chests on rotated dungeon floors that were already empty because a chest on another floor was opened.
* Fixed the cut-off 1st note of the game's own jingles with a custom music pack.

# 1.7.4 - Real tiles for more themes #

* DW2, DW3 and DW4 themes use the real game tiles for the overworld, towns and stairs. The DW2 forest is a 4-tile block, as in the original.
* DW2 and DW3 towns are white on black, like DW4.
* Towns on DW3, DW4, FF1, FF2 and Zelda II blend into the ground they sit on.

# 1.7.3 - Final Fantasy themes, DW2 and DW3 theme accuracy #

* Final Fantasy I and Final Fantasy II themes, each with its own tiles and Theme Music. Pick them on the site, with --theme ff1 or --theme ff2 in the CLI, or with the Archipelago Theme option.
* Increased accuracy and fidelity of DW2 and DW3 themes. DW4 TBD.
* Fix: north-south bridges next to full forests keep their bridge art.
* Archipelago on Linux: each release has a Linux CLI next to dwrandomizer.exe.
* Site: Ctrl+K (Cmd+K on Mac) opens the site search.

# 1.7.2 - Charlock timer, Classic on the Zelda II map, Theme Music Random #

* Running away from a battle no longer keeps the battle timer running, so Charlock and field times are right. Every seed gets a new checksum.
* Classic keeps the Dragon Warrior look on the Zelda II map. Pick the Zelda II theme for the Zelda II look.
* Theme Music is Off, On or Random. Random picks Dragon Warrior II, III or IV, Zelda II or the original music from the seed. The site's Theme list has Random.
* Randomize Flute Music is a gameplay flag again, so it is part of the seed.
* With Open Charlock on a Generated Map, towns, caves and the token no longer land in Charlock's moat.

# 1.7.1 - Zelda II out of beta, spoiler and seed fixes #

* Zelda II Map is no longer BETA. Dragon Warrior III and IV roads on the Zelda II map are sand-colored, so they no longer read as sea.
* Theme: Random can pick Classic too, and a seed keeps its theme on a retry.
* Spoiler log: shows the preset a seed was made with, exact run odds in the Bestiary, and the World Map has no black band.
* Fixed seeds where the swamp crossing could not get its keys, the Radish ending, and the music wait loop with Responsive Controls on.
* Archipelago builds with Run Bank, Hurtmore Doors and Warp Whistle keep their theme music in most seeds.

# 1.7 - Seed Summary, Zelda II roads and interiors #

* Seed Summary: a 1-screen summary after the ending (Run, Combat, Magic, Time Spent, Journey) with new Battles, Wins, Flees, Heals, Hurts and Repels stats and new Menus and Idling timers. After the credits and expanded stats it returns to the summary and waits for A.
* Zelda II map and theme: Safe Roads skip random encounters, darker warm terracotta house and castle interiors replace the light gray town interior palette, and overworld bridges use the rotated Zelda II bridge tile.
* Theme music: re-leveled DW2, DW3, DW4 and Zelda II theme music and jingles to a more consistent volume.
* Name entry no longer accepts a blank name, and Menu Wrapping also wraps the name entry cursor. Gob Standard is updated with a new preset layout, and built-in presets (and personal presets saved without those options) reset the theme to Classic and Spoiler Log to off.
* Build Options now print the full hero name in 1 frame, replacing the old 1-letter name workaround.
* Spoiler log: floor maps now draw the ROM's own tile art and palettes.
* Spoiler log: each spoiler build gets its own world, so a racer without a spoiler log never plays a spoiler world.
* 7 options are now personal: Swap Quick Spell, Modern Spell Names, Noir Mode, Show Death Counter, Show Key & Herb Counter, Shuffle Music and Randomize Flute Music. They no longer change the seed code or ROM checksum.
* Music shuffle and flute music use their own random stream, so turning them on or off no longer changes the map, items or shops.
* Fix: the Archipelago Zelda II theme now builds Zelda II, and `theme: random` picks 1 of the 6 themes.

# 1.6.1 - Theme sound effect fixes #

* Fixed Dragon Warrior II, III, and IV Theme Music sound effects so every spell and action plays its authentic NES sound.
* Heal, Healmore, Hurt, and Hurtmore now play each game's Spell Cast chant instead of mismatched sounds (such as the DW4 elevator on Healmore, DW3 zapper, and DW2 Travel Door / floodgate).
* Dragon Warrior II Outside now plays the DW2 Outside sweep and Return uses the classic rising sweep; Critical Hit uses the classic sound across DW2, DW3, and DW4.

# 1.6 - Visual themes, theme music, and interactive spoiler log #

* Visual themes: 4 new themes alongside Classic, Winter, and Random — Dragon Warrior II, Dragon Warrior III, Dragon Warrior IV, and Zelda II. DW2, DW3, and DW4 also replace town NPCs and the Dragonlord while keeping custom player sprites and Princess Gwaelin intact. Classic on the Zelda II map automatically uses Zelda II tiles.
* Theme Music & SFX: built-in soundtracks for DW2, DW3, DW4, and Zelda II (leveled cleanly to -19 dB), plus DW2/DW3/DW4 jingles and sound effects. Loaded custom music packs stay active on Theme: Random and Classic on the Zelda II map.
* Interactive HTML Spoiler Log: single-file web viewer with overworld and dungeon maps, search, chests, shops, shuffled vendors, bestiary, spell/level tables, build calculator, corrected hints, music list, and Veil mode (hides rolled counts and blocks Ctrl+F). Copy text, seed history, and the CLI race card note when Spoiler Log was on.
* New flag: Auto Doors (`--auto-doors on`). Walk into a locked door to open it automatically when you hold a key (or with Don't Require Magic Keys on).
* Text speed & Instant Text: Fast Text is renamed to Instant Text. The message speed menu offers 3 speeds: Normal, Fast, and Faster (2 letters per frame); Slow is removed. Build Options defaults to Faster text when Instant Text is off. Saves from an older version keep their saved speed number, so Fast loads as Normal, Normal as Fast, and Slow as Faster.
* Expanded stat scroll end screens (area times, item discovery timestamps, and spell learning timestamps, credited to sillydabbit's dabbit edition), improved ending music sync, no stall with Skip Original Credits, and timer/timestamp resets on a new quest.
* North-south bridges draw rotated 90 degrees, and Tuxedo Sam joins the player sprite list.
* Site: Personal Presets now save Theme, Theme Music, Player Sprite, and Spoiler Log, with Gob Standard added as a default Personal Preset.
* Archipelago: added `theme` and `theme_music` options to the YAML, APWorld, and `--ap-patch`; fixed shuffled-map Magic Key reachability; Zelda II Map + Random Map is no longer rejected.
* Fixes: Disable Red Flashes no longer changes the checksum with Bonk Damage on; Bonk Damage "Current HP / 2" stops at 1 HP; fixed Dragonlord fire-breath sound glitch with custom music.

# 1.5.2 - Music pack and NPC fixes #

* Vanilla map: new Shuffle option (BETA). Lite swaps towns with towns and caves with caves, and Deep mixes every place. Lock Tantegel works with Deep.
* Vanilla map with No Shuffle now keeps every town and cave in its original spot, so older Vanilla codes now build the unshuffled map.
* NPC Guillotine no longer removes vendors, innkeepers or the radish vendor, so shops stay reachable.
* Zelda II Map: the token search spot stays at its Zelda II place unless Shuffle Chests & Searches is on. Lite and Deep no longer move it.
* Fixed: Open Charlock on the Zelda II map left no bridge, so the seed could not be won.
* Fixed: with a music pack, a stray sound played after every battle action.

# 1.5.1 - Generated Map names #

* Random Map is now Generated Map, and Random Map Size is now Generated Size. The options and what they do are the same; only the names changed.
* Site: Changelog is a button in the title bar that glows only when there is an entry you have not opened, and the changelog window scrolls.
* Site: added options for font style and size.
* Arle Solis now animates when walking toward the screen.

# 1.5 - New map shapes #

* New biomes: Highlands, Provinces, Isles, Serpent, Labyrinth and Fjords. Each works at every map size.
* Continents (Remix) replaces the original Continent. It grows new land from the coasts and mountain ranges of the vanilla map. `--biome continent` still picks it.
* Caldera has 1 to 3 rings at random spots. Riverlands and Wasteland draw their land from a heightmap, and rivers run downhill to the coast.
* Big Swamp now works on the new biomes and Continents (Remix).
* Lake on Very Small no longer stalls while drawing a map.
* Map Style dropdown on the site: Generated, Vanilla, Zelda II (BETA), or Random (any of the above).
* Site font choice under Site Look: Pixel, Plain, Monospace or Dyslexia (OpenDyslexic).
* 53 more hero sprites, ported from the dabbit edition.
* Fix: Rimuldar can no longer land on a land mass where no key is reachable.
* Fix: with Fast Text, the "searched the ground all about" line is no longer cut off.

# AP support and a Zelda II map #

* New flag: No Sword in Charlock. Erdrick's Sword is never in a Charlock chest, like No Armor in Charlock. Free Charlock turns both on. No Sword in Charlock can be set to Random.
* New flag: Bigger Radiant. Radiant's full radius 7 light lasts 160 steps before it shrinks, twice the original 80. It also starts growing from radius 5 in a cave instead of 3.
* The end stats show Steps with 5 digits.
* Steps stop at 65535. The other end stats and the monster stat counters stop at 9999, the most their 4 digits can show.
* Costs XP no longer shrinks enemy XP of 1024 and up wrongly. No option gives an enemy that much XP (Random Monster XP & Gold stays under 500), so no current seed changes.
* The Bonk Damage counter stops at 9999, like the other counters.
* Custom music: a Stat Scroll song is placed only where the credits can play it. Before, a song of about 8.6 KB could land in another bank and the stat scroll stayed silent.
* Archipelago: the world reads every flag of a 44 character code, so it sees No Sword in Charlock and Bigger Radiant.
* --ap-patch takes the dwr.txt inside an .apdwr file (the .apdwr is a zip).
* The site's Copy text, the race card and the command line log name the BETA flags that are on.
* The spoiler log has section headings. The sections are Settings (version, seed, flags, checksum, and the gameplay flags that are on), Places, Chests, Search spots, Vendors, Notes (Dragonlord, Princess and Flute song) and Hints. Hints shows the corrected text below each hint as "(Corrected text)".
* Flag codes with No Sword in Charlock, Bigger Radiant or Free Charlock are 44 characters (these flags are in the 28th flag byte). Free Charlock forces No Sword in Charlock on, so every Free Charlock code is 44 characters. 40 and 42 character codes still work.
* New flag (beta): Zelda II Map. The overworld is the Zelda II map, with the Dragon Warrior places on its towns, caves and palaces. Cannot go with Random Map. CLI: --z2-map on
* New flag (beta): Zelda II Shuffle. Lite swaps towns with towns and caves with caves; Deep mixes every place. CLI: --z2-map lite or --z2-map deep
* Thanks to Vriaeliss for the Radiant hang report.
* Site: Archipelago tab, replacing the ??? tab. It makes your player YAML and downloads dwr.apworld. The host installs that world file, since this remix is not built into Archipelago.
* New flag (beta): Lock Tantegel. Tantegel stays at the north palace while the rest shuffle (Lite or Deep). CLI: --lock-tantegel on

# 1.3 - TheGobOne Remix #
## Space

- ROM is 256 KB (16 banks, MMC1 as before). The fixed bank is last, bank 7 holds far-call routines, bank 6 holds music packs, and banks 8 to 14 are empty for later features.
- Routines that don't fit the fixed bank run from bank 7 behind a far call. In 300 random flag codes, "Not enough space" failures dropped from 5 to 1.
- The step counter and vertical bridge code use spare bank 0 space, and three patches are 1 to 2 bytes smaller.
- The stat build code runs over unused vanilla penalty code, and the header area ($FFE0-$FFF9) is cleared in every build.
- A build that runs out of room drops the music pack first, then harmless personal options, before the game code is repacked.
- Every empty expansion bank has the original game's reset stub and vectors, so a cart that powers on in 32 KB mode resets the way the original game does.

## Gameplay

- Warp Whistle adds Hauksness as a seventh stop.
- Return and Warp Whistle land on a nearby grass, desert, hills or trees tile.
- Earth biome bridges and raft docks land on the main island, and mountains that cut off islands are opened to hills.
- The Quick Spell battle slot reads ----- until the first cast.
- NPC Guillotine keeps the NPCs the quest needs.
- The Key & Herb counter shows herbs first, then keys, the same order as the item menu.
- Disable Music keeps a music pack's songs out too.

## Fixes

- Fighter's Ring adds exactly 2. Before, it could add 3.
- Disguised Dragonlord: the hint now names the Tantegel throne room, the Tantegel basement and the two shrines instead of "a cave", and reads "The Dragonlord is in *place*, disguised as *look*."
- Disguised Dragonlord: when Princess Gwaelin is the Dragonlord, the King's new line no longer removes the button wait after it.
- Disguised Dragonlord: when the Dragonlord stays in Charlock, the Tantegel merchant keeps his own line.
- Disguised Dragonlord: with Three's Company on, Princess Gwaelin is never the Dragonlord, since you could not bring her to him.
- Build Options text: Original builds are -10%/+3 on their stats, not -3/+10%.
- The Westeros mountain pass stays inside the map edges.

## Site

- Copy and the page link carry gameplay flags and the version, and personal options stay.
- Safe Start works with Random Map off.
- Options show "Needs" and "Off while" tags and grey out when what they need is off. Presets have an Undo button.
- Renamed labels: Discard Flute (was DK Flute), Summer Sale Chance, Death Necklace, Menu Wrapping, Torches in Battle, Custom Spell Names.
- Bad flag codes show their error under the Flags box, keep what you typed, and block Randomize until fixed.
- The checksum shows 16 digits, and the title screen shows the first 6. The Status line reads "Free ROM space: N bytes", the same number the Flag sizes dialog shows.
- On a 1280x720 or similar screen the page fits without scrolling, and the options panel shows more of its list.
- The Search box, Site Color menu and menu rows are easier to click. Tab from the Command menu goes straight to the options.
- Downloads are named DWR.<seed>.<flags>.nes.

## Command line

- New options cover run bank, safe start, flutes, flashing, music, jingles, original credits and menu wrap.
- `--race-card on` prints the version, flags, seed and checksum.
- Odd dropdown values are fixed the same way as on the site, and the CLI says when it repaired a code.
- A seed that is not a whole number from 0 to 18446744073709551615 is an error, not silently changed.
- The CLI and the site give the same checksum and title code for the same flag code and seed. The ROM files can differ in the credits song and, when the sprite is Random, the sprite, because the build picks those from the clock.
- `tools/patchgen.py` works on ROMs of any expansion size.

## Testing

FCEUX and Mesen 2 only. Nestopia and flash carts are not checked.

# 1.2.1 - TheGobOne Remix #
* Random maps: Wasteland and Riverlands grow their land out of open water the way Continent does, with irregular coasts, lakes and islands. Both keep their own terrain mix
* Random maps: Wasteland and Riverlands fill the whole map at Normal size, as Continent does
* Random maps: Caldera builds at Very Small size. Its land limit now fits its round coast
* Riverlands has about twice as many rivers

# 1.2.0 - TheGobOne Remix #
* Site: Random Princess Location and Charlock Inn moved to Quest > Route, Encounter Rate to World > Travel, Summer Sale to Shops & Inns > Prices. The hero box is titled Sprite
* Old flag codes build a different ROM than before: Responsive Controls no longer speeds up hills (that is Fast Hills now), and reduce flashing no longer stops the cursor blinking (that is Disable Cursor Blink now)
* Responsive Controls: a press made during a step where the hero dies is not kept
* Flag codes must be 40, 42 or 44 characters. The command line now refuses other lengths, as the site does
* Command line: `--quick-spell off` also clears Swap Quick Spell, so the flag code matches the site
* Site: presets and pasted codes keep Disable Cursor Blink, like the other comfort options. A pasted Swap Quick Spell only counts with Quick Spell on. Turning Quick Spell off says that Swap went off too. Unused bits and bad characters in a pasted code get their own messages, also for #f= links
* Random maps: every random map now changes for the same flags and seed, Continent included. All racers need the same version; the checksum on the title screen shows a mismatch. The same version still makes the same map for everyone, on the site and the desktop build
* Random maps: towns and caves never go on a bridge, on the Rainbow Drop spot or where Return and Wings land, and every place must be reachable from Tantegel. Before, only Lake and later biomes had these rules
* Random maps: the overworld search spot is never under a town, cave, castle or bridge
* Random maps: Return and Wings never land in a cave or town doorway beside Tantegel
* Random maps: bridges that join land masses are picked evenly from the whole map, and can run north to south. Before, a big map only bridged gaps in its northern part
* Caldera: both passes through the mountain ring always open onto walkable land
* Fast Flute now plays only the climb up the scale from the original song (about 0.8 seconds) instead of all of it sped up. A randomized flute song is still sped up note by note
* New flag: Disable Cursor Blink. The menu cursor arrow stays on instead of blinking. CLI: --cursor-blink off
* New flag: Fast Hills. A step onto a hill takes as long as a step onto grass. It used to be part of Responsive Controls, which no longer changes hills. CLI: --fast-hills on
* Flag codes can now be 44 characters: Fast Hills is in the 27th flag byte. Codes without it stay 40 or 42 characters. Gob Standard now has both new flags on
* Free Charlock no longer starts the Dragonlord fight by itself. You arrive beside him, facing him, and talk to him
* Free Charlock keeps Erdrick's Sword and Erdrick's Armor out of Charlock chests
* Responsive Controls: a direction pressed during the step that starts a battle, a warp or stairs is no longer replayed as a step afterwards. A press during a swamp or other damage step is still kept
* Earth: after a raft ride the hero faces away from the pier, onto the land
* Bridges are drawn along their longer straight run, so the corner of an L-shaped bridge and two north-south bridges side by side look right. The vertical bridge code only goes in when the map has one
* The wobbly coast no longer has a small step due east of the middle
* Site: the Flags field fits a whole 44-letter code, turning Quick Spell off also turns Swap Quick Spell off, and unused bits in a pasted code are reported
* New flag: Swap Quick Spell. With Quick Spell on, SPELL takes the top right slot of the battle window and the quick spell goes under it. It is the first spare bit of a 42-character code. CLI: --quick-spell-swap
* Site: the Run Bank description explains the dots after the bank number, and several option descriptions are reworded
* North-south bridges now have their own tiles: rails down both sides with the deck between them, instead of east-west bridges stacked in a column. They act exactly like other bridges. They show up in Lake, Earth and Riverlands maps
* Caldera, Wasteland, Riverlands and Lake maps have a wobbly, irregular coast with bays and points, instead of a square. Maps for these biomes change again for the same flags and seed
* Caldera, Wasteland, Riverlands and Lake maps now use all 120 rows. Before, the top 2 rows and the bottom row were always water. Maps for these biomes change for the same flags and seed

# 1.1.0 - TheGobOne Remix #
###### Released Nov 13, 2026 ######
* New Biome: Lake. A ring of land around a lake, with Charlock on an island reached by 2 to 4 long bridges
* Flag codes can now be 42 characters. The extra byte holds the biome number for Lake and later biomes. Old 40-character codes build the same ROMs as before
* New Biome: Earth. A map of the world: bridges to Australia, Japan, the Arctic and Antarctica, and rafts (piers: a bridge tile out on the water) between the Americas and Europe, Asia or Africa
* New Biome: Westeros. Charlock is beyond the Wall, which has one pass; Tantegel is south of it; the Neck is swamp
* Biome Random now includes Lake, Earth and Westeros, and the site writes it as a 42-character code
* Responsive Controls: hills no longer slow you down (the original game waits 3 extra frames on every hill step)
* Biome without Random Map does nothing: the CLI and build log now say so, and the site keeps the flag code at 40 letters
* Lake, Earth and Westeros maps are walked from Tantegel before they are used, and redrawn if any town, cave, dock, the Rainbow Drop spot, the Return point or the token spot can't be reached
* Gob Standard preset: Biome Random now picks from all seven biomes (new 42-letter code)
* CLI: new --biome option (continent, caldera, wasteland, riverlands, lake, earth, westeros, random)
* Build Options is renamed: Original, Free Selection, Free Selection Plus, Free Selection Unified, Random. Flag codes are unchanged; the site lists what each one does under the box
* Fixed: with Don't Require Magic Keys on, the king was missing from the throne room and Gwaelin could not be returned (reported by Artorious308)

# 1.0.2 - TheGobOne Remix #
###### Released Nov 10, 2026 ######
* Show Key & Herb Counter shows keys and herbs only again (fairy waters removed), which frees 36 bytes of fixed ROM space

Known issues:
* Some random flag sets fail to build with "Not enough space" (about 1 in 18 random sets). Turn off one of Build Options, Hurtmore Doors or Warp Whistle.
* With every flag on and a large music pack, the pack is skipped and the original music plays.
* With All builds and a large music pack, the music wait loop can be left out on some seeds (the site says "No room for the music wait loop"). Turning off Run Bank makes room.
* The first step off a standstill in towns can take up to 25 frames.
* Tested in Mesen.

# 1.0.1 - TheGobOne Remix #
###### Released Nov 9, 2026 ######
* Auto Stairs skips the stair in the top left of Mountain Cave
* Frees about 70 bytes of fixed ROM space in every build, so more flag sets and music packs fit: spike encounter code, a NOP run in the "continue thy quest" dialogue and dead zone 0 encounter code are now reused

Known issues:
* Some random flag sets fail to build with "Not enough space" (about 1 in 18 random sets). Turn off one of Build Options, Hurtmore Doors or Warp Whistle.
* With every flag on and a large music pack, the pack is skipped and the original music plays.
* The first step off a standstill in towns can take up to 25 frames.
* Tested in FCEUX and Mesen.

# 1.0 - TheGobOne Remix #
###### Released Nov 8, 2026 ######
* Custom music packs: JSON5 packs of FamiTracker modules, with tagged scenes and events (Dn-FamiTracker driver)
* Biome, Safe Start, Encounter Rate, Run Bank, Auto Return, Free Charlock, Quick Spell
* Show Key, Herb & Fairy Water Counter, Disable Screen Shake
* Auto Stairs, Responsive Controls, Fast Flute, DK Flute
* Music keeps its speed in battles and text; walking can drop a beat during a step, never two in a row
* Website with search, a Changed filter, a live ROM space line and Copy

Known issues:
* Some random flag sets fail to build with "Not enough space" (about 1 in 18 random sets). Turn off one of Build Options, Hurtmore Doors or Warp Whistle.
* The first step off a standstill in towns can take up to 25 frames.
* Tested in FCEUX only.

# 3.0 - So many changes! #
###### Released Nov 30, 2021 ######
* Entirely new web-based user interface
* Added tri-state flags for most options. This allows an option to randomly be on or off.
  - Two flags are exceptions, which are "partial" flags
    - "Summer Sale" will only discount about half of the items when set to "partial"
    - "Treasure Guards" will set only about half of important items to be guarded.
* Added tracking of certain stats which will be displayed after the game ending. The following are tracked:
  - Encounters, defeats, and deaths for each monster.
  - The number of times you used each spell.
  - Deaths - The number of times you died.
  - Attacks - The number of times you used the "Attack" command.
  - Crits - The number of times you had an "Excellent Move".
  - Dodges - The number of times an enemy dodged
  - Blocks - The number of times you were prevented from running.
  - Ambushes - The number of times a monster attacked you first.
  - Bonks - The number of times you ran into an obstacle.
  - Play time - In game play time from when you selected message speed until the "Until the dragons return again" text displays.
    - This includes time on the title screen if you have started the game and then reset.
* Added a flag for enabling random chest placement.
* Added stair shuffle to randomize where dungeon stairs go.
* Added alternate algorithm for determining run chances.
  - With this flag on, chances of running will be determines by which map you are on rather than the monster difficulty.
  - This is the same algorithm used when "Random Monster Stats" is on.
* Added "Summer Sale" flag which will discount all weapons and armor by 35-65%
* Added "Random Map Size" option to allow generation of smaller maps.
* Added "Treasure Guards" where a mid-level spike encounter will guard important items.
  - Guarded items are Erdrick's Armor & Sword, Silver Harp, Erdrick's Token, and Stones of Sunlight.
* Added "Randomly Rotate/Mirror Dungeons" which will change the orientation of dungeon maps
  - Maps can be rotated 90, 180, or 270 degrees in addition to being vertically or horizontally mirrored.
* Added a summary tab which will display a summary of what options are set to.
* Added sorting of player inventory based on item index
* Added display of what spells you learned at level up (instead of "thou hast learned a spell").
* Added support for 2-byte XP and Gold drops from monsters
  - Red Dragons now give 350 XP.
  - Golems now give 350 XP.
  - Goldmen now give 650 GOLD.
* Adjusted the player strength growth curve.
* Adjusted the curves for random XP and Gold drops for monsters based on the new values.
* "Short Charlock" now includes the top floor of Charlock unless "Stair Shuffle" is also on.
* Added new sprites:
  - FF4 Edge
  - Plumplim
  - DoaE Guan Yu
  - DoaE Zhang Fei
  - DoaE Zhao Yun
  - DoaE Huang Zhong
  - DoaE Ma Chao
  - DoaE Zhuge Liang
  - DoaE Jiang Wei
  - DoaE Lu Bu
  - Bo Jackson
  - Jerry Rice
  - Barry Sanders

# 2.2.1 - Some balance adjustments
##### Released July 06, 2021 #####
* Maximum STOPSPELL resist is now 9/16
* Maximum SLEEP/DL2 breath chance is now 50%
* New Flag: Scaled Metal Slime XP (32 times level)
  - With this flag Metal Slimes will give XP equal to 32 times your level or 255, whichever is less.

# 2.2 - Armor in Charlock? Yes. And much more!
##### Released Mar 01, 2021 #####
* Added the ability for Erdrick's Armor to be in a chest
* The 3 search spots can now have any unique item: Sword, Armor, Token, Harp, Stones, Death Necklace, Fairy Flute.
   - Death Necklace on a search spot also creates a mini gold grind there.
* Added the ability to use torches and fairy water in battle
* Added a flag for forcing heal/hurt before healmore/hurtmore
* Added a "No Hurtmore" flag
* Changed "Vanilla Map" to "Random Map"
  - Opposite logic, of course
* Fixed picking up the token again after getting the Rainbow Drop
  - The chest/search spot will now be empty instead if you have the drop
* Moved Challenge mode sprites to be flags on the new Challenge tab
* Removed the extra town/cave locations from vanilla map
* Major overhaul of all stat generation
  - Added "make stats consistent" option for this mode for those who want the stats to be a little more sane.
* Also modified algorithms for random weapon prices and random XP.
* Modified the harp to pull lower-tier monsters (Zone 1&2)
* Rimuldar will no longer be required on the first continent if there is an accessible key in a cave
* Major speed increase to map generation (thanks dvj!)
* Removed stray sheild sprite in "Invisible hero" (thanks dwedit!)
* Added an option to disable screen flashing for spell casts
* Added "Permanent Torch" option
  - This will make the minimum viewable area 3x3 in dark areas
  - Torches will have no effect, but radiant still works as expected
* Fixed a bug where HP was not boosted when "Randomize Growth" was off in big swamp mode.
* Made sure there is no item on the overworld if "No Numbers" is enabled.

* Fixed an issue where towns were occasionally placed in improper spots on non-random maps 
* Fixed random sprite choice to not be deterministic
  - The random sprite chosen will no longer depend on the seed number
* Added new sprites:
  - Ms. Pacman Sue
  - FF4 Cecil
  - Yoshi
  - Fixed an error in the Kirby princess carrying sprite

# 2.1.2 - Bug fixes #
##### Released July 28, 2019 #####
* Fixed the slime and red slime sprites

# 2.1.1 - Bug fixes #
##### Released July 28, 2019 #####

* Fixed a bug where selecting the default hero sprite would crash the randomizer
* Fixed a bounds check error in the map code which could crash the randomizer
* Some minor edits to a few sprites.

# 2.1 - More ways to WIN! #
##### Released July 27, 2019 #####

* Cursed Princess mode!
  - In this mode, you can win the game by getting Gwaelin to take a cursed belt from your inventory when you return her to the king.
* Three's Company mode!
  - In this mode, you can win by bringing the princess to the Dragonlord and accepting his offer to join him.
* Vanilla Map option
  - Allows you to play with the original map instead of a randomized one.
* "Chaos Mode" has been removed and separated into multiple options
* Fixed some issues with disabled/randomized music.
  - Music can now be totally disabled aside from instances where it affects game timing
  - All music is now randomized/disabled, including after inn stays, etc.
* New player sprites:
  - Red Slime
  - Metal Slime
  - Dragonlord
  - Jason (Blaster Master)
  - Bomberman
  - Christine (Arkista's Ring)
  - Kirby
  - Lala (Adventures of Lolo)
  - Lolo (Adventures of Lolo)
  - Pac-Man
  - Ms. Pac-Man
  - Inky
  - Blinky
  - Pinky
  - Clyde
  - Slime (Dragon Quest franchise)
  - Mike (Star Tropics)
  - Waluigi (Mario franchise)
  - Wario (Mario franchise)
  - Doran (Dragon Warrior IV)
  - Tov the Dog (Dragon Warrior IV)
  - Yeti (Dragon Warrior IV)
* The wizard now takes the token as well as the staff/stones when you receive the rainbow drop.
* An option to make metal slimes always run, even when you have low strength.
* "Search" now opens a treasure chest instead of just telling you one is there.
  - It's still faster to use "Take"
* Added an option to change to modern Dragon Quest spell names
* Fixed a bug in Death Necklace max HP calculations
  - This fixes an issue where HP was 1 lower than it should have been with the necklace equipped.
* Some tweaks to map generation which should make them more interesting

# 2.0.6 - Bug fix for potential soft lock #
##### Released Aug 6, 2018 #####

* Fixed an issue where Brecconary being on a different continent from Tantegel Castle could create a soft lock if the swamp cave is inside Tantegel.
  - Brecconary will now always be on the same continent as Tantegel if the swamp cave is in Tantegel.
* Fixed the Fairy Water text for female characters (his -> her).

# 2.0.5 - Bug fix for the new sprites #
##### Released Jul 31, 2018 #####

* This fixes an issue with some of the new sprites where some randomizer changes made their way into the sprite code.
* Affected sprites:
  - Black Belt
  - Black Mage
  - Black Wizard
  - Master

# 2.0.4 - Bug Fixes and New Sprites #
##### Released Jul 29, 2018 #####

* Some tweaks to Chaos Mode
  - Raised Dragonlord form 1's minimum HP to 81
  - Removed abilities from the "wet noodle" monster
  - Restricted the amount of XP given by the "wet noodle" (16-64XP)
  - Fixed the REPEL table so that Chaos Mode enemies will be repelled based on their new stats
* Fixed a bug with forced encounters where running did not always push you back a space
* Fixed a bug where the player could be placed in the water by the return spell under certain conditions
* Added a bunch of new sprite options

# 2.0.3 - Fixed another swamp cave issue #
##### Released Feb 3, 2018 #####

* Fixed an issue where when Tantegel and Garinham were connected by the swamp cave, they would end up on the same continent, creating a map that was not able to be completed.

# 2.0.2 - Bug fixes and tweaks to Chaos Mode #
##### Released Jan 20, 2018 #####

* Fixed an error in the player stat generation
  - A bug was causing player stats to be higher than intended
* Added a slight HP boost to lower levels in Big Swamp Mode
* Changes to (attempt to) ensure that at least one enemy in early zones is beatable at level 1. The lowest strength enemy will have no more than 5HP
* Changed the run chance calculations in chaos mode
  - Running chance in chaos mode is now based on map index rather than enemy index, since enemy index is fairly meainingless in this mode. Charlock will be the hardest place to run, followed by other dungeons, followed by Hauksness and Charlock (top floor), and easiest in the overworld. This should help with progression to level 2 as well.
* Fixed a problem with bridge placement
  - Bridges shouldn't be placed where walkable tiles are located to the north or south of them
* Fixed a problem where Rimuldar could be placed on the wrong continent if the swamp cave was located in Garinham
* Fixed a UI crash in the title screen generation
* Made the random seeds in the UI more random
  - The random seeds in the UI were not so random on Windows.
  - Changed the UI such that a new random seed is chosen after generating a ROM.


# 2.0.1 - Bugfix #
###### Released Oct 10, 2017 ######

* Fixed a read overrun in death_necklace()
  - This was causing a rom difference and checksum mismatch.
  - Bug did not affect gameplay.


# 2.0 - Complete rewrite, split continents and more #
###### Released Oct 7, 2017 ######

* From scratch rewrite using C, C++ and the Qt toolkit.
* Split continents can now occur, causing the swamp cave to be required
* Some NPCs have been moved or removed
   * The roving guard in the throne room has been sacked
   * The old man in the Garinam item shop has been moved
   * The weapon shop in Cantlin now contains 4 counter tiles - the owner can no longer hide!
* Chaos mode
    * Randomizes all enemy stats including Dragonlord form 1.
    * Randomizes experience requirements for levels.
    * Dragonlord form 2 will have between 100 and 230 HP.
    * Dragonlord form 2 could have `SLEEP` or `HEAL`, but also is more susceptible to `STOPSPELL`.
* More speed options
    * Fast Text and Speed Hacks are now separate options
    * Open Charlock - no Rainbow Drop required.
    * Short Charlock - No need for torches because there's no dungeon, just straight to the Dragonlord's floor.
    * Added an option to not require keys for opening doors.
* Big Swamp option - most of the overworld will be filled with swamp.
* Added player sprite options. The player sprite can be changed when generating a ROM.
* Fixed an issue where the player could obtain multiple flutes/tokens if they were in a chest.
    * This would clutter the inventory since they are unable to be discarded.

# 1.3-rc1 - Lots of balance changes and improvements #
###### Pre-release - Released Dec 11, 2016 ######

* Graphical interface! DWRandomizer now has a GUI for a better user experience.
* There is now a Windows installer for DWRandomizer - it will now be added to the start menu.
* The ROM output directory can now be specified in the GUI or from the command line via the `--output-dir` option
* Fixed the Cantlin NPC dialog when the overworld item is more than 100 steps from the castle.
* Added back the silver harp.
   * The NPC in the Northern Shrine will now always have the Staff of Rain.
   * Enemies summoned by the harp will now be a random set of 8 different enemies.
* Buffed some of the weaker spells.
  - `HEAL` now has a range of 18-25 HP.
  - `HURT` now has a range of 9-16 HP.
* Menu wrap-around.
  - Various menus in the game will now have the cursor wrap from top to bottom *(optional)*.
* The Death Necklace will now always appear in it's chest the first time. You can still only get one.
* Death Necklace now has an *optional* function other than cursing you. It can give a +10 ATK at the expense of 25% of your HP (you are still cursed).
* Some enemy balance changes:
  - Reduced Droll HP from 35 to 20
  - Reduced Poltergeist HP from 26 to 23
  - Reduced Specter HP from 48 to 33
  - Reduced Goldman HP from 110 to 35
* Some changes to zone randomization:
  - Zones 1 and 2 will now have Wolf and below only.
  - Tantegel will have 2 of each of these zones surrounding it
    * Zone 1 will be to the east and west
    * Zone 2 will be to the north and south
  - All other zones will be random (using a new algorithm)
    * The new algorithm ensures each zone will appear on the overworld no more than 5 times.



# 1.2.1 - Some bug fixes #
###### Released Aug 6, 2016 ######

* Fixed an issue where Garin's Grave and Tantegel Basement weren't randomized
* Moved "speed hacks" option to a top level question.



# 1.2 - Speed hacks and maps are now more random! #
###### Released Aug 5, 2016 ######

* A new option --speed-hacks (-H) has been added to speed up text and some other aspects of the game.
* Tantegel Castle is no longer confined to its original zone from the vanilla game. Zone 0 will be moved to accomodate.
* A few incorrect monster stats have been fixed:
* Droll HP has been reduced from 43 to 35 (this is what the GBC/SNES release has it as)
* Werewolves will now give 95 XP and 155G instead of 120/185. This also matches values from the GBC/SNES release.
* Gold drops will now always be the maximum amount instead of a random percentage. This is also in line with the re-releases.
* Fixed a bug where Charlock castle could be obstructed, thus making the game impossible to finish.
* Fixed a bug where the program would occasionally get stuck when generating the map.



# 1.1.2 - Growth refinement #
###### Released Jun 25, 2016 ######

Some refinement to growth curves

* Minor changes to growth curves - buffed hp/agi, nerfed str/mp
* Also removed the IPS generation question from prompts (few will want this)
* Specifying --ips on the command line will still generate this file



# 1.1.1 - Fixed a crash #
###### Released Jun 7, 2016 ######

* Fixed an issue where the program crashed when formatting the title screen with short seed numbers.



# 1.1 - Game length improvements #
###### Released Jun 6, 2016 ######

* Added `--fast-leveling` (`-f`) and `--very-fast-leveling` (`-F`) options.
* The XP requirements for each level will be 75% and 50% of normal, respectively.
* Refined the player growth curves so that the average level to finish the game is level 15.
* Raised the encounter rate in zone 0 to the same as other zones
* Added randomizer version, flags, and seed number to the title screen
* Fixed xp/gold drops for Drakeema
* These values have been wrong since the first version - thanks to @gameboy9 for catching this



# 1.0 - We're stable boyz! 1.0!! #
###### Released Apr 26 ######

* Added an IPS checksum and IPS file generation.
* This version has no gameplay differences from 1.0-rc2



# 1.0-rc2 - Minor bug fixes and tweaks #
###### Pre-release - Released Feb 29, 2016 ######

What's New?

* Added a new exit from the Tantegel throne room. Now you can die even faster!
* Moved the maximum spell level in ultra to 16 from 20. Too many grindfests resulted from learning HEALMORE at 20.
* Fixed a bug in normal rando where `HEALMORE` was being moved to level 8 instead of `REPEL`.
* Removed the Silver Harp and replaced it with a key.
* Changed Erdrick's Token chest to contain a key instead of gold if the token is on the ground.
* Fixed a bug where towns were occasionally being placed on top of other towns/castles.



# 1.0-rc1 - 1.0 Release Candidate 1! Randomly Generated Map and More! #
###### Pre-release - Released Jan 12, 2016 ######

Generated Overworld!

* A new overworld map can be generated with each seed. This is enabled by default
* The enemy for forced encounters are now randomized in ultra mode. Also, on generated maps, the golem encounter is moved into Charlock's Throne Room (kind of a miniboss guarding Dragonlord).

No more command line needed!

* When the randomizer is run without options (or drag and drop), you will be prompted for options, removing the need to run from the command line to customize options.

Other stuff...

* Random enemies in Charlock are now limited to Werewolf and above for ultra mode (it was too easy).
* The token location (or whatever replaces it) is now randomized. An NPC in Cantlin will tell you where it is.
* Fixed a grammatical error which has irritated me since 1989.



# 0.9.6 - Ultra Rando Mode Engage! #
###### Pre-release - Released Dec 28, 2015 ######

New Ultra Rando Mode!

* New options for a "no holds barred" approach to player growth, enemy spells,
    enemy zones, and spell learning. This makes them (almost) completely random.
* All spells will be learned by level 20, and enemies in zones 0 and 1 are limited
    to no tougher than scorpions.

This version also includes minor tweaks to zone randomization in normal mode.



# 0.9.5 - Bug Fix! #
###### Pre-release - Released Dec 22, 2015 ######

* Fixed an issue where the game could end up with no Erdrick's Armor or no Fairy Flute.



# 0.9.4 - More randomization! #
###### Pre-release - Released Dec 22, 2015 ######

* Added randomization of player HP, MP, strength, and agility (+/- 20%).
* Added randomization of spell learning levels (+/- 2).
* Added shuffling of Erdrick's Armor, Fairy Flute, and Erdrick's Token locations.
* Patched Northern Shrine to be accessible without the harp.



# 0.9.3 - Cave shuffle fix and Kol shop fix #
###### Pre-release - Released Dec 7, 2015 ######

* The weapon shop in Kol is now randomized.
* Fixed an issue with the swamp cave south exit being moved improperly.



# 0.9.2 - More bug fixes, tweaks, and random shops! #
###### Pre-release - Released Dec 6, 2015 ######

* Weaon shops are now randomized! (Except for Kol, which will be fixed next release)
* `REPEL` will now be learned at level 8.
* `HEAL` will now have a range of 10-25 instead of 10-17.
* Shortened the output filename for better readability on Everdrive.
* Removed the possibility of Axe Knight having strong fire breath
* Several tweaks to avoid a few potentially unwinnable situations.
* Dragonlord HP tweaks:
  - Dragonlord form 1 will now have 100HP
  - Dragonlord form 2 will be random between 150-165HP (Always the same on the same seed)
* Fixed some issues with pattern randomization
* Fixed stopspell resistance
  - Enemies with newly obtained magic now have lower stopspell resistance



# 0.9.1 - Bugfix for initial beta #
###### Pre-release - Released Dec 2, 2015 ######

* Added fix for fighter's ring. It now adds +2 to attack. Special thanks to Zombero for supplying the ips patch for this.
* Tweaks to cave shuffle to mitigate a potential unwinnable situation.
* Lowered Dragonlord's HP to make him beatable at level 18.
* Tweaks to enemy zone randomization.
* Tweaks to town shuffle.
* Tweaks to enemy patterns.
* Fixed rom version detection to work on overdump roms.
* Fixed a bug in chest randomization where large gold chests were not as abundant as intended.
* Some output filename tweaks. This should be more readable on everdrive.
* Added more info to the README



# 0.9.0 - Initial Beta release. #
###### Pre-release - Released Dec 1, 2015 ######

* Initial Beta
