# Alternate map generation algorithms

Investigation for the `new-map-generation` branch. Nothing here has been built or run. Every size and retry figure for a new algorithm is an estimate until a prototype measures it.

## What the generator does today

Source: `common/map.c`.

- `map_fill` grows blobs. It picks a random point, then for each point in its list adds a random subset of the 4 neighbours, until it has placed a random size between `max_fill / 4` and `max_fill`. Mountains are limited to 2 directions, so they come out as diagonal streaks.
- `biome_fill` and `biome_landmass` lay down 16 blobs per layer (a shuffled bag of tile types) over water or grass. The layer count is `size / 10` (12 on a full map) and blobs shrink as layers go on.
- `map_smooth` turns any single tile that sits between 2 matching tiles in the same row into that tile.
- Rivers are random walks with a main direction (`map_add_river`, `biome_river`).
- Caldera and Lake cut a wobbly circle coast (`biome_coast`). Earth and Westeros read a hand-drawn outline (`biome_template`).
- Bridges join landmasses (`add_bridges`). Then `place_landmarks`, the token, `places_reachable` and `map_encode` run. Any failure jumps back to `retry_map`, up to 2000 tries.

Benefits of the current approach:

1. Cheap and integer-only, so the CLI and the wasm site draw the same map for a seed.
2. Big blobs make long runs in each row, which keeps the map under the ROM budget.
3. All 7 biomes use it (Earth and Westeros fill with it before their outline), so a change in 1 place reaches every random map.

Drawbacks:

1. Terrain has no structure. Mountains, forest and desert land anywhere, so there are no ranges, no forest belts and no deserts away from water.
2. Later layers paint over earlier ones, so the map is a patchwork of overlapping blobs. Most of the "noise" players see comes from this.
3. Rivers are walks that only follow a direction. They don't run from high ground to the coast.
4. Land shape and tile type come from the same blobs, so you can't tune the coast without changing the terrain mix.

## Constraints any new algorithm has to meet

1. **Row RLE budget.** The encoded map must fit in 2294 bytes (`MAP_ENCODED_SIZE`). Each byte is 1 tile type and a run of up to 16 tiles, and runs only go along a row. 120 rows is about 19 bytes per row, so a row can change tile about 19 times. An identical row can share an earlier row's bytes. Vertical detail is free and horizontal detail is expensive. Per-tile noise breaks this budget.
2. **Integer-only determinism.** `coast_dir` is a lookup table so the same seed draws the same coast in every build. Floating point Perlin, `sqrt` or trig in map code is a risk. Each candidate below needs an integer version.
3. **Retry gate.** A map is redrawn unless the 2 largest landmasses hold enough land (`size * 42` tiles on most biomes), Tantegel and Charlock fit (`charlock_fits`), every place can be reached (`places_reachable`) and the map encodes. Each retry costs time in the browser, so an algorithm that fails often feels slow on the site.
4. **3 map sizes.** 60, 90 and 120 tiles, centred on the 120 square. Template biomes (Earth, Westeros) are always 120.
5. **7 terrain tiles.** Grass, desert, hill, mountain, water, trees and swamp. Hills and mountains are the only height cues the player sees.
6. **Monster zones.** The overworld is an 8 by 8 grid of 15 by 15 tile cells (`randomize_zone_layout` in `common/dwr.c`). Terrain doesn't change zones, so no algorithm needs to know about them.

## Candidates

| Algorithm | What it gives | RLE fit (estimate) | Integer version | Retry risk | Work |
|---|---|---|---|---|---|
| Value noise heightmap with thresholds | Coasts, then hills and mountains on high ground, by height bands | Good with low frequency and a row smoothing pass; poor at high frequency | Value noise on a coarse integer grid with integer interpolation. No floats needed | Low: thresholds set the land fraction directly | Medium |
| Heightmap plus moisture map (2 noise layers) | Biomes by height and wetness: swamp low and wet, desert dry, forest wet and mid | Same as above; the 2nd layer adds edges, so it needs stronger smoothing | Same as above, 2 seeds | Low | Medium |
| Cellular automata cleanup | Rounded coasts and caves of land from random fill | Good after 4 or 5 passes; ragged before | Integer only already | Medium: makes many small islands, which needs bridges or fails the land gate | Small |
| Voronoi regions | Map split into cells, 1 terrain type per cell, coast from cell borders | Very good: straight-ish borders give long runs | Integer squared distances, no `sqrt` | Low | Medium |
| Downhill rivers on a heightmap | Rivers that start on mountains and run to the sea | Good: rivers are 1 tile wide and mostly vertical runs cost little | Integer: step to the lowest neighbour | Low if bridges still run after | Small, but needs a heightmap first |

Notes on each:

