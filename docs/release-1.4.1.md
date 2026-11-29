# Dragon Warrior Randomizer, TheGobOne Remix 1.4.1

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

This is a hobby remix of [juef17's fork](https://github.com/juef17/dwrandomizer) of [mcgrew's randomizer](https://dwrandomizer.com/). Seeds and flags are not compatible with either.

## New flags

- No Sword in Charlock: Erdrick's Sword is never in a Charlock chest, like No Armor in Charlock. The 2 can be on together. Free Charlock turns both on and locks them. No Sword in Charlock can be set to Random.
- Bigger Radiant: Radiant's full radius 7 light lasts 160 steps before it shrinks, twice the original 80. It also starts growing from radius 5 in a cave instead of 3.
- Flag codes with No Sword in Charlock, Bigger Radiant or Free Charlock are 44 characters (these flags are in the 28th flag byte). Free Charlock forces No Sword in Charlock on, so every Free Charlock code is 44 characters. 40 and 42 character codes still work.

## Other changes

- The end stats show Steps with 5 digits. Steps stop at 65535. The other end stats and the monster stat counters stop at 9999, the most their 4 digits can show. The Bonk Damage counter now stops at 9999 too.
- Costs XP no longer shrinks enemy XP of 1024 and up wrongly. No option gives an enemy that much XP (Random Monster XP & Gold stays under 500), so no current seed changes.
- Custom music: a Stat Scroll song is placed only where the credits can play it. Before, a song of about 8.6 KB could land in another bank and the stat scroll stayed silent.
- The site's Copy text, the race card and the command line log name the BETA flags that are on.
- The spoiler log has section headings. The sections are Settings (version, seed, flags, checksum, and the gameplay flags that are on), Places, Chests, Search spots, Vendors, Notes (Dragonlord, Princess and Flute song) and Hints. Hints shows the corrected text below each hint as "(Corrected text)".

## Zelda II map (BETA)

- Zelda II Map: the overworld is the Zelda II map, with the Dragon Warrior places on its towns, caves and palaces. It cannot go with Random Map. Command line: `--z2-map on`.
- Zelda II Shuffle: Lite swaps towns with towns and caves with caves, and Tantegel moves among the palaces. Deep mixes every place. Every seed can still be finished. Command line: `--z2-map lite` or `--z2-map deep`.
- Lock Tantegel: with Lite or Deep, Tantegel stays at the north palace. Command line: `--lock-tantegel on`.
- These 3 are BETA. A seed made with them may not give the same map in a later version, so don't use them for a race that has to be replayed.

## Archipelago

- New Archipelago tab, replacing the ??? tab. It makes your player YAML, names the flags Archipelago refuses, and has a Save dwr.apworld button.
- The host puts dwr.apworld in the custom_worlds folder, since this remix is not built into Archipelago. Use the file from the site, so it matches the ROM the site makes.
- The world reads every flag of a 44 character code, so it sees No Sword in Charlock and Bigger Radiant.

## Site

- An option that is off because of another one shows a short tag on its own line. The Zelda II options say to turn Random Map off first.

## Command line

- When Zelda II options conflict, the CLI prints 1 message saying which were ignored.
- `--ap-patch` takes the `dwr.txt` inside an `.apdwr` file. The `.apdwr` is a zip, so unzip it first.

## Testing

- The site and the CLI give the same ROM in 75 test builds, and 60 seeds per Zelda II shuffle mode build.
- Mesen 2: the title screen, Radiant and Bigger Radiant (radius and the 160-step timer), Torch with and without Bigger Radiant, Steps (5 digits, stops at 65535), the 9999 counter cap, the Bonk Damage counter cap, Costs XP runs, and NPC Guillotine (quest NPCs stay). The Zelda II map was played through in an emulator for this release. Nestopia and flash carts are not checked.
- Archipelago: a real Archipelago generates seeds from the site's YAML, including a 44 character code, and the CLI builds the ROM from the patch.

## Thanks

- Thanks to Vriaeliss for the Radiant hang report.
