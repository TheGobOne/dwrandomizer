# Dragon Warrior Randomizer, TheGobOne Remix 1.5.2

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.5.1.

## Vanilla map shuffle (BETA)

- New Shuffle option for the Vanilla map, with 3 modes: No Shuffle, Lite and Deep.
- Lite swaps towns with towns and caves with caves. Tantegel and the rooms inside Tantegel and Garinham stay.
- Deep mixes every place, Tantegel and the 2 rooms inside towns too.
- Lock Tantegel is a separate checkbox. With Deep, it keeps Tantegel in its own spot while the other places move.
- When a swamp cave entrance lands inside Tantegel, Brecconary goes on Tantegel's land mass so its shop stays in reach.
- Under Lite and Deep, the 2 shrines are drawn as stairs.
- The spoiler log shows each place's vanilla spot, for example "Rimuldar 48, 41 (vanilla: Brecconary)".
- The command line race card lists the Shuffle and Lock Tantegel flags, matching the site.

## Fixes

- NPC Guillotine no longer removes vendors, innkeepers or the radish vendor, so shops stay reachable.
- Zelda II map: Open Charlock left no bridge, so the seed could not be won. Fixed.
- Zelda II map: the token search spot stays at its Zelda II place unless Shuffle Chests & Searches is on. Lite and Deep no longer move it.
- Music packs: a stray sound played after every battle action. Fixed.

## Seeds

- Vanilla map with No Shuffle now keeps every town and cave in its original spot, so older Vanilla codes build the unshuffled map. Vanilla map seeds from 1.5.1 do not match 1.5.2.
