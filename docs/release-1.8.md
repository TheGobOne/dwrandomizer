# Dragon Warrior Randomizer, TheGobOne Remix 1.8

Build your own ROM at https://thegobone.github.io/dwrandomizer/ (you supply your own vanilla Dragon Warrior ROM).

Changes since 1.7.4.

## New Remix flags

- **Torch and Fairy Water Crits:** thrown Torches and Fairy Water can crit using the hero's sword crit chance (requires Torches in Battle; hits the Dragonlord only when DL1 Crits or DL2 Crits allow it).
- **DL2 Damage Box:** displays a live total-damage `DMG` box during the Dragonlord's second form (including when disguised).
- **Princess Coordinates:** once Gwaelin is returned to Tantegel, standing still on the overworld shows your N/S and E/W distance from Tantegel below the pop-up stats window.
- **X Search Spot:** once Gwaelin is returned to Tantegel, marks the overworld search spot on the map with a `?` tile.
- **Gwaelin's Love:** removed only when Princess Coordinates or X Search Spot is on (Cursed Princess keeps Gwaelin's Love).
- **Gob Standard:** updated to the 45-letter flag code with all 4 new flags enabled.

## Music and themes

- **Random Theme + Theme Music + Custom Pack:** with `Theme: Random` and `Theme Music: On`, a rolled non-Classic/non-Winter theme plays its own theme soundtrack, falling back to a loaded custom music pack only when `Classic` or `Winter` rolls.
- **Custom music fixes:** fixed opening notes being muted on vanilla jingles and battle stings, fixed a wrong APU register write in `@DoneSquare`, fixed `pick_like_site` grouped-slot handling and 256-row pattern lengths, and added a `.dmc` size check in `tools/build_music.py`.

## Archipelago

- **No Numbers rejected:** Archipelago now rejects `No Numbers` (auto-disabling it with a warning if set to Random), matching the site, APWorld, and docs.
- **Client and site guards:** added RAM/map/mail/inventory/herb/key safety guards in the BizHawk client, fixed progression item text punctuation, quoted YAML slot names generated on the site, and surfaced CLI `stderr` first on patch failures.

## Gameplay, dungeon, and stability fixes

- **Battle music on throws:** fixed Torch and Fairy Water throws stopping battle music when incrementing the attack counter (`inc_attack_quiet`).
- **Stairs, keys, and dungeons:** fixed duplicate Charlock loop warp (`WARP_CHARLOCK_LOOP`) and `follow_warp` lookup order in Stair Shuffle, fixed Swamp Cave key double-counting across 2 shuffled entrances, fixed chest `(x, y)` overlaps on rotated dungeons, fixed chest bin cap off-by-one (`< 8`) plus Tantegel Basement/Garinham bins, and kept the `repel_table` cap synced.
- **Core 6502 and space safety:** fixed `DL2_COL` attribute alignment (`23 -> 24`), made 3-byte timer snapshots atomic (`snapshot_timer`), padded fixed-bank `JMP chain` blocks ending in `$FF`, cleared dirty Bank 7 slots on `princess_coordinates_room` rollback, and fixed `Free Charlock + Princess Coordinates` flag rules.
- **Spoiler, site, and CLI:** fixed `altRunning` and `Custom Music Pack` spoiler fields, zero-size map fit, Clear Pin restore after PNG export, empty Open Charlock search indexing, 45-letter typo truncation in `cleanFlags()`, Changelog search clear, CLI `--generated-map off` note, and unknown AP theme fallback.
