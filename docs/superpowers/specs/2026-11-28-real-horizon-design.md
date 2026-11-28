# The real horizon in the 3D view - design

## Intent

The owner, 28.11: «сейчас горизонт немного слабый, ты генерируешь, оно вроде и не плохо но не то. надо решение которое
было бы быстрое и красивое», and what «то» is: «ну вот то что игрок описал, но для каждой карты и местности отдельно».
The player is a YouTube viewer (28.11): Rune-Midgard as one world - Geffen Tower seen from the bridge west of Geffen
while hunting Fabres, an airship leaving Izlude seen from the Poring fields south of Prontera.

Today the 3D view's horizon is procedural: per climate region (core/region_look, 20 regions) the card ray-marches
invented mountains into a 360° strip (`horizon_bake_ps`, D3D12 horizon.cpp, D3D11 renderer11 horizon_[2]) and
`skyPanorama` lights it each frame. It looks alike everywhere, and `horizon_bake_ps` alone took 73 s to compile on the
Radeon 610M laptop at the first start after a shader change.

Mock-ups and measurements: https://uaro.kiev.ua/docs/real-horizon/ (offline renders on the real map data,
/root/uaro-video/catalog/work/hz fpr3) - the owner: «очень неплохо. не идеально».

## Decided by the owner (28.11)

- Step A first: the far picture - each outdoor map shows its real neighbours in their true directions. Step B later:
  the near ring (the next field's real ground past the map's edge).
- Way 1 of three: bake on the player's PC from the client's own files at the first visit to a map, then keep it;
  «устраивает если 1-2 сек».
- Landmarks visible from afar («должно быть видно из далека»), raised by distance («поднимаем. покажи на макете»):
  towns and castles only, fields' relief as in the data; k = 1 up to 150 cells from the eye, rising smoothly to K from
  900 cells. The strength by the page's series K = 1..4 drawn the design's way: «K = 4, с подьемом» (28.11).
- On by default in the 3D view («да», 28.11) - it replaces today's panorama, which is on by default.

## Goals, non-goals, anti-goals

- Goals: the 184 outdoor maps of the world sheet (23 towns + fields) each show the neighbours within two grid steps;
  towns and castles readable on the horizon; no shader compile of note; the first visit's bake at most 2 s on the
  laptop, off the game's and the renderer's frames; later visits at once; day, dusk and night lit as today.
- Non-goals (step A): the near ring (B); moving things (the airship - its maps exist, airplane/airport - a later
  item); dungeons and rooms (their vaults stay); true geography (the sheet is a schematic grid).
- Anti-goals: a hitch at a map's entry; a bigger download; a longer first start; the near map looking any different.

## Constraints

