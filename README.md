<div align="center">

<a href="https://thegobone.github.io/dwrandomizer/">
  <img src="docs/assets/banner.svg" alt="Dragon Warrior Randomizer - TheGobOne Remix v1.8.2" width="920">
</a>

<br>

<a href="https://thegobone.github.io/dwrandomizer/">
  <img src="docs/assets/launch-cta.svg" alt="Launch Web Generator" width="380">
</a>

<br><br>

[![Release](https://img.shields.io/github/v/release/TheGobOne/dwrandomizer?style=for-the-badge&color=ffd23f&labelColor=0d1538)](https://github.com/TheGobOne/dwrandomizer/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/TheGobOne/dwrandomizer/ci.yml?branch=main&style=for-the-badge&label=CI&labelColor=0d1538)](https://github.com/TheGobOne/dwrandomizer/actions/workflows/ci.yml)
[![Live Site](https://img.shields.io/badge/Web_App-Live-2ea44f?style=for-the-badge&labelColor=0d1538)](https://thegobone.github.io/dwrandomizer/)
[![WebAssembly](https://img.shields.io/badge/WASM-Client--Side-654ff0?style=for-the-badge&labelColor=0d1538)](site/)
[![Archipelago](https://img.shields.io/badge/Archipelago-Multiworld-4ea1ff?style=for-the-badge&labelColor=0d1538)](docs/ARCHIPELAGO_SETUP.md)
[![License: MIT](https://img.shields.io/badge/License-MIT-b9c4ff?style=for-the-badge&labelColor=0d1538)](LICENSE)

<br>

**A feature-packed NES *Dragon Warrior* randomizer remix — playable right in your browser.**

[Visual Themes](#visual-themes--built-in-music) · [Highlights](#remix-highlights) · [Quick Start](#quick-start) · [All 29 Features](#all-29-remix-features) · [Technical Notes](#technical-notes--known-issues) · [Credits](#credits--license)

<br>

<img src="site/sprites/Loto.png" width="48" alt="Loto">
<img src="site/sprites/DW2%20Prince%20of%20Midenhall.png" width="48" alt="Prince of Midenhall">
<img src="site/sprites/DW3%20Hero.png" width="48" alt="Dragon Warrior III Hero">
<img src="site/sprites/DW4%20Hero.png" width="48" alt="Dragon Warrior IV Hero">
<img src="site/sprites/Link.png" width="48" alt="Link">
<img src="site/sprites/Slime.png" width="48" alt="Slime">
<img src="site/sprites/Metal%20Slime.png" width="48" alt="Metal Slime">
<img src="site/sprites/Gwaelin.png" width="48" alt="Princess Gwaelin">
<img src="site/sprites/Dragonlord.png" width="48" alt="Dragonlord">

</div>

> [!NOTE]
> **Lineage & ROM Requirement:** This is a hobby remix of [juef17's fork](https://github.com/juef17/dwrandomizer), built on [mcgrew's Dragon Warrior Randomizer](https://dwrandomizer.com/). For balanced tournament play, use mcgrew's official version.
> You must supply your own unmodified US *Dragon Warrior* (NES) `.nes` ROM (PRG0 or PRG1). **No ROMs are included or distributed.**

<div align="center">
  <img src="docs/assets/divider.svg" alt="" width="920">
</div>

## <img src="site/sprites/Red%20Slime.png" width="24" alt=""> What's New in v1.8.2

- **v1.8.2 fixes:** Riverlands maps at Normal size build, chests close after 8 in 1 trip, the throne room stairs work with Random Chest Locations and Stair Shuffle, plus Archipelago and site fixes. → [Release Notes](docs/release-1.8.2.md)
- **v1.8.1 — Fixes:** Chests in the corner of a rotated dungeon floor can be opened, OUTSIDE leaves Charlock with Stair Shuffle on, and townspeople stay in step after a Treasure Guards fight in a town. → [Release Notes](docs/release-1.8.1.md)
- **v1.8 — 4 new flags:** Torch and Fairy Water Crits, DL2 Damage Box, Princess Coordinates and X Search Spot. Theme Random plays the picked theme's own music over a loaded pack, plus fixes for Stair Shuffle, swamp keys, chests on rotated floors and music packs. → [Release Notes](docs/release-1.8.md)
- **v1.7.4 — Real theme tiles:** DW2, DW3 and DW4 use the real game tiles for the overworld, towns and stairs, DW2 and DW3 towns are white on black, and towns blend into the ground they sit on in more themes. → [Release Notes](docs/release-1.7.4.md)
- **v1.7.3 — Final Fantasy themes:** Final Fantasy I and II themes with their own music, more accurate DW2 and DW3 themes, and a bridge fix. → [Release Notes](docs/release-1.7.3.md)
- **v1.7.2 — Patch:** Running away from a battle no longer keeps the battle timer running (every seed gets a new checksum), Classic keeps the Dragon Warrior look on the Zelda II map, Theme Music can be Random, Randomize Flute Music is gameplay again, and Open Charlock keeps places out of Charlock's moat. → [Release Notes](docs/release-1.7.2.md)
- **v1.7.1 — Patch:** Zelda II Map is no longer BETA, Dragon Warrior III and IV roads on the Zelda II map no longer read as sea, a swamp key fix for seeds where Garinham is on another land mass, a Spoiler Log build gets its own world so race seeds stay safe, more personal options, and spoiler log and site fixes. → [Release Notes](docs/release-1.7.1.md)
- **v1.7 — Seed Summary, Zelda II Roads & Interiors:** A 1-screen Seed Summary after the ending with new stats and timers, Safe Roads, darker terracotta Zelda II interiors and rotated bridges, re-leveled theme music, name entry wrapping and preset resets, and Archipelago theme fixes. → [Release Notes](docs/release-1.7.md)
- **v1.6.1 — Authentic Theme SFX:** Fixed Dragon Warrior II, III, and IV Theme Music sound effects so Spell Cast, Outside, Return, and Critical Hit match their authentic NES sounds. → [Release Notes](docs/release-1.6.1.md)
- **v1.6 — Themes, Spoiler Log & QoL:** Added 4 new Visual Themes (`DW2`, `DW3`, `DW4`, `Zelda II`) with built-in Theme Music and SFX, an interactive HTML Spoiler Log, Auto Doors, Faster text speed (`Fast Text` renamed to `Instant Text`), expanded stat scroll end screens (credited to sillydabbit's dabbit edition), rotated north-south bridges, Personal Presets saving Theme/Theme Music/Sprite/Spoiler Log, and Archipelago theme options. → [Release Notes](docs/release-1.6.md)

<details>
<summary>Older releases (v1.5 – v1.5.2 &amp; full changelog)</summary>

- **v1.5.2:** Vanilla & Zelda II map Shuffle (BETA) with Lite/Deep modes and Lock Tantegel, NPC Guillotine keeps shops, Zelda II Open Charlock fix, and a music pack stray-sound fix. → [docs/release-1.5.2.md](docs/release-1.5.2.md)
- **v1.5.1:** Random Map renamed to Generated Map, site changelog and layout fixes, font style/size options, and an Arle Solis walk animation. → [docs/release-1.5.1.md](docs/release-1.5.1.md)
- **v1.5:** 6 new map biomes (`Highlands`, `Provinces`, `Isles`, `Serpent`, `Labyrinth`, `Fjords`), `Continents (Remix)`, the Map Style dropdown, and 53 more hero sprites. → [docs/release-1.5.md](docs/release-1.5.md)
- Full history: [CHANGELOG.md](CHANGELOG.md)

</details>

<div align="center">
  <img src="docs/assets/divider.svg" alt="" width="920">
</div>

## <img src="site/sprites/Loto.png" width="24" alt=""> Visual Themes & Built-In Music

Swap Alefgard's palettes, tiles, NPCs, soundtrack, and NES sound effects with 1 dropdown (or roll `Theme: Random`), plus **139 hero sprites** and full Dn-FamiTracker custom music pack support.

<table>
  <tr>
    <td align="center" width="16.6%">
      <img src="site/sprites/Loto.png" width="48" alt="Classic"><br>
      <strong>Classic</strong><br>
      <sub>Original NES look &amp; sound</sub>
    </td>
    <td align="center" width="16.6%">
      <img src="site/sprites/Slime.png" width="48" alt="Winter"><br>
      <strong>Winter</strong><br>
      <sub>Snow-covered Alefgard</sub>
    </td>
    <td align="center" width="16.6%">
      <img src="site/sprites/DW2%20Prince%20of%20Midenhall.png" width="48" alt="Dragon Warrior II"><br>
      <strong>Dragon Warrior II</strong><br>
      <sub>Tiles, NPCs + DW2 Music &amp; SFX</sub>
    </td>
    <td align="center" width="16.6%">
      <img src="site/sprites/DW3%20Hero.png" width="48" alt="Dragon Warrior III"><br>
      <strong>Dragon Warrior III</strong><br>
      <sub>Tiles, NPCs + DW3 Music &amp; SFX</sub>
    </td>
    <td align="center" width="16.6%">
      <img src="site/sprites/DW4%20Hero.png" width="48" alt="Dragon Warrior IV"><br>
      <strong>Dragon Warrior IV</strong><br>
      <sub>Tiles, NPCs + DW4 Music &amp; SFX</sub>
    </td>
    <td align="center" width="16.6%">
      <img src="site/sprites/Link.png" width="48" alt="Zelda II"><br>
      <strong>Zelda II</strong><br>
      <sub>Tiles + Zelda II Music &amp; SFX</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="16.6%">
      <img src="site/sprites/FF%20Fighter.png" width="48" alt="Final Fantasy I"><br>
      <strong>Final Fantasy I</strong><br>
      <sub>Tiles + FF1 Music</sub>
    </td>
    <td align="center" width="16.6%">
      <img src="site/sprites/FF%20Black%20Mage.png" width="48" alt="Final Fantasy II"><br>
      <strong>Final Fantasy II</strong><br>
      <sub>Tiles + FF2 Music</sub>
    </td>
  </tr>
</table>

> Want your own NES soundtrack? Build a JSON5 FamiTracker pack with the [NES Custom Music Tool](https://github.com/TheGobOne/NES-Custom-Music-Tool) and drop it straight into the generator (up to 24 songs per ROM).

<div align="center">
  <img src="docs/assets/divider.svg" alt="" width="920">
</div>

## <img src="site/sprites/Dragonlord.png" width="24" alt=""> Remix Highlights

<table>
  <tr>
    <td width="50%" valign="top">
      <h3><img src="site/sprites/Link.png" width="22" alt=""> Worlds &amp; Map Generation</h3>
      <ul>
        <li><strong>13 Generated Biomes:</strong> Continents (Remix), Caldera, Wasteland, Riverlands, Lake, Earth, Westeros, Highlands, Provinces, Isles, Serpent, Labyrinth, and Fjords.</li>
        <li><strong>Zelda II Map &amp; Shuffle:</strong> Play on the Zelda II overworld, or run Lite/Deep town &amp; cave shuffle with optional Lock Tantegel.</li>
        <li><strong>Safe Start &amp; Charlock Safety:</strong> Clear swamp within 3 tiles of Tantegel and keep Erdrick's Sword out of Charlock chests.</li>
      </ul>
    </td>
    <td width="50%" valign="top">
      <h3><img src="site/sprites/Slime.png" width="22" alt=""> Quality of Life &amp; Speed</h3>
      <ul>
        <li><strong>Zero-Menu Exploration:</strong> <strong>Auto Doors</strong>, <strong>Auto Stairs</strong>, <strong>Fast Hills</strong>, and <strong>Responsive Controls</strong> eliminate clunky menu friction.</li>
        <li><strong>Faster Pacing:</strong> Faster Text / Instant Text, Fast Flute, Discard Flute, and Bigger Radiant (160 steps at full radius 7).</li>
        <li><strong>HUD &amp; Comfort:</strong> Key &amp; Herb Counter on the stats window, Disable Screen Shake, Disable Cursor Blink, and expanded stat scroll end screens.</li>
      </ul>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3><img src="site/sprites/DW4%20Hero.png" width="22" alt=""> Combat &amp; Escapes</h3>
      <ul>
        <li><strong>Encounter Rate Danger Meter:</strong> Low, Medium, or High smooth out step randomness instead of pure per-step rolls.</li>
        <li><strong>Run Bank:</strong> Wins bank guaranteed escapes you spend with the <code>BANK</code> battle command (pair with <code>Vanilla</code> Run Mechanics).</li>
        <li><strong>Quick Spell &amp; Fast Finale:</strong> 1-tap recast for your last spell (with optional Swap), <strong>Free Charlock</strong>, and <strong>Auto Return</strong> after the Dragonlord.</li>
      </ul>
    </td>
    <td width="50%" valign="top">
      <h3><img src="site/sprites/DW4%20Taloon.png" width="22" alt=""> Interactive HTML Spoiler Log</h3>
      <ul>
        <li><strong>Self-Contained Viewer:</strong> Generates a standalone <code>.spoiler.html</code> with Open in New Tab, Download, and Copy Text export.</li>
        <li><strong>Everything Mapped:</strong> Overview, Overworld &amp; Dungeon Floor Maps, Chests &amp; Searches, Shops &amp; Inns, Bestiary &amp; Zones, Hero Growth, Stair Shuffle routes, Hints, and Flags.</li>
      </ul>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3><img src="site/sprites/DW3%20Hero.png" width="22" alt=""> Web Generator Power Tools</h3>
      <ul>
        <li><strong>Runs 100% in Browser (WASM):</strong> Instant ROM patching with zero uploads and desktop-focused RPG tabs.</li>
        <li><strong>Built-In Utilities:</strong> Press <code>/</code> to search flags (with a <em>Changed</em> filter), watch live main-bank ROM free bytes, save Personal Presets, and copy race-safe links that leave personal options out.</li>
      </ul>
    </td>
    <td width="50%" valign="top">
      <h3><img src="site/sprites/Gwaelin.png" width="22" alt=""> Archipelago Multiworld</h3>
      <ul>
        <li><strong>Multiworld Ready:</strong> Generates Archipelago-patched ROMs with Theme and Theme Music options supported in YAML, APWorld, and CLI.</li>
        <li><strong>Full Setup Guide:</strong> See <a href="docs/ARCHIPELAGO_SETUP.md">docs/ARCHIPELAGO_SETUP.md</a> for Windows / FCEUX setup and supported flags.</li>
      </ul>
    </td>
  </tr>
</table>

<div align="center">
  <img src="docs/assets/divider.svg" alt="" width="920">
</div>

## <img src="site/sprites/DW2%20Prince%20of%20Midenhall.png" width="24" alt=""> Quick Start

### 1. Web Generator (Recommended)

Open **[thegobone.github.io/dwrandomizer](https://thegobone.github.io/dwrandomizer/)** (built from [`site/`](site/) via WebAssembly; desktop browsers only):

1. Load your unmodified US *Dragon Warrior* `.nes` ROM (PRG0 or PRG1).
2. Pick a preset or customize your flags, visual theme, sprite, and optional music pack.
3. Click **Randomize** to download your patched `.nes` (and optional `.spoiler.html`).

### 2. Command Line

Build with CMake 3.13+ and a C compiler (built on Windows with GCC and MinGW Makefiles):

```sh
cmake -S . -B build
cmake --build build
```

Generate a ROM:

```sh
dwrandomizer [options] <rom_file> [flags [seed [sprite]]] <output_dir>
```

Leave out `flags` to use the default set, and leave out `seed` for a random one. Put remix options first:

```sh
dwrandomizer --theme dw4 --encounters low --bank-level easy --music pack.json5 dw.nes out/
```

Flag codes are **40, 42, 44, or 45 letters** (`A-Z` and `2-7`), depending on active flags; other lengths are refused. Run `dwrandomizer` with no arguments to list all options and sprite names, or browse **[docs/FLAGS.md](docs/FLAGS.md)** ([Biome codes](docs/FLAGS.md#biome) · [CLI options](docs/FLAGS.md#command-line-options)).

### 3. Archipelago Multiworld

Follow **[docs/ARCHIPELAGO_SETUP.md](docs/ARCHIPELAGO_SETUP.md)** for full setup steps, supported flags, and what was verified.

<div align="center">
  <img src="docs/assets/divider.svg" alt="" width="920">
</div>

## <img src="site/sprites/Metal%20Slime.png" width="24" alt=""> All 29 Remix Features

<details>
<summary><strong>Click to expand the full 29-feature table</strong> (every fork + remix option is documented in <code>docs/FLAGS.md</code>)</summary>

<br>

| Feature | Summary |
|---|---|
| **Themes** | 8 visual themes (`Classic`, `Winter`, `Dragon Warrior II`, `Dragon Warrior III`, `Dragon Warrior IV`, `Zelda II`, `Final Fantasy I`, `Final Fantasy II`) plus `Random`, with custom NES palettes and tiles, NPCs for `DW2`, `DW3` and `DW4`, and built-in Theme Music (`DW2`, `DW3`, `DW4`, `Zelda II`, `FF1`, `FF2`, or Random to let the seed pick 1 of those 6 soundtracks or Classic), with sound effects for `DW2`, `DW3`, `DW4` and `Zelda II`. |
| **Custom Music** | Load a JSON5 pack of FamiTracker modules; tagged scenes and events play your songs. |
| **Biome** | 13 generated map shapes: Continents (Remix), Caldera, Wasteland, Riverlands, Lake, Earth, Westeros, Highlands, Provinces, Isles, Serpent, Labyrinth, and Fjords (requires Generated Map). |
| **Safe Start** | Swamp within 3 tiles of Tantegel becomes grass (except within 3 tiles of Charlock). |
| **Encounter Rate** | Low, Medium, or High use a danger meter instead of a roll on every step. |
| **Run Bank** | Wins earn banked escapes; spend one with the `BANK` battle command. |
| **Auto Return** | Winning against the Dragonlord returns you to Tantegel. |
| **Free Charlock** | Entering Charlock puts you beside the Dragonlord. Talk to him to start the fight. |
| **Quick Spell** | A battle command that casts your last spell again. |
| **Swap Quick Spell** | Puts `SPELL` in the top-right slot and the quick spell under it. |
| **Show Key & Herb Counter** | Displays keys and herbs on the bottom row of the stats window. |
| **Disable Screen Shake** | Keeps the screen still when you take damage. |
| **Auto Stairs** | Stepping onto stairs takes them right away, with no `STAIRS` command. |
| **Auto Doors** | Walking into a locked door opens it with a key, with no `DOOR` command. |
| **Responsive Controls** | Short presses are no longer missed; on the overworld, walking and the command window answer at once. |
| **Fast Hills** | A step onto a hill takes as long as a step onto grass. |
| **No Sword in Charlock** | Erdrick's Sword is never in a chest in Charlock Castle. |
| **Bigger Radiant** | Radiant's full radius-7 light lasts 160 steps before shrinking (twice the original 80) and starts growing from radius 5 in a cave instead of 3. |
| **Torch and Fairy Water Crits** | Thrown Torches and Fairy Water can land critical hits using the hero's sword crit chance (requires Torches in Battle; Dragonlord only when DL1/DL2 Crits allow it). |
| **DL2 Damage Box** | Shows a live total-damage box in the corner during the Dragonlord's second form (and when disguised). |
| **Princess Coordinates** | Once Gwaelin is returned home, standing still on the overworld shows your N/S and E/W distance from Tantegel below the stats window (removes Gwaelin's Love). |
| **X Search Spot** | Once Gwaelin is returned home, marks the overworld search spot on the map with a `?` block (removes Gwaelin's Love). |
| **Zelda II Map** | Uses the Zelda II overworld map. Cannot combine with Generated Map. |
| **Shuffle** | Lite or Deep shuffle of towns and caves on the Vanilla or Zelda II map, plus Lock Tantegel. Cannot combine with Generated Map. |
| **Disable Cursor Blink** | Keeps the menu cursor arrow solid instead of blinking. |
| **Fast Flute** | Plays only the climbing scale from the Fairy Flute song, with or without Speed Hacks. |
| **Discard Flute** | With a full inventory, lets you drop the flute for a new item or sell it to a shop for 1 G. |
| **Archipelago** | Builds a ROM for an Archipelago multiworld (played in BizHawk with NesHawk). See [docs/ARCHIPELAGO_SETUP.md](docs/ARCHIPELAGO_SETUP.md). |
| **Website** | Single-page WebAssembly generator with tabbed options, `/` search, live ROM space check, Personal Presets, and interactive HTML Spoiler Log. |

</details>

## <img src="site/sprites/DW4%20Healie.png" width="24" alt=""> Technical Notes & Known Issues

<details>
<summary><strong>Custom Music, Frame Timing &amp; Escapes</strong></summary>

<br>

### Custom music and lag

To make a pack, use the [NES Custom Music Tool](https://github.com/TheGobOne/NES-Custom-Music-Tool).

Custom music runs its driver every frame, and that work takes time the game needs for walking and text. The remix budgets for it, so walking should not stutter:

- **Walking:** With the wait loop in place, a beat can be dropped during a walking step, never 2 in a row, so the music stays at least half speed. The 1.0 release notes ([docs/release-1.0.md](docs/release-1.0.md)) record a test walk through Garinham where 93% of steps took the normal 16 frames, against 89% with no custom music. That test is not in this repo and was not repeated for later versions. Rarely, the build log says `"No room for the music wait loop"`: the music then runs from the frame only and busy frames can slow (not measured).
- **Battles and text:** Every beat plays, even while you hold A through a fight or a message.
- **Stepping off a standstill in towns:** The first step can take longer than later steps because the game waits for its NPCs. This was seen by hand and is not measured in the repo.

The timing notes come from FCEUX runs. Nothing here was checked on hardware.

### Escapes

**Run Mechanics** (Battle tab) changes how a run attempt is decided. **Run Bank** gives guaranteed escapes that you spend, and cannot be used on the Dragonlord. With Run Bank, set Run Mechanics to `Vanilla`. Details: [Run Bank](docs/FLAGS.md#run-bank) and [Run Mechanics](docs/FLAGS.md#run-mechanics).

</details>

<details>
<summary><strong>What This Does Not Do, Tested Emulators &amp; Known Issues</strong></summary>

<br>

### What this does not do

- Does not include, download, or distribute ROMs.
- Seeds and flag codes are **not** compatible with mcgrew's or juef17's versions.
- Custom music packs cannot replace sound effects, and each ROM fits at most **24 songs** from a pack (`MAX_PLACED` in `common/custom_music.c`).
- Targets desktop browsers only. Phones are not supported.
- Archipelago rejects 8 gameplay flags when on. A rejected flag set to Random is turned off with a warning, and the BizHawk Client logs which ones on connect. See [docs/ARCHIPELAGO_SETUP.md](docs/ARCHIPELAGO_SETUP.md).

### Tested on

The maintainer tests with **FCEUX** (main emulator) and **Mesen 2** (automated test runner). Nestopia, original hardware, and flash carts are not checked.

### Known issues

Each item notes whether it was measured (an emulator run or build sweep) or only read from the code:

- **Main-bank space limits:** Some random flag codes fail to build with `"Not enough space"`. *Measured:* 1 of 300 random flag codes failed in a sweep on 2026-11-18 (build 1.2.2), down from 5 of 300 before the bank 7 fallbacks (recorded in commit `6341b41`, with no sweep script). Turn off one of `Build Options`, `Hurtmore Doors`, or `Warp Whistle` and try again.
- **Bank fallbacks:** *Read from code, not measured:* When the main program bank is full, some routines run from bank 7 behind a far call and the title checksum window can move to bank 1. Other code still needs room in the main bank, and a build stops if it finds none. Archipelago builds run some game-start code from bank 3 and may omit the checksum from the title menu (logged during build).
- **Archipelago + custom music fit:** *Measured:* 90 of 90 seeds with the Gob Standard preset fit the music wait loop and hooks before the bank 7 fallbacks (not repeated on the current build). If the build log says `"No room for the music wait loop"` or `"No room for the music hooks"`, see [docs/ARCHIPELAGO_SETUP.md](docs/ARCHIPELAGO_SETUP.md).
- **Town standstill first step:** The first step off a standstill in towns can take longer than later steps (*seen by hand*, not measured in the repo; 1.0 release notes say up to 25 frames).
- **Music timing scope:** Custom music timing was measured in FCEUX (1.0.1, 1.2.0, and 1.2.1 notes cite FCEUX and Mesen; 1.0 cites FCEUX only). Nothing is recorded for hardware.

</details>

<div align="center">
  <img src="docs/assets/divider.svg" alt="" width="920">
</div>

## Credits & License

- **mcgrew (Thomas McGrew)** — Created the original [Dragon Warrior Randomizer](https://dwrandomizer.com/) that everything here builds on.
- **juef17** — Created the [fork](https://github.com/juef17/dwrandomizer) extended by this remix: Disguised Dragonlord, Vendor Shuffle, Warp Whistle, Hints, Normalized XP/Gold, and many more flags.
- **[sillydabbit](https://github.com/sillydabbit/dwrandomizer)** (dabbit edition, MIT) — 53 hero sprites (authored by Angel FM, sillydabbit, Zatrex17, Dwedit, and HoodyTwoShoes, mostly via Avodroc42's sprite tool), expanded stat scroll end screens (area times, item timestamps, spell timestamps), the key access + Instant Text search fixes in 1.5, and the OUTSIDE and townspeople fixes in 1.8.1.
- **Additional contributors** (also credited in [docs/FLAGS.md](docs/FLAGS.md)) — Crump's Brother (Build Options, Forfeit Trigger), AsmadiGames (flute music), Cyberdark86 & Angel_FM (Winter Theme), aaron2u2 & omegastrep (XP/Gold limits), and bran, auriplane & nicetas (credits music).
- **Music driver** — Custom music plays through a Dn-FamiTracker driver; see licenses in [`tools/custom-music/`](tools/custom-music/).

Licensed under the **MIT License** — see [LICENSE](LICENSE). Copyright 2015–2024 Thomas McGrew.
