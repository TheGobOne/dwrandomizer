# Dragon Warrior Randomizer, TheGobOne Remix 1.8

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.7.4.

## New flags

All 4 are off by default. A flag code with DL2 Damage Box, Princess Coordinates or X Search Spot on is 45 letters. Old codes still work.

- **Torch and Fairy Water Crits:** thrown Torches and Fairy Water can crit, with the same chance as the sword. They crit the Dragonlord only when DL1 Crits or DL2 Crits is on for that form. Needs Torches in Battle.
- **DL2 Damage Box:** a box shows the total damage you have dealt to the Dragonlord's 2nd form.
- **Princess Coordinates:** once Gwaelin is home, stopping on the overworld shows how far you are from Tantegel. Not available with Cursed Princess.
- **X Search Spot:** once Gwaelin is home, the overworld search spot is marked on the map with a block of question marks. A spot with no item gets no mark.

Princess Coordinates and X Search Spot replace Gwaelin's Love, so she does not give it when either is on. With Cursed Princess she still does.

## Changes

- With Theme on Random and Theme Music on, the theme the seed picks now plays its own music, even with a custom music pack loaded. The pack plays when the seed picks Classic or Winter.
- Torches and Fairy Water thrown in battle now count in the Attacks counter.

## Archipelago

- No Numbers is no longer allowed, because it hides the distances in the hint for the search spot.
- The Cantlin hint now always gives directions to the search spot.
- Player names such as 123 or Yes now work in the player file the site makes.
- The client no longer risks losing an item or a message when you reset or change maps as it arrives.

## Fixes

- Stair Shuffle no longer makes seeds that cannot be beaten or that skip part of Charlock.
- Seeds no longer count 1 key twice when checking that the swamp crossing can be opened.
- With rotated dungeons, opening a chest no longer empties a chest on another floor.
- Repel now uses the right strength for weakened early monsters.
- With a custom music pack, the 1st note of the game's own jingles is no longer cut off.
- The command line and the site now pick the same songs from a pack.
- Spoiler log: the run odds and the Custom Music Pack line now match the ROM.