- render64 (x64) draws the sky and the panorama in both D3D12 and D3D11; it already reads map files in the background
  (gpu::MapWorld: the data folder, then DATA.INI's archives in order).
- The world sheet is on the player's PC: the settings app's reference pack writes it (layout::kReferenceWorld, from
  https://uaro.kiev.ua/assets/worldmap/worldmap.json). It can be missing (the app offline): then the fallback below.
- Memory: up to 24 neighbours of 150-200 k ground and 40-100 k model vertices each - the bake streams them, one map at
  a time into the strip, never all at once.
- The game server is not touched. Lines ≤ 120; dist/*.ini CRLF; FXC rules (no heavy shader added).

## Approaches

| | Way | Measured (28.11, Ryzen 7 8700GE; the laptop ~2× slower, an estimate) | Trade-off |
|---|---|---|---|
| **1 (picked)** | Bake at the player's first visit from the client's own files, keep it on disk | 10-22 neighbours: unpack 0.07-0.19 s; build 2.3/0.8/0.7 s with 1/4/8 threads (towns all models, fields big + every 8th); CPU draw 1.3-2.0 s single thread; strip ~200 KB as JPEG | No download, the player's own textures, new maps by themselves; a first visit's 1-2 s in the background |
| 2 | Bake on our side, ship a pack | ~3 s a map, 184 maps ~10 min; ~37 MB (×2 with a night layer) | A download, the textures not the player's, a re-bake at each map change |
| 3 | A landmark atlas over generic land | A few MB, instant | Only the landmarks are real - between them «не то» again |

The bake's drawing: on the CPU in core (my call, below) - one implementation for both APIs, tested on the host, no
shader at all. If the laptop's first visit goes past 2 s, the drawing moves to the card (a plain raster pass), the
rest unchanged.

## Design

### Which maps, where

- The main map's tile on the sheet; neighbours = tiles within two grid steps (Chebyshev, the grid's step ~58 px).
  Offsets in cells = (their tile centre − ours) × 400 / 58, +x east, +z north (y on the sheet down).
- A small table corrects towns whose tile is smaller than their map (Juno: placed by hand, checked on the mock-ups).
- Maps not on the sheet: dungeons and rooms - no panorama (their vaults as now); outdoor maps off the sheet (event
  maps) and a missing sheet - today's procedural strip, baked by its CPU twin (core/horizon_terrain) in the same
  background thread, so `horizon_bake_ps` and its passes go in every case.

### The bake (a background thread of render64, at a map's entry)

1. Read each neighbour's .gnd and .rsw and the models it names, through MapWorld's reader; each model file parsed
   once for all the neighbours.
2. Far meshes, one map at a time: the ground one quad a GND cell, no wall faces, void cells skipped; its colour the
   cell's texture's average (each texture decoded once to its average) times the cell's lightmap brightness. Models:
   towns and castles all of them; fields the big ones (taller than 70 or wider than 100 units) and every 8th other.
3. Levelling: by the ground's median; a sea map (more than a third of its ground under its water) by the water level.
   Water by cells (runs along each row) at the map's level.
4. Landmarks raised (towns and castles - no «fild» in the name): heights over the map's median times
   k(d) = 1 + (K − 1)·smoothstep(150, 900, d), d the vertex's distance from the main map's middle in cells, K = 4.
5. Raster into the strip, in the format today's strip has, so `skyPanorama` stays as it is: two RGBA8 targets -
   t1 the land's colour and its coverage, t0 the normal, the sun's shadow and the haze - both premultiplied by the
   coverage (shaders.cpp at horizon_bake_ps, core/horizon's Level for the sizes);
   the projection cylindrical straight from each vertex (azimuth, rise -0.05..0.35 rad), a triangle crossing 0°/360°
   split, a depth buffer kept across the maps; the strip's bands drawn by threads (cores − 1).
6. The gaps between maps: land under it all at the lower ground level, the main map's commonest ground colour.
7. Into the cache, then up to the card (both layers), faded in over 0.5 s. Until then: the sky and the haze alone.

### The cache

- `uaro-graphics\cache\horizon\<map>.hz`: a header (the bake's version, its key) and both layers deflated.
- Its key: the bake version, K, the sheet's hash, and each neighbour's name, size and time in its archive.
- A later visit: read, inflate, upload - target under 50 ms.

### Settings

- [view3d] panorama stays the switch, on. New: [view3d] far_landmarks - the raise's strength (off, ×2, ×3, ×4 default),
  in the 3D view's group on «Гра»; its words in the three languages when built (quoted from strings.cpp then).

### The log and the check

- `horizon: <map> - N neighbours, read X ms, built Y ms, drawn Z ms, cached` and `horizon: <map> from the cache (X ms)`.
- The full check's probe (3.0.24-beta.57) already walks [view3d]; its trace (the frame's change) covers the strip.

## Testing

- Host (core): neighbours and offsets from a sheet (gef_fild07 → geffen at +407, 0 cells); k(d) at 100, 500, 1000
  cells; the seam split (a triangle across 0°); a streamed raster equals a whole one (small synthetic maps); the cache
  key changes when a neighbour's file changes; the sea rule.
- Windows (MCP, the laptop and the desktop): the first visit's bake ≤ 2 s on the laptop, no frame over 50 ms meanwhile
  (perf), a cache hit under 50 ms, the strip seen on gef_fild07 (Geffen east), prt_fild09 (Prontera north-east),
  gef_fild07 (Glast Heim west-north-west).

## Left to the builder

- Thread count and band layout; the strip's size per card level (today's levelForCard); decimation on weak CPUs if
  the 2 s is missed; where exactly the land under the gaps sits for maps with deep valleys.

## Open questions (the owner)

None left: the raise's strength (K = 4) and on by default (yes) answered 28.11.
