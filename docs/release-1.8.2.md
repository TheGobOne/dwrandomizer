# Dragon Warrior Randomizer, TheGobOne Remix 1.8.2

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.8.1. Version 1.8.1 was not published as a release, so its fixes are in this one too: [release notes for 1.8.1](release-1.8.1.md).

## Fixes

- **Riverlands maps at Normal size:** with Auto Doors, Responsive Controls and Hurtmore Doors on, more than half of the builds failed after waiting over a minute, and the page could freeze meanwhile. They now build in a few seconds. A map that still fails suggests a smaller map size.
- **Chests after 8 in 1 trip:** the game remembers 8 opened chests since your last visit to the overworld. Stair Shuffle and Random Chest Locations can put more than 8 chests in 1 trip, and the next chest then paid out again on every TAKE. The newest chest now always closes, and an older one can show again when you return to its floor.
- **Throne room stairs:** with Random Chest Locations or Stair Shuffle on, the stairs between the throne room and the castle floor below led nowhere.
- **Weak enemy XP:** with Normalized XP/Gold and Random Enemy Stats on, the weak enemy in the early zones could pay 100 or more XP. It keeps the small XP it is meant to give.
- **Random Key Carry:** it could roll 1 key too few when the swamp cave crossing opens locked doors, which happened mainly in Archipelago.

## Archipelago

- A hard reset no longer sends the goal.
- A patch opened from a room page connects by itself.
- The Silver Harp is no longer lost for good when you leave the Staff of Rain shrine without opening its chest.
- The build shows its warnings, such as a feature left out for lack of room, and a failed build shows the reason first.

## Site

- A race link pasted into a tab that is already open now loads.
- A refresh after an update no longer mixes the new page with the old randomizer.
- 2 open tabs no longer undo each other's flash and shake options.
- A hand-picked song that cannot fit is left out and listed, instead of stopping the build.
- Saved music picks stay on their song when the pack changes.
