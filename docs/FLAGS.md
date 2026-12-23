# Flag and feature reference

Detail for the features in the [README](../README.md). Seed numbers and flags are not compatible with mcgrew's official randomizer or with juef17's fork. Names match the labels on the website, whose tabs are World, Treasure, Hero & Magic, Monsters, Battle, Shops & Inns, Quest, Speed & Info, Visual and Sound.

The first part covers what this remix added. The second part is inherited from juef17's fork and was kept because it is still accurate.

- [Remix additions](#remix-additions)
- [Inherited from the fork](#inherited-from-the-fork)
- [Command line options](#command-line-options)
- [Known issues](#known-issues)

## Remix additions ##

#### Run Bank ####

Each win earns points toward a guaranteed escape, and the `BANK` battle command spends one. It can't be used on the Dragonlord. A dot after a 1 digit bank means a third of the way to the next run, and 2 dots mean 2 thirds. For example, `BANK 2..` means 2 escapes and 2 thirds of the next.

Recommended: use the `Vanilla` Run Mechanics setting with Run Bank. The banked escapes are the only thing that changes how a run works, so the bank stays predictable.

Stronger monsters earn more. Kills per run, from the weakest tier of monster to the strongest:

| Earn level | Kills per run |
|---|---|
| Easy | 12, 8, 6, 4, 3, 2, 1 |
| Normal | 16, 12, 8, 6, 4, 3, 2 |
| Strict | 24, 16, 12, 8, 6, 4, 3 |
| Very Strict | 32, 24, 16, 12, 8, 6, 4 |

The bank holds 9 runs unless a cap of 1 to 99 is chosen. Command line: `--run-bank on`, `off` or `random`, with `--bank-cap` and `--bank-level`. With Run Bank off, the cap and level are cleared from the flag code, and giving either option prints a warning.


#### Quick Spell ####

Adds a battle command that casts your last spell again, without opening the spell menu.


#### Swap Quick Spell ####

Needs Quick Spell. Puts SPELL in the top right slot of the battle window and the quick spell command under it. Until a spell is cast, the command reads -----. Without it the quick spell is the top right slot and SPELL is under it. The flag is the first bit of the 27th flag byte, so a code with it on is at least 42 characters. Personal option: it is not in the shared flag code and does not change the checksum.


#### Biome ####

Needs Map Style: Generated. Chooses the shape of the generated overworld. The choice is part of the flags, so it is part of the checksum.

- Continents (Remix): new land grown from the coasts and mountain ranges of the vanilla map, in a new arrangement. It replaced the old Continent generator. `--biome continent` still picks it.
- Caldera: 1 to 3 mountain rings with passes through them (up to 2 on Small, 1 on Very Small). Charlock sits in the middle of the basin and Tantegel is always outside the ring.
- Wasteland: mostly desert and swamp, with few forests. Pair it with a lower Encounter Rate.
- Riverlands: one large land cut up by rivers, joined by bridges.
- Lake: a ring of land around a lake. Charlock sits on an island in the middle, reached by 2 to 4 long bridges. You still need the Rainbow Drop to cross from the island to the castle. Tantegel is never on the island.
- Earth: a map of the world. Europe, Asia and Africa are one continent, joined by bridges (straight or bent once) to Australia, Japan, the Arctic and Antarctica. North and South America are reached only by raft: each has a pier (a single bridge tile out on the water, next to the coast) that takes you to a pier in Europe, Asia or Africa, a different one for each, and back. Step from the land onto the pier to cross; you arrive on the land beside the other pier. Always normal size.
- Westeros: one long continent. The Wall, a line of mountains across the North, has a single pass, and Charlock is always beyond it while Tantegel is always south of it. The Neck, partway down, is swamp. Always normal size.
- Highlands: mountain ranges on high ground. Forest, desert and swamp fill the lower land, wetter ground getting more swamp.
- Provinces: land split into regions of one terrain each, with mountain ridges between some of them.
- Isles: islands joined by bridges.
- Serpent: long winding roads of land that fork across the sea.
- Labyrinth: twisting corridors of land walled by mountains and lakes.
- Fjords: a round continent cut by branching sea inlets.
- Random: picks one of the 13.

Random, Lake, Earth, Westeros and later biomes are stored in a 26th flag byte, so their flag codes are at least 42 characters, or 44 when any option stored in the 27th or 28th flag byte is on, and 45 when DL2 Damage Box, Princess Coordinates or X Search Spot is on (Fast Hills, Auto Doors, the Zelda II map options, No Sword in Charlock, Bigger Radiant and others). Codes for the first four biomes stay 40 characters. A 40 letter code with Biome set to Random is read as the new Random by both the website and the command line: it becomes a 42 letter code that picks from all 13. Seeds made with such a code on an older command line picked from the first 4, so their maps can differ.


#### Safe Start ####

Swamp within 3 tiles of Tantegel becomes grass, so the first steps of the game are safe. Tiles within 3 of Charlock are left alone, and the border of a nearby town changes too. The game code applies it with Generated Map off too, where it only matters if a swamp tile lies near Tantegel, which on the original land only happens when places are shuffled onto it. The website does not require Generated Map for it. It is part of the flags and the checksum. Command line: `--safe-start on`.


#### Encounter Rate ####

`Default` keeps the original random roll on every step. `Low`, `Medium` and `High` use a danger meter: each step adds points by terrain, and a fight check happens when the meter reaches a hidden random target. Steps in towns, castles and shrines do not count. Streaks and long droughts go away, and Repel still works.

| Rate | Steps on grass | Forest, swamp, brick, barrier | Hills, desert |
|---|---|---|---|
| Low | 12-32 | 10-26 | 6-16 |
| Medium | 8-24 | 7-20 | 4-12 |
| High | 4-16 | 4-13 | 2-8 |

The meter also removes the original game's hidden checkerboard on grass, where neighbouring tiles have different odds.


#### Auto Return ####

When the Dragonlord's second form dies, Return is cast for you and you arrive in front of Tantegel, or at your Return to Town point if that flag is on, instead of standing at Charlock. Command line: `--auto-return on`.


#### Responsive Controls ####

On the overworld, walking, the command window and pause answer a press at once instead of waiting up to 15 frames. In towns and dungeons a short press is kept until the game can act on it, because NPCs move in time with that wait. A button newly pressed during a step is kept for the next step. It is dropped only when that step starts a battle, a warp or stairs, or the hero dies on it, so the hero no longer walks by himself after a fight. A step onto a damage tile such as swamp keeps it, so a double tap in a swamp moves two tiles. Very full ROMs may not build with it on. When the spare end of the map in bank 0 is too small, its read hook runs from bank 7 behind a far call: always in an Archipelago build, and in other builds when the main program bank has no room. Its frame hook does the same when the main bank is full. It is part of the checksum. Command line: `--responsive-controls on`.


#### Fast Hills ####

A step onto a hill takes as long as a step onto grass. The original game waits extra frames on every hill step. It is the third bit of the 27th flag byte, so a code with it on is 44 characters. Command line: `--fast-hills on`.


#### No Sword in Charlock ####

Erdrick's Sword is never in a chest in Charlock Castle. It works like No Armor in Charlock, and the two can be on together. Free Charlock turns it on. It is the second bit of the 28th flag byte, so a code with it on is 44 characters.


#### Bigger Radiant ####

Radiant lights the full radius 7 circle for 160 steps before it starts to shrink, where the original lasts 80. The spell also starts growing from radius 5 in a cave instead of 3. It is the third bit of the 28th flag byte, so a code with it on is 44 characters.

#### Torch and Fairy Water Crits ####

Torches and Fairy Water thrown in battle can crit, with the same chance as the sword. They crit the Dragonlord only when DL1 Crits or DL2 Crits allows it for that form. Needs Torches in Battle. Off by default. It is the fourth bit of the 28th flag byte, so a code with it on is 44 characters. Command line: `--torch-crits on`.

#### DL2 Damage Box ####

In the fight with the Dragonlord's 2nd form, a box shows the total damage you have dealt. Off by default. It is in the low bits of the 28th flag byte, so a code with it on is 45 characters. Command line: `--dl2-box on`.

#### Princess Coordinates ####

Once Gwaelin is home, stopping on the overworld opens a small box under the stats window with how far you are from Tantegel, as N or S and E or W. It replaces Gwaelin's Love, so she no longer gives it. Cursed Princess leaves it out and keeps Love. Off by default. It is in the low bits of the 28th flag byte, so a code with it on is 45 characters. Command line: `--princess-coords on`.

#### X Search Spot ####

Once Gwaelin is home, the overworld search spot is marked on the map. Only the drawing changes: walking, fights and SEARCH see the real ground. It replaces Gwaelin's Love, so she no longer gives it (except with Cursed Princess). Off by default. It is in the low bits of the 28th flag byte, so a code with it on is 45 characters. Command line: `--x-spot on`.

#### Zelda II Map ####

The overworld is the Zelda II overworld map. Tantegel stands at the north palace, and the Dragon Warrior towns and caves stand on Zelda II towns and caves. It cannot go with Generated Map: on the site choose `Map Style: Zelda II`. It uses the 27th flag byte, so a code with it on is 44 characters. It also turns Big Swamp off, since the Zelda II map has no big swamp. Command line: `--z2-map on`.

Shuffle (on the Zelda II map) moves the places. Lite swaps towns with towns, caves with caves and Tantegel among the palaces. Deep puts any place in any spot, including the stairs inside Tantegel and Garinham. With either one, the bridge between the 2 continents is cut when the swamp cave joins them and the game can still be finished. Spots with no place turn into mountain. A shuffle has no Golem, so Flute Is For: Golem does nothing, and no town is placed near Tantegel on purpose. Command line: `--z2-map lite` or `--z2-map deep`.

Lock Tantegel keeps Tantegel at the north palace (on Vanilla, at its vanilla spot) while the rest shuffle. It works with Deep, and with Lite on the Zelda II map. On Vanilla, Lite already keeps Tantegel, so the lock is dropped from the code. Command line: `--lock-tantegel on`.

Shuffle also works on the Vanilla map (Map Style: Vanilla). With no shuffle every town and cave stays where the vanilla game has it, and the token search spot stays too. Lite swaps the 6 towns with each other and the 6 caves on the overworld with each other, and Tantegel stays. Deep puts any place in any of the 13 vanilla spots, including Tantegel. Lock Tantegel keeps Tantegel at its vanilla spot. The rooms inside Tantegel and Garinham stay in Lite, and Deep can move them. The token search spot moves only with `Shuffle Chests & Searches`. Shuffle cannot go with Generated Map or Random. Command line: `--shuffle off|lite|deep`.


#### Auto Stairs ####

Stepping onto stairs takes them at once, the way stepping onto a town enters it, so there is no need to open the command window and choose `STAIRS`. It happens before any fight check on that step. Arriving on stairs, from other stairs or a warp, does nothing until you step off and back on. Charlock's hidden stairs work once you have found them by searching, and then you step off and back on. The `STAIRS` command still works, and Stair Shuffle is followed. It is part of the checksum. Command line: `--auto-stairs on`.


#### Auto Doors ####

Walking into a locked door opens it with a key, so there is no need to open the command window and choose `DOOR`. With no key, or with 8 doors already open on the map, the step is a normal bump: the bump sound plays, and it counts for the bonk counter and Bonk Damage. With `Don't Require Magic Keys` any locked door opens on contact. Blast doors from `Hurtmore Doors` still need the spell. The `DOOR` command still works. It is part of the checksum. Command line: `--auto-doors on`.


#### Free Charlock ####

Entering Charlock from the overworld puts you in the Dragonlord's room, beside him and facing him. Nothing starts by itself: talk to him when you are ready, and the usual dialogue and fight follow. Erdrick's Sword and Erdrick's Armor are never in a Charlock chest, since most of Charlock is skipped. Short Charlock, Easy Charlock, Three's Company, Cursed Princess, Radish Finish and Disguised Dragonlord are turned off and disabled while it is on. No Armor in Charlock and No Sword in Charlock are turned on and locked while it is on, on the website and in the generator. Because it forces No Sword in Charlock on, every Free Charlock code is at least 44 characters. On a very full ROM the build stops, as it does for other flags that need space. It is part of the checksum, along with Auto Return. Command line: `--free-charlock on`.


#### Show Key & Herb Counter ####

Adds a row to the bottom of the stats window that reads `H n  K n`: herbs and keys. Command line: `--key-herb on`. Personal option: it is not in the shared flag code and does not change the checksum.


#### Themes (Visual tab) ####

Changes overworld, town and dungeon palettes and 8x8 map tiles without changing the ROM checksum. `Dragon Warrior II`, `Dragon Warrior III` and `Dragon Warrior IV` also replace town/castle NPC and Dragonlord sprites (while keeping any tiles replaced by a custom player sprite, and leaving Princess Gwaelin vanilla so her cave, carried and throne-room sprites match). `Classic` keeps the Dragon Warrior look on every map, the Zelda II Map too; pick `Zelda II` for the Zelda II look. Theme Music is Off, On (the default) or Random. On plays matching built-in game music for explicit `Dragon Warrior II`, `Dragon Warrior III`, `Dragon Warrior IV`, `Zelda II`, `Final Fantasy I` and `Final Fantasy II` themes. When an explicit music theme is active, it overrides any loaded Custom Music Pack and logs that the pack was skipped; on `Theme: Random`, the theme the seed picks plays its own music over a loaded pack, and the pack plays when the seed picks `Classic` or `Winter`. Random picks 1 of the 6 soundtracks (`Dragon Warrior II`, `Dragon Warrior III`, `Dragon Warrior IV`, `Zelda II`, `Final Fantasy I`, `Final Fantasy II`) or `Classic` (no theme music) from the seed, whatever the theme, so a seed always gets the same one; a picked soundtrack overrides a loaded Custom Music Pack, a Classic pick keeps the pack, and the spoiler log shows it as `Random: <soundtrack>` (or `Random: Classic`). Disable Music still mutes all music. Choices: `Classic`, `Winter`, `Dragon Warrior II`, `Dragon Warrior III`, `Dragon Warrior IV`, `Zelda II`, `Final Fantasy I`, `Final Fantasy II` and `Random`. `Random` picks 1 of the 8 themes, and a seed always gets the same one. Personal option: remembered in your browser like Hero Sprite. Old flag codes with the Winter Theme bit still apply Winter automatically. Command line: `--theme <name>` (accepts full names or `dw2`, `dw3`, `dw4`, `zelda2`, `ff1`, `ff2`, `winter`, `classic`, `random`) and `--theme-music off|on|random`.


#### Disable Screen Shake ####

Keeps the screen still when you take damage. Command line: `--screen-shake off` turns this flag on. Personal option: it is not in the shared flag code and does not change the checksum.


#### Disable Cursor Blink ####

The menu cursor arrow stays on all the time instead of blinking. It is the second bit of the 27th flag byte, so a code with it on is at least 42 characters. Command line: `--cursor-blink off`. Personal option: it is not in the shared flag code and does not change the checksum.


#### Fast Flute ####

The Fairy Flute plays only the climb up the scale from its song, at its original speed (about 0.8 seconds, down from 4.5), with or without `Speed Hacks`. With `Randomized Flute Music` on, every note of the chosen song is sped up instead. `Speed Hacks` no longer speeds the flute on its own. Older flag codes keep their flute: the old `Normal Flute Speed` bit is this flag turned off. Command line: `--fast-flute on` or `off`.


#### Custom Music Packs ####

Pick a pack in the Custom Music Pack option on the website, or pass `--music pack.json5` on the command line. Packs hold FamiTracker modules and play through the Dn-FamiTracker driver. Up to 24 songs fit, and songs that don't fit are skipped. A scene with no tagged song keeps its default music. Sound effects can't be replaced.

Scene tags: `Title`, `Tantegel`, `Town`, `Overworld`, `Charlock`, `Cave`, `Encounter`, `Dragonlord`, `CharlockFinalFloor`, `Hauksness`.
One `Charlock` song plays on all seven floors of Charlock, to save music space. `CharlockFinalFloor` and `Hauksness` use it if they have no song of their own. `Cave` plays in Erdrick's Cave, the mountain cave, Garin's Grave and the swamp cave; without a `Cave` song those keep the game's own floor music. The old man caves (the Tantegel basement and the shrines) have no song of their own: whatever was playing keeps playing, so the overworld song from an overworld tile, or the town or cave song when the cave is joined to one.

Event tags: `StatScroll` (stat scroll), `OriginalCredits` (original credits, or the stat scroll if the pack has two; with Skip Original Credits on the stat scroll plays only its own `StatScroll` track). A song with an event tag is used only for that event. Jingles always play the game's own music. With a pack loaded, the built-in random credits song is left out so music bank 5 can hold pack songs: the stat scroll plays the pack's `StatScroll` song, or is silent without one. If the pack's music does not fit at all, the built-in credits song comes back.



#### Discard Flute ####

Make it possible to drop the flute on finding a new item with a full inventory, or sell to a shop for 1 G. The flute options (Warp Whistle, Discard Flute, Flute Is For, Fast Flute) sit together in the Fairy Flute section of the Hero & Magic tab. Command line: `--discard-flute on`, `off` or `random`.


## Inherited from the fork ##

#### New post-credit music ####

Credits go to bran, auriplane, nicetas and juef17. See `./expansion/music` for a list of songs. Open them with FamiStudio for more information.


#### Disguised Dragonlord ####

- A random NPC will have the Dragonlord dialogue;
- The NPC at the bottom of Charlock, still with the Dragonlord sprite, will tell the player the location and disguise (or *sprite*) of the new Dragonlord.
- Upon getting the Ball of Light, the player is teleported outside of the area the Dragonlord was fought in.

Every NPC can be the Dragonlord, except for:

- the King;
- the coordinates old man;
- the uncurse old man;
- the Rimuldar key vendor.

Additionally, if the `Open Charlock` flag is off, it cannot be:

- the Staff of Rain old man;
- the Rainbow Drop old man.

Also, if the `Don't Require Magic Keys` flag is on, it obviously cannot be a key vendor, if the `Radish Finish` flag is on, it cannot be the radish vendor, and if the `Three's Company` flag is on, it cannot be Princess Gwaelin (you could not bring her to the Dragonlord).

This makes an approximate probability of 1/120 that a specific NPC is the Dragonlord.

The hint reads "The Dragonlord is in *place*, disguised as *sprite*." The place is a town, Tantegel, the Tantegel throne room, the Tantegel basement, the Staff of Rain shrine or the Rainbow Drop shrine. The sprite is the NPC's look (a male villager, a female villager, a soldier, a guard, a shopkeeper, an old man or Princess Gwaelin), so the hint names the area and the look, not the exact NPC.

The hint uses the text of one of the two merchants in the bottom left corner of Tantegel, so that merchant now says the same thing as the other one. If both say the same thing, the Dragonlord has moved.

If the Dragonlord stays in his vanilla spot (a small chance), there is no hint: he is at the bottom of Charlock as usual, and both merchants keep their own lines.

If Princess Gwaelin is the Dragonlord, rescue her and return her to the King first: she only stands in the throne room after that. She does not come down the stairs at the end, and the King says something different.


#### Randomize Flute Music ####

Randomizes the Fairy Flute song that is played when using the flute in a battle or on the overworld. The new song is chosen at random from over 60 possible songs (including the original). Since their lengths are variable, the song is tied to the seed number, not to give an advantage in a race situation. The songs are all between 2.4 and 8.2 seconds long, averaging about 5 seconds, and the original song is about 5 seconds long. For a preview of the songs or to know where they are from, see #community-contributions channel on Discord (Flute Toots thread). Major thanks to AsmadiGames for the initial work on this, as well as a handful of flute songs. It is a gameplay flag: it is in the shared flag code and the checksum, so racers on the same seed get the same song.


#### Vendor Shuffle ####

This shuffles every weapon, tool, fairy water and key vendor, as well as the radish vendor. The locations, positions, sprites and prices are not modified. If the `Don't Require Magic Keys` flag is on, then the Rimuldar key vendor and the two other key vendors, wherever they are, are removed as they would ordinarily be. Otherwise, the Rimuldar key vendor will stay in Rimuldar, so the key logic does not have to change.


#### Charlock Inn ####

There is an innkeeper in Charlock, near the treasury.


#### Only Healmore ####

Never learn any spell other than Healmore (and Radiant, should the `Level 1 Radiant` flag be on). Like the No Hurtmore flag, this only works with `Random Spell Learning` on.


#### Magic Herbs ####

Herbs refill MP rather than HP.


#### Inn & Key Prices ####

Inn and key prices can now be shuffled or randomized (1G - 255G). If you sell a key to an item vendor, you will get half the amount needed to buy a key in Rimuldar.


#### Dragonlord Crits ####

You can now allow critical hits against the Dragonlord. There is a separate flag for each of his two forms (`DL1 Crits`, `DL2 Crits`). Torches and Fairy Water thrown in battle (Torch and Fairy Water Crits) follow the same rules.


#### Crit Chance ####

The Excellent Move rate can be modified.


#### Bonk Damage ####

Walking into walls can deal damage to the player. The amount is chosen on the website: None, 1 HP, 2 HP, 20 HP, Instakill, Random (0-80), Current HP / 2, or one of those at random.


#### Disable Spell Flashing ####

Prevents the screen from flashing when you cast spells. Command line: `--spell-flashing off`. Personal option: it is not in the shared flag code and does not change the checksum.


#### Disable Red Flashes ####

Prevents the screen from flashing when walking on damage tiles. If bonk damage is on, the usual swamp damage sound is used instead of the bonking sound. Command line: `--red-flashes off`. Personal option: it is not in the shared flag code and does not change the checksum.


#### Menu Wrapping ####

The menu cursor wraps from the last choice to the first. Command line: `--menu-wrap on`. Personal option: it is not in the shared flag code and does not change the checksum.


#### Skip Original Credits ####

Skips the original credits and goes straight to the stat scroll. Command line: `--original-credits off`. Personal option: it is not in the shared flag code and does not change the checksum.


#### Custom Spell Names ####

With a Dragon Warrior II, Dragon Warrior III, Dragon Warrior IV or Zelda II style hero sprite (and a few other themed sprites), replaces the 10 spell names with names that fit the sprite, such as CURE and FIRE for the Dragon Warrior III sprite. Sprites without their own spell names are unaffected. On the website it is the Custom Spell Names checkbox. Personal option: it is not in the shared flag code and does not change the checksum.


#### Return Escapes ####

The Return spell can be used in battle for a guaranteed escape.


#### Return To Town ####

Wings and Return send you to the last place you saved or used an inn at. You land on a grass, desert, hills or trees tile beside the place, checking the tile south of it first, then north, west and east. If none of those four is such a tile, a swamp or bridge tile beside it is used, checked in the same order. Only if there is none of those either do you land on the place itself. The same rule applies to the Warp Whistle. It covers Tantegel, Brecconary, Kol, Garinham, Cantlin and Rimuldar.


#### Warp Whistle ####

Summary: outside battle, the Fairy Flute warps you between the places you have visited, in a fixed order.

The Fairy Flute will work as a warp whistle outside of battle, cycling between places you saved or used an inn at, and Hauksness once you have walked into it. Each use warps you to the stop the flute points at, then the flute points at the next visited stop in the list below. Stops you have not visited are skipped, and after the last stop the list starts again at Tantegel, so reaching a stop behind you can take several uses. The order is:

- Tantegel
- Brecconary
- Kol
- Garinham
- Cantlin
- Rimuldar
- Hauksness (it has no inn, so it counts as visited when you enter it)

The list is kept for each save slot, so resetting or turning off the game no longer loses it.


#### Level-Up Refill ####

Have HP and MP refilled after leveling up.


#### Random Key Carry and Random Herb Carry ####

The maximum number of keys and herbs will be randomized.

- Herbs: between 0 and 9;
- Keys: between 2 and 9 (or 1 and 9 if `Unbreakable Keys` is on, or between 3 and 9 if `Random Princess Location` is on, or between 4 and 9 if `Stair Shuffle` and `Short Charlock` are on, or between 5 and 9 if `Stair Shuffle`, `Short Charlock` and `Random Princess Location` are on). Each of those lowest values goes up by 1 for each swamp cave entrance that is inside Tantegel or Garinham (a locked door), except with `Unbreakable Keys`.


#### Flute Is For ####

The Fairy Flute can now put all enemies to sleep. The Dragonlord's second form can be excluded or not.


#### Level 1 Radiant / Repel ####

Makes sure the player starts with Radiant and/or Repel and some MP. Like the No Hurtmore flag, this only works with `Random Spell Learning` on.


#### Hurtmore Doors ####

Blast doors open with a cast of Hurtmore.


#### Winter Theme ####

Thanks to Cyberdark86, Angel_FM and friends, you can now save a very wintery-looking Alefgard. Newly implemented: this will not change a seed's checksum! Personal option: the Theme option has replaced it, and old codes with this bit still apply Winter.


#### Radish Finish ####

A new way to win the game: talk to the radish vendor while carrying Gwaelin so you can share radishes with her.


#### Alternate Running Algorithm ####

The chance to run away depends on which map you are on. It needs Run Mechanics on `Vanilla`.


#### Run Mechanics ####

Make the game use alternate mechanics for running away from an enemy from another game in the series. For Safer Dragon Warrior I, mechanics are untouched but a 4th run attempt will always be successful. For Dragon Warrior II, it's a flat 2/3 chance every time. For Dragon Warrior IV, it goes like this:
- On your first and second run attempt in a battle, you have a 50% chance to get away.
- On your third run attempt in a battle, you have a 75% chance to get away.
- On your fourth run attempt, or if the enemy's asleep, you're guaranteed to get away.

For `Costs XP`, you are guaranteed to run away if your XP is at least 1/8th of the enemy's XP drop: in that case, that amount is deducted from your XP. You can lose levels this way. Running from sleeping enemies won't cost you XP, nor will running from either Dragonlord form (as they don't give experience).

`Alternate Running Algorithm` only has an effect with Run Mechanics on `Vanilla`. With `Random` it applies only if the seed picks Vanilla (1 time in 5). Any other Run Mechanics option replaces it. `Easy Charlock` (Quest tab, Route section) is turned off and disabled while any Run Mechanics option is on, including Random.


#### Unbreakable Keys ####

Any key used outside of the throne room will not be removed from your inventory.


#### Ascetic King ####

King Lorik is feeling fair today and will let you keep your hard-earned gold when you die.


#### Show Death Counter ####

Adds a row to the stats window showing how many times you've died. With Show Key & Herb Counter on as well, that row sits under it. Personal option: it is not in the shared flag code and does not change the checksum.


#### Modern Spell Names ####

Uses spell names from more recent Dragon Quest releases. Personal option: it is not in the shared flag code and does not change the checksum.


#### Noir Mode ####

Plays the game in black and white. Personal option: it is not in the shared flag code and does not change the checksum.


#### Shuffle Music ####

Gives each area a random song from the game. Personal option: it is not in the shared flag code and does not change the checksum.


#### Step Counter ####

The post-credits sequence will show how many steps you've taken in your entire playthrough. Steps stops at 65535. The other end stats stop at 9999, the most their 4 digits can show.


#### Summer Sale Chance ####

Normally, having `Summer Sale` on Random will make each piece of gear have a 50% chance to have a reduced price. This probability can now be modified (12.5%, 25%, 50% or 75%).


#### Unguarded Overworld Search Spot ####

There is now a flag to ensure the overworld search spots, a.k.a. coordinates, will be unguarded, even if `Treasure Guards` is on.


#### Gold Chest Contents ####

The amount of gold that gold chests hold can now be modified.


#### Random Princess Location ####

Gwaelin might not be in her usual Swamp Cave today. Look for her in [one of these](https://juef.free.nf/dwr/random_princess_location/) locations (or in her vanilla spot). If `Stair Shuffle` is on, she is only placed where she can be reached without going through Charlock.


#### Hints ####

In the vanilla game, some NPCs give directions that become just plain wrong when randomizing the map. `Hints` set to `Corrected` (the other choice is `Original text`) is an attempt at fixing them, so that the detour to those NPCs is not wasted.

Here's a list of changed dialog:
* NPC in Tantegel: `East of this castle is a town…` (this is a throne room guard's dialogue about Brecconary... but only before you leave it the first time!)
* NPC in Brecconary: `Within sight of Tantegel Castle to the south is Charlock…`
* NPC in Brecconary: `Go north to the seashore, then follow the coastline west until thou hath reached Garinham…` (the message is changed to give just one generic direction)
* NPC in Kol: `Dreadful is the South island.` (now says `entire world`, because there's not always 2 continents, and it may be confusing to give a single direction from one to the other)
* NPC in Kol: `Hast thou been to the southern island?` (changed to `outside of this hamlet`, for the same reason)
* Same NPC in Kol, if you say 'No': `To the south, I believe, there is a town called Rimuldar.`
* NPC in Kol: `East of Hauksness there is a town, 'tis said, where one may purchase weapons of extraordinary quality.`
* NPC in Garinham: `Once there was a town called Hauksness far to the south…`
* NPC in Garinham: `It is said that the Princess was kidnapped and taken eastward.` (for this one, the direction was dropped: it might get confusing with 2 entrances to the cave, and with any or both of them being possibly in a town. Instead it gives a hint about which cave she is in, in case you're playing with `Random Princess Location`.)
* NPC in Rimuldar: `Heed my warning! Travel not to the south` (changed to `inside caves`, to avoid messing with zones and enemies to find out the most difficult one.)
* NPC in Rimuldar: `Hast thou found a magic temple? (No:) Go to the south.`
* NPC in Rimuldar: `Over the western part of this island Erdrick created a rainbow.` (again, the island thing is bad, so a more generic message without a direction is used)

The directions come from the map coordinates of the two places and ignore water. On the Earth biome a place named in a hint can be across the sea, so reaching it may need a raft.

In most of the above, just the direction is changed. For instance, if you're in Kol, and Hauksness is at (50, 43) and Cantlin is at (44, 19), the NPC in the weapon shop will say: `North of Hauksness, 'tis said there is a town where one may purchase weapons of extraordinary quality.`, since Cantlin is just a bit West but a whole lot North of Hauksness.

Also, the NPC in Rimuldar hinting towards the Rainbow Drop cave will give directions to Tantegel or Garinham, should that cave's entrance be there.


#### Normalized Monster XP/Gold ####

XP and Gold gained from monsters will be randomized, but within [pre-set, hardcoded limits](https://juef.free.nf/dwr/Normalized_XP_Gold.html). These limits have been determined by aaron2u2 with help from omegastrep. This flag will override others that modify the same values. The one exception is the weak monster that Random Monster Stats leaves in each early zone so the game can be started: its XP is the lower of the flag's value and that low cap, so it cannot be farmed for levels.


#### Disable Music / Don't Mute Jingles ####

While `Disable Music` exists in mcgrew's official version, it has been improved such that input from two seeds differing only by that flag will sync, and will not affect checksum anymore. It now mutes more things as well, so for some players' convenience, a new flag allows to not mute the Silver Harp, Fairy Flute and Gwaelin's music jingles. With `Disable Music` on, the jingles are muted too unless `Don't Mute Jingles` is on. Command line: `--disable-music on`, and `--jingles on` for Don't Mute Jingles. A custom music pack is left out of the ROM as well (the build log says "Disable Music is on, so the music pack is left out."). Personal option (both flags): they are not in the shared flag code and do not change the checksum.


#### Don't let Lorik or the Dragonlord end your game ####

The king doesn't ask the player if they want to continue playing when they talk to him (by mcgrew). Also, accepting the Dragonlord offer is not possible anymore unless `Three's Company` is on and you're carrying the princess.


#### Speed Hacks & jingles ####

The Silver Harp and Gwaelin jingles are now sped up by the `Speed Hacks` flag.


#### NPC Guillotine ####

Talk to any mobile NPC to make them disappear! They will come back if you exit and reenter the area you found them in. Vendors and innkeepers stay put, and so do the NPCs who give the Staff of Rain, the Rainbow Drop, the token coordinates and the uncurse, so those items and shops are always reachable. If `Disguised Dragonlord` is on and the Dragonlord happens to be a mobile NPC:
* If you run from the fight during the Dragonlord's first form, he will disappear and you will have to leave and reenter the area he was in to initiate the fight again.
* If you run from the fight during the Dragonlord's second form, he (and all other NPCs from that area) will respawn in their original location immediately.


#### Masked Overworld Locations ####

Towns and caves share the same sprite, so you'll have to enter them to know which of the two they are.


#### Random Spell Costs ####

Spells cost a random amount of MP between 1 and 8.


#### Random Town Entrances ####

The player's location upon entering a town will be randomized. Note: Garinham has no entrance that is behind the door. All possible entrances are listed [here](https://juef.free.nf/dwr/random_town_entrances/).


#### Forfeit Trigger ####

When on your status screen, hold Start and Select to warp to the end of the game. By Crump's Brother.


#### Build Options ####

Which stats the hero grows best in. Set on the Hero & Magic tab. By Crump's Brother. When it is not `Original`, the title menu line for message speed reads `CHANGE BUILD (EXP 0)` and opens the build window.

* `Original`: the name impacts your stat build. Your name picks the stats that grow best. Each one loses 10%, then gets 3 added. Example: 10 becomes 9, then 12, which looks like a bonus early on. The 3 is the best result of the original game's 0 to 3 roll, which DWR locks in.
* `Free Selection`: stat builds are freely chosen on a menu at the start and are not tied to name length. Text speed is set to `Faster` automatically.
* `Free Selection Plus`: two new stat builds are added to Free Selection (HP-Agility and Strength-MP).
* `Free Selection Unified`: all stat builds are merged into one that has the best of all of them and no Str/MP penalties.
* `Random`: one of the options above, chosen at random.


#### Insta-print Player Name ####

Text boxes will now display the player's name instantly, rather than character by character. Notes:
* Feature is ignored if the `Instant Text` flag is on (it shouldn't matter then anyway) or a `Build Option` is selected (because Crump's Brother's code does something similar then).
* The message speed menu offers `Normal`, `Fast` and `Faster` (`Slow` is gone). `Faster` waits 1 frame every 2 letters, twice as fast as `Fast`. The chosen speed is kept after the name prints. A new quest starts on `Fast`. A save from an older version keeps its stored number, so `Fast` loads as `Normal`, `Normal` as `Fast` and `Slow` as `Faster`.
* With `Instant Text` on, the speed menu changes nothing. With a `Build Option` other than `Original`, the title menu shows `CHANGE BUILD` in its place and text runs at `Faster`.
* While the name prints instantly regardless of its length, having a long name might require more lines for some texts to be displayed, and that does take a little more time. To some extent, that is even true with mcgrew's official DWR when the `Instant Text` flag is on. But there really isn't anything to be done about that.


## Command line options ##

Usage: `dwrandomizer [options] <rom_file> [flags [seed [sprite]]] <output_dir>`. Options come first, each as `--name value`.

| Option | Values |
|---|---|
| `--music` | Path to a JSON5 pack |
| `--music-exact` | Path to a JSON5 pack. For testing: each song goes in as tagged, with none of the site's picks |
| `--generated-map` | `off`, `on` or `random`: `off` switches to Vanilla or Zelda II map |
| `--biome` | `continent` (Continents (Remix); `remix` or `"continents (remix)"` also work), `caldera`, `wasteland`, `riverlands`, `lake`, `earth`, `westeros`, `highlands`, `provinces`, `isles`, `serpent`, `labyrinth`, `fjords`, `random`. Needs Map Style: Generated |
| `--no-sword` | `off`, `on` or `random`: No Sword in Charlock |
| `--big-radiant` | `on` or `off`: Bigger Radiant |
| `--torch-crits` | `on` or `off`: Torch and Fairy Water Crits (needs Torches in Battle) |
| `--dl2-box` | `on` or `off`: DL2 Damage Box |
| `--princess-coords` | `on` or `off`: Princess Coordinates |
| `--x-spot` | `on` or `off`: X Search Spot |
| `--free-charlock` | `on` or `off` |
| `--auto-return` | `on` or `off` |
| `--responsive-controls` | `on` or `off` |
| `--bank-cap` | 1 to 99 |
| `--bank-level` | `normal`, `easy`, `strict`, `verystrict` |
| `--encounters` | `default`, `low`, `medium`, `high` |
| `--quick-spell` | `on` or `off` |
| `--quick-spell-swap` | `on` or `off`. `on`: SPELL top right, quick spell under it. Needs Quick Spell |
| `--cursor-blink` | `on` or `off`. `off` turns on Disable Cursor Blink. `on` keeps the blinking cursor |
| `--fast-hills` | `on` or `off`: Fast Hills |
| `--z2-map` | `off`, `on`, `lite`, `deep`: Zelda II Map, and `lite` or `deep` also set its shuffle. `off` keeps a Vanilla shuffle. Cannot go with Generated Map |
| `--shuffle` | `off`, `lite`, `deep`: moves the places on the Vanilla or Zelda II map. Cannot go with Generated Map |
| `--lock-tantegel` | `on` or `off`: Tantegel stays put with Deep, or with Lite on the Zelda II map |
| `--key-herb` | `on` or `off`: the keys and herbs row in the stats window |
| `--auto-stairs` | `on` or `off`: stepping onto stairs takes them |
| `--auto-doors` | `on` or `off`: walking into a locked door opens it with a key |
| `--ap-slot` | `<name>`: builds an Archipelago ROM for that slot name |
| `--ap-patch` | `<dwr.txt>`: builds an Archipelago ROM from the `dwr.txt` inside a `.apdwr` file (the `.apdwr` is a zip; unzip it first). Its flags and seed are used when you leave them out |
| `--run-bank` | `off`, `on` or `random`: Run Bank |
| `--safe-start` | `on` or `off`: Safe Start |
| `--fast-flute` | `on` or `off`: Fast Flute |
| `--discard-flute` | `off`, `on` or `random`: Discard Flute |
| `--screen-shake` | `on` or `off`. `off` turns on Disable Screen Shake |
| `--spell-flashing` | `on` or `off`. `off` turns on Disable Spell Flashing |
| `--red-flashes` | `on` or `off`. `off` turns on Disable Red Flashes |
| `--disable-music` | `on` or `off`. `on` turns on Disable Music, and a music pack is left out too |
| `--jingles` | `on` or `off`. `on` turns on Don't Mute Jingles (jingles keep playing with Disable Music on) |
| `--original-credits` | `on` or `off`. `off` turns on Skip Original Credits |
| `--menu-wrap` | `on` or `off`: Menu Wrapping |
| `--theme` | `Classic`, `Winter`, `Dragon Warrior II` (`dw2`), `Dragon Warrior III` (`dw3`), `Dragon Warrior IV` (`dw4`), `Zelda II` (`zelda2`), `Final Fantasy I` (`ff1`), `Final Fantasy II` (`ff2`), `Random`: visual theme (no checksum change) |
| `--theme-music` | `off`, `on` or `random` (default `on`): `on` plays built-in matching music for themes that include it (`dw2`, `dw3`, `dw4`, `zelda2`, `ff1`, `ff2`); `random` plays 1 of those 6 soundtracks or none (Classic), picked by the seed |
| `--race-card` | `on` or `off`. `on` prints a card after the build to paste into a race: version, the flags without your personal options, the seed and the checksum. It has the same flags, seed and checksum as the site's Copy text, without the link |
| `--spoiler` | `on` or `off`: `on` writes a self-contained `.spoiler.html` next to the ROM (Overview, Maps, Chests, Shops, Bestiary, Hero Growth, Routes, Hints, Flags, and plain-text export). It changes the checksum, and the world too: a spoiler seed is a different world from the same seed without one, so a racer without a spoiler log never plays a spoiler world |

Most of these also exist as options on the website, including the spoiler log.

A `dwr.ini` file next to the program can hold your personal options, 1 per line without the dashes (for example `menu-wrap on`), with `#` for comments. It takes only personal options (`music`, `theme`, `theme-music`, `menu-wrap`, `disable-music`, `jingles`, `mute-jingles`, `original-credits`, `cursor-blink`, `quick-spell-swap`, `key-herb`, `screen-shake`, `spell-flashing`, `red-flashes`) and skips any other line with a message, so it cannot change a seed's gameplay. An option on the command line wins over the file. With `--ap-patch`, the player's Theme and Theme Music from the patch win over the file.


## Known issues ##

- In mcgrew's official DWR version, when a vendor is missing in Rimuldar (e.g. key vendor), the very top left tile of the town is an invisible wall. It doesn't matter then because there is no point in going there if there is no vendor. But since vendors can now be shuffled, it can be a valid check, and notably, coupling this with bonk damage could ruin a player's day. The block has been replaced with a water tile to avoid player frustration. Something similar happens with Cantlin.
- `NPC Guillotine` can also trigger the above problem, but if that happens, the block is not replaced with a water tile.
- With the `Disguised Dragonlord` flag, there will likely be some graphical glitches in both Dragonlord fights, depending on his location. They are purely cosmetic and do not affect the ability to run away or to complete the game.
- The village music plays after spending the night at the `Charlock Inn`, but it fixes itself as the music changes to something else (e.g. enemy encounter, death necklace use, …).
- The site remembers your personal options (Disable Music, Disable Spell Flashing, Disable Cursor Blink, Disable Red Flashes, Disable Screen Shake, Custom Spell Names, Modern Spell Names, Noir Mode, Skip Original Credits, Theme, Theme Music, Don't Mute Jingles, Menu Wrapping, Swap Quick Spell, Show Death Counter, Show Key & Herb Counter, Shuffle Music) and the hero sprite between visits. Gameplay flags and the seed are not saved between visits: reopen the page from a link (it holds the flags, seed and version), a saved preset or the seed history to get them back.
- Copying a save does not copy its `Warp Whistle` list. Continuing a game at 0 XP is treated as a new game and clears the list and the `Run Bank`.
- If too many flags that require ROM space are active at the same time, it might not be possible to generate a seed. The site checks 14 flags when a build runs out of room: Free Charlock, Run Bank, Warp Whistle, Hurtmore Doors, Build Options, Encounter Rate, Show Key & Herb Counter, Radish Finish, Run Mechanics, Level Refill, Return Escapes, NPC Guillotine, Unbreakable and Auto Doors. Turn one of those off if you run into that problem. Not measured since the bank 7 fallbacks, so the order of how much each saves is unknown.