1. **Value noise heightmap.** The base for the next 2 rows. Make a coarse grid (for example 8 by 8 tile cells) of random heights, blend between them with integer weights, add 2 or 3 octaves. Water below a level, then grass, trees, hills and mountains as height rises. Mountains then form ranges along ridges. Drawback: on its own it gives rings of terrain around every peak, which looks contour-like. It also changes every random map for a seed, which is fine on this fork since no one races it.
2. **Height plus moisture.** Fixes the rings: the 2nd map decides forest vs desert vs swamp at the same height. This is the usual approach for game overworlds. Drawback: 2 boundaries per region roughly doubles the edges in each row, so it leans hardest on the RLE budget.
3. **Cellular automata.** Fill with random land, then apply "become land if 5 or more of 8 neighbours are land" a few times. Cheap and integer only. Drawback: it only shapes land vs water, so it is a coast tool and not a terrain tool. It tends to leave lots of small islands, which hurts the retry gate.
4. **Voronoi.** Scatter 40 to 80 points, give each a terrain type, colour each tile by its nearest point. Gives clean regions with long runs, the best fit for the budget. Drawback: borders are straight lines and look geometric unless the distance is jittered with a little noise, and pure Voronoi has no height, so mountains don't form ranges.
5. **Downhill rivers.** Once a heightmap exists, start at a high tile and step to the lowest neighbour until water. Small to add. Drawback: rivers can pool in a local dip and stop, so they need a "carve through" rule.

Not worth trying here:

- Wave function collapse: good for tile-art rules, but slow, needs backtracking and has no sense of large shapes. Its edges would break the RLE budget.
- Plate tectonics or erosion simulation: far more code than 7 tile types can show.
- Float Perlin or simplex: same look as integer value noise, with a determinism risk between the CLI and wasm builds.

## Measured results

From `tools/map_proto.c`, a standalone prototype (not part of any build): 500 seeds per algorithm, 120 by 120 maps. The encoder copies the row RLE and row sharing from `map_encode` but skips `optimize_map`, so sizes run a little high. The land gate is the 1st test in `map_generate_terrain` (the 2 largest walkable landmasses hold at least 5040 tiles). Bridges, landmark placement and `places_reachable` are not run, so pass rates are an upper bound on the real ones. Sample maps are in `docs/map-samples/` (`.` grass, `:` desert, `^` hill, `M` mountain, `~` water, `T` trees, `%` swamp).

| Algorithm | Median bytes | 90th percentile | Fits 2294 | Passes land gate | Median land (2 largest) |
|---|---|---|---|---|---|
| Blob (current Continent) | 2022 | 2099 | 100% | 99% | 8837 |
| Heightmap | 1402 | 1491 | 100% | 100% | 8498 |
| Heightmap + moisture | 1679 | 1795 | 100% | 100% | 8497 |
| Heightmap + downhill rivers | 1791 | 1904 | 100% | 100% | 8127 |
| Voronoi, 70 regions | 1379 | 1426 | 100% | 97% | 8371 |
| Cellular automata coast | 1849 | 1917 | 100% | 0% | 880 |

What this changes from the estimates above:

1. The ROM budget is not the limit I feared. Even heightmap + moisture + rivers uses 1791 of 2294 bytes at the median, and the baseline blob map uses 2022. Every noise variant is smaller than the current generator.
2. Heightmap + moisture fits with about 500 bytes to spare at the 90th percentile (1795), enough room for Tantegel, Charlock and towns, which add edges but only a few tiles each.
3. Cellular automata failed as tuned (56% starting land, 5 passes): the land collapses into small pieces. It needs different settings or a different rule. It is not ruled out, but it is the only candidate that needs tuning work before it is usable, so it is the weakest.
4. Voronoi passes the gate 97% of the time. The 3% failures are retries, which the generator already handles.
5. In the heightmap sample the mountains form 1 large mass and some wide ranges. The mountain and hill cutoffs (top 8% and 12% of heights) are guesses and need tuning, and the landmass is wide open grass. That is a look issue, not a pass-rate issue.
6. The heightmap-only row has no forests or deserts by design (grass, hills and mountains only), so its size is a floor.

## Recommendation

Try an integer value noise heightmap as a new biome first, then add a moisture layer and downhill rivers if the look is right.

Why a new biome first: it slots in as 1 more `case` in `biome_terrain` with a `BIOME_*` id, a name in `dwr_biome_names` and an entry in the site's Biome list, so Continent and the other 6 biomes stay unchanged while it is tested. The Archipelago flag check in `archipelago/dwr/flags.py` reads the Biome byte too, so it needs a look when the id is added. If players like it, the same heightmap can later replace `map_fill` for Continent.

## Smallest way to measure

A throwaway prototype in the CLI that draws N seeds per algorithm and prints for each:

1. Encoded size in bytes (against 2294).
2. How many tries `retry_map` needed.
3. An ASCII or PNG dump of the map.

That gives real numbers for the "RLE fit" and "retry risk" columns above. It needs a build and test run, so it waits for your OK.
