# Dragon Warrior Randomizer, TheGobOne Remix 1.6.2

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.6.1.

## Seed Summary

- After the ending, a 1-screen Seed Summary shows first, before the credits and expanded stats. It has 5 panels: Run, Combat, Magic, Time Spent and Journey, with gold borders, and fades in.
- New stats: Battles, Wins, Flees, Heals, Hurts and Repels. Time is rounded up to the second.
- New timers: Menus and Idling.
- Press A for the expanded stats. After the credits and expanded stats, the scroll returns to the Seed Summary and waits there until you press A again.

## Zelda II map and theme

- Safe Roads: walking on a Zelda II road tile skips random encounters.
- The Zelda II theme has the 4-tile forest again, with vertical bridges, and palaces take the color of the ground around them.

## Menus and presets

- With Menu Wrapping on, the name entry cursor wraps around all 4 edges.
- The name entry no longer accepts a blank name. END with no letters (or only spaces) asks again.
- Gob Standard is updated, and the preset buttons have a new layout.
- The built-in presets, and personal presets saved without a theme, set the theme to Classic.

## Fixes

- Archipelago: the Zelda II theme option now builds Zelda II (it built Classic before), and `theme: random` picks 1 of the 6 themes. The APWorld no longer defines its own random theme value, which Archipelago refuses. The CLI warns when an AP patch names a theme it does not know.
