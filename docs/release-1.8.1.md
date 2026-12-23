# Dragon Warrior Randomizer, TheGobOne Remix 1.8.1

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.8.

## Fixes

- **Chests you could not open:** with Random Chest Locations and Randomly Rotate/Mirror Dungeons on, a chest could land in the top left corner of a dungeon floor. The game treats that spot as already opened, so the chest did not show and its item could not be taken.
- **OUTSIDE in Charlock:** with Stair Shuffle on, OUTSIDE could put you back on the throne room stairs. It now takes you outside Charlock.
- **Townspeople after a Treasure Guards fight:** a fight in a town could leave them drawn off their tile and walking out of step. They now stay in step.

Thanks to [sillydabbit](https://github.com/sillydabbit/dwrandomizer). The OUTSIDE and townspeople fixes are ported from the dabbit edition, where he fixed them in 1.3.0 and 1.2.0.
