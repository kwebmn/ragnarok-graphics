# The real horizon (step A) - implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
> The owner's rule: inline execution, no agents; betas by gship.

**Goal:** each outdoor map on the world sheet shows its real neighbours on the 3D view's horizon, towns and castles
raised by distance (K = 4), baked on the player's PC at the first visit and kept on disk; `horizon_bake_ps` gone.

**Architecture:** core turns the world sheet, the neighbours' .gnd/.rsw/.rsm and their textures' average colours into
far triangles, rasters them on the CPU into today's two strip layers (so `skyPanorama` stays) and keeps them in a
cache file. render64's MapWorld thread runs the bake after a map's own read and hands the layers to D3D12 and D3D11,
which upload them instead of baking with a shader. Off-sheet outdoor maps get today's procedural strip from its CPU
twin, so the shader goes everywhere.

**Tech Stack:** C++17 (render64 x64, MinGW), the repo's TEST() host tests, libdeflate (cache).

**Spec:** docs/superpowers/specs/2026-11-28-real-horizon-design.md (decided 28.11: way 1, raise by distance K = 4,
on by default). Mock-ups and measurements: https://uaro.kiev.ua/docs/real-horizon/ (tools /root/uaro-video/catalog/
work/hz: fpr3, strip.py, game.py).

## Global Constraints

