# Dragon Warrior Randomizer, TheGobOne Remix 1.7

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.6.1.

## Seed Summary

- After the ending, a 1-screen Seed Summary shows first, before the credits and expanded stats. It has 5 panels: Run, Combat, Magic, Time Spent and Journey, with gold borders, and fades in.
- New stats: Battles, Wins, Flees, Heals, Hurts and Repels. Time is rounded up to the second.
- New timers: Menus and Idling.
- Press A for the expanded stats. After the credits and expanded stats, the scroll returns to the Seed Summary and waits there until you press A again.

## Zelda II map and theme

- Safe Roads: walking on a Zelda II road tile skips random encounters.
- Darker warm terracotta house and castle interiors replace the light gray town interior palette, and overworld bridges use the rotated Zelda II bridge tile.

## Theme music

- Re-leveled DW2, DW3, DW4 and Zelda II theme music and jingles to a more consistent volume.

## Menus and presets

- With Menu Wrapping on, the name entry cursor wraps around all 4 edges.
- The name entry no longer accepts a blank name. END with no letters (or only spaces) asks again.
- Build Options now print the full hero name in 1 frame, replacing the old 1-letter name workaround.
- Gob Standard is updated, and the preset buttons have a new layout.
- Built-in presets, and personal presets saved without a theme or Spoiler Log, reset the theme to Classic and Spoiler Log to off.

## Spoiler log

- Floor maps now draw the ROM's own tile art and palettes.
- Each spoiler build gets its own world, so a racer without a spoiler log never plays a spoiler world.

## Personal options

- 7 options are now personal: Swap Quick Spell, Modern Spell Names, Noir Mode, Show Death Counter, Show Key & Herb Counter, Shuffle Music and Randomize Flute Music. They no longer change the seed code or ROM checksum.
- Music shuffle and flute music use their own random stream, so turning them on or off no longer changes the map, items or shops.

## Fixes

- Archipelago: the Zelda II theme option now builds Zelda II (it built Classic before), and `theme: random` picks 1 of the 6 themes. The APWorld no longer defines its own random theme value, which Archipelago refuses. The CLI warns when an AP patch names a theme it does not know.
