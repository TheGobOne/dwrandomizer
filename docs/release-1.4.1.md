# Dragon Warrior Randomizer, TheGobOne Remix 1.4.1

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

This is a hobby remix of [juef17's fork](https://github.com/juef17/dwrandomizer) of [mcgrew's randomizer](https://dwrandomizer.com/). Seeds and flags are not compatible with either.

Changes since 1.4. The 1.4 notes still describe the flags, the Zelda II map and the Archipelago tab.

## Flags

- Bigger Radiant: the full radius 7 light lasts 160 steps before it shrinks, twice the original 80.
- No Sword in Charlock can be set to Random.
- Free Charlock off gives No Armor in Charlock and No Sword in Charlock back the values they had before.
- Zelda II Shuffle: Lite moves Tantegel among the palaces. 1.4 said it stayed put. Lock Tantegel keeps it at the north palace. Deep mixes every place. The Golem and the town-near rule are gone from the shuffle.

## Fixes

- Bigger Radiant could hang the game in a cave. Fixed. Thanks to Vriaeliss for the report.
- A Stat Scroll song is placed only in the bank the credits can play from. Before, a long song could land elsewhere and the stat scroll stayed silent.
- The Bonk Damage counter stops at 9999, like the other counters. Before, it wrapped to 0000.
- Costs XP no longer shrinks enemy XP of 1024 and up wrongly. No option gives an enemy that much XP (Random Monster XP & Gold stays under 500), so no current seed changes.
- Flag codes with No Sword in Charlock or Bigger Radiant are kept when the generator rewrites a code (command line options, repaired codes, Archipelago patches, the race card).
- Archipelago: the world reads every flag of a 44 character code, so it sees No Sword in Charlock and Bigger Radiant.

## Map and spoiler log

- The result popup has a Download map button. The PNG is drawn from the ROM's tiles and palette, with place names, 8x8 zone outlines, and each zone's monster pictures.
- The spoiler log has section headings: Settings, Places, Chests, Search spots, Vendors, Notes and Hints.
- The spoiler log adds the flute song, the vendors, the Dragonlord and princess notes, and Zelda II place names. Each hint shows its corrected text below it.

## Site

- The ROM popup says in plain words that custom music may slow down when the game is busy.
- The separate /z2beta page is removed. The Zelda II map is on the main site.

## Other changes

- The end stats show Steps with 5 digits. Steps stop at 65535. The other end stats and the monster stat counters stop at 9999, the most their 4 digits can show.
- The site's Copy text and race card name the BETA flags that are on.
- The Make it fit button is removed.
- The page fits a desktop window up to 1400 px high.
- `--ap-patch` takes the `dwr.txt` inside an `.apdwr` file. The `.apdwr` is a zip, so unzip it first.