- Lines ≤ 120; dist/*.ini stay CRLF; builds `nice -n 19 ionice -c3`, -j4 at most; win32 and win64 warnings fatal.
- No new heavy shader; FXC rules; the bake never on the game's or the renderer's frame (MapWorld's thread).
- Memory: the neighbours streamed one at a time into the strip; never all their meshes at once.
- The strip's format as today: tex1 = colour × coverage, coverage in alpha; tex0 = normal x, z (×0.5+0.5), the sun's
  shadow, the haze - all × coverage; u = frac(atan2(z, x) / 2π), v by horizon::rowOfRise (rise -0.05..0.35);
  sizes by horizon::levelForCard.
- Raise: towns and castles only (no «fild» in the name); k(d) = 1 + (K − 1)·smoothstep(150, 900, d cells), K from
  [view3d] far_landmarks (off, 2, 3, 4; default 4). Fields: models taller than 70 or wider than 100 units, else every
  8th; towns and castles: all models.
- The game server untouched; new words in uk/en/ru (strings.cpp), quoted names from the uk column.

## Review Focus

1. The player changes maps during a bake - the bake stops at the next neighbour, the new map's starts; the old strip
   is never shown on the new map.
2. The world sheet file missing or the map not on it - the procedural fallback; no crash, no empty sky band.
3. A neighbour's files missing from the archives (custom or removed maps) - skipped, the bake goes on.
4. A triangle across u = 0/1 - drawn at both ends, no gap, no smear across the strip.
5. A cache written by an older bake or another K - baked anew, never shown.

---

### Task 1: core/real_horizon - neighbours, the raise, the landmark rule

**Files:** Create `src/core/real_horizon.{hpp,cpp}`; Test `tests/test_real_horizon.cpp`

**Interfaces (namespace `uagfx::realhz`):**
- `struct Neighbour { std::string map; float dx = 0, dz = 0; };` - cells, +x east, +z north.
- `std::vector<Neighbour> neighbours(const worldmap::Sheet& s, const std::string& map, int steps = 2);` - tiles within
  `steps` grid steps (58 px, Chebyshev, +10 px slack) by centre; offsets (theirs − ours) × 400 / 58, z from −y; a
  fixed table corrects maps whose tile is not their size (`yuno` - value set from the mock-ups). Empty when `map` is
  not on the sheet.
- `bool landmark(const std::string& map);` - no "fild" in the name.
- `float raiseOf(float cells, float k);` - 1 + (k − 1)·smoothstep(150, 900, cells); k ≤ 1 → 1.
- [ ] Tests: `real_horizon_neighbours` (a synthetic sheet: a 5×5 grid of 58 px tiles, the middle one's 24 neighbours;
  the right one at dx 400, dz 0; the top one at dz +400; a map off the sheet → empty), `real_horizon_raise`
  (raiseOf(100, 4) == 1; raiseOf(900, 4) == 4; raiseOf(500, 4) between; raiseOf(2000, 1) == 1),
  `real_horizon_landmark` (geffen, glast_01, prontera yes; gef_fild07 no).
- [ ] RED (`./uagfx_tests real_horizon` fails to link), implement, GREEN, whole suite, commit.

### Task 2: core/real_horizon_mesh - far triangles from a map

**Files:** Create `src/core/real_horizon_mesh.{hpp,cpp}`; Test `tests/test_real_horizon_mesh.cpp`

**Interfaces (namespace `uagfx::realhz`):**
- `struct FarVertex { float pos[3]; float albedo[3]; float normal[3]; float shadow; };` - world units, y down; albedo
  linear.
- `struct FarMesh { std::vector<FarVertex> v; std::vector<uint32_t> i; };`
- `using AverageOf = std::function<bool(const std::string& texture, float rgb[3])>;`
- `FarMesh groundOf(const gnd::Ground& g, const AverageOf& avg);` - one quad a cell with a top surface (void skipped,
  no walls); albedo its texture's average; shadow its lightmap's mean brightness; normal from the corners.
- `bool keepModel(float height, float width, bool town, size_t& smallSeen);` - town: all; else big or every 8th.
- `FarMesh fromMesh(const terrain::Mesh& m, const std::vector<std::string>& textures, const AverageOf& avg);` - the
  placed models (own_models::place's) as far triangles, flat albedo by batch.
- `FarMesh waterOf(const gnd::Ground& g, float level);` - runs of cells under `level` along each row.
- `float medianHeight(const FarMesh& ground);` `void place(FarMesh& m, float dx, float dz, float lift);`
  `void raise(FarMesh& m, float med, float eyeX, float eyeZ, float k);` - by raiseOf of each vertex's distance.
- `float liftOf(const FarMesh& ground, const FarMesh& ours, bool sea, float ourWater, float theirWater);` - the sea
  rule (more than a third under its water: by the water, else by the medians).
- [ ] Tests: `real_horizon_mesh_ground` (a 4×4 flat ground, one void cell → 15 quads, 30 triangles, normals (0,-1,0)),
  `real_horizon_mesh_keep` (town keeps a 10-unit model; a field keeps a 120-unit one, every 8th 10-unit one),
  `real_horizon_mesh_water` (a row of 3 wet cells between dry ones → one quad), `real_horizon_mesh_raise` (a vertex
  100 cells away unchanged, 1000 cells away ×4 over the median), `real_horizon_mesh_sea` (half under water → by water).
- [ ] RED, implement, GREEN, suite, commit.

### Task 3: core/real_horizon_raster - the strip on the CPU

**Files:** Create `src/core/real_horizon_raster.{hpp,cpp}`; Test `tests/test_real_horizon_raster.cpp`

**Interfaces (namespace `uagfx::realhz`):**
- `struct Strip { int w = 0, h = 0; std::vector<uint8_t> land, light; std::vector<float> depth; };`
- `void begin(Strip& s, int w, int h);`
- `void draw(Strip& s, const FarMesh& m, float eyeY, float haze, int threads);` - vertices to (u, row) by
  horizon::uOf and rowOfRise (rise = (eyeY − y) / |d|); a triangle with |Δu| > 0.5 split at the seam; depth = the
  horizontal distance, nearer wins; land = albedo (linear, as skyPanorama reads it) and coverage; light = normal
  x, z, shadow, haze 1 − exp(−dist × haze); bands of rows by `threads`.
- [ ] Tests: `real_horizon_raster_rows` (a far wall at rise 0.1 fills the row rowOfRise(0.1)),
  `real_horizon_raster_seam`
  (a quad across u 0.98..0.02 fills both ends, not u 0.5), `real_horizon_raster_depth` (the nearer of two overlapping
  quads), `real_horizon_raster_threads` (1 and 4 threads give the same bytes), `real_horizon_raster_premultiplied`
  (a covered texel's alpha 255, an empty one 0 in both layers).
- [ ] RED, implement, GREEN, suite, commit.

### Task 4: core/real_horizon_cache - the strip kept on disk

**Files:** Create `src/core/real_horizon_cache.{hpp,cpp}`; Test `tests/test_real_horizon_cache.cpp`

- `std::string cacheKey(int version, float k, uint64_t sheetHash, const std::vector<std::string>& neighbourStamps,
  int w, int h);` `std::string encode(const std::string& key, const Strip& s);` (header + both layers deflated)
  `bool decode(const std::string& bytes, const std::string& key, Strip& out);`
- [ ] Tests: `real_horizon_cache_round_trip`, `real_horizon_cache_key_misses` (another K, version or stamp → false).
- [ ] RED, implement, GREEN, suite, commit.

### Task 5: render64 - the bake in MapWorld's thread

**Files:** Create `src/win/gpu/archive_set.{hpp,cpp}` (DATA.INI's archives: open lazily, read an entry - MapWorld's
local list moved here); Modify `src/win/gpu/map_world.{hpp,cpp}` (after the map's read: the horizon's bake;
`const RealHorizon* realHorizon()` published with a serial).

- The sheet from the reference folder (layout::kReferenceWorld; worldmap::parse); neighbours; for each: its files
  through ArchiveSet (missing → skipped), textures' averages once a name (pack_source decodeBmp), models parsed once a
  file, groundOf + fromMesh(own_models::place) + waterOf, liftOf, place, raise (landmarks), draw into the strip, freed.
- The cache under `uaro-graphics\cache\horizon\<map>.hz` (key: version, K, sheet hash, neighbours' names + sizes).
- Off the sheet (or no sheet): today's procedural strip by the CPU twin (horizon_terrain: march, normalAt, shadowAt,
  hazeOf per texel) into the same Strip.
- Stops when a new map is asked (between neighbours). Logs: `horizon: <map> - N neighbours, read X ms, built Y ms,
  drawn Z ms, cached` / `from the cache (X ms)` / `the <region> climate on the CPU (X ms)`.
- [ ] Build win64 (warnings fatal); commit.

### Task 6: the renderers - upload instead of the shader

**Files:** Modify `src/win/gpu/horizon.cpp`, `src/win/gpu/impl.hpp`, `src/win/gpu/pipeline.cpp` (D3D12),
`src/win/gpu/renderer11.cpp` (+ its header), `src/win/gpu/shaders.cpp` (horizon_bake_ps removed; skyPanorama kept).

- The two textures created as copy targets of the strip's size; the published strip uploaded once per serial (both
  layers); `horizonShown` once uploaded; fade over 0.5 s; dropped with the device as today.
- [ ] Build win32 + win64, `tools/allshaders.sh` (dxc -HV 2018) clean, host suite; commit.

### Task 7: the setting [view3d] far_landmarks

**Files:** Modify `src/core/settings/schema.cpp`, `src/core/settings/strings.cpp` (+ hpp), `src/core/config.{hpp,cpp}`,
`src/core/live_config.cpp`, `src/core/settings/catalogue*.cpp`; Test `tests/test_settings*.cpp`.

- Choice off, 2, 3, 4 (tokens "0" "2" "3" "4"), default "4"; on «Гра» in the 3D view's group by «Небо й обрій»
  ([view3d] panorama); applies at once (the bake's key has K → baked anew); the label and hint in uk/en/ru.
- [ ] Tests (the existing settings tests list it; parse and tokenOf round trip; default 4) RED → GREEN; commit.

### Task 8: ship the beta

- [ ] core/checks_now: an entry for the 3D view's real horizon (where to stand: the gef_fild07 bridge, prt_fild09,
  gef_fild07's west), uk/en/ru; notes `/root/uagfx-tools/work/notes/<V>.{uk,en,ru}.md`;
  `bash /root/uagfx-tools/work/gship.sh <V> "..."`; memory project-real-horizon updated.
- [ ] Windows (MCP, when the tunnels are up): the bake's log times on the laptop (≤ 2 s), perf p99 meanwhile, a cache
  hit, a screenshot at each stand.
