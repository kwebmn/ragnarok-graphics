#pragma once
// 3.0.24-beta.63 (R-NV4XPK, R-JKZHES - the owner 29.11 on Payon's south bridge: «мосты не сходятся. и таких много
// мест»): the near ring's neighbours placed as one world. The world sheet's tiles (core/world_map) are a picture's:
// a tile's size is not its map's (Payon 57 px high = 393 cells for its 360), so by their middles the maps stood up to
// 100 cells apart or over each other and their roads aside. The reference pack's warps (its routes) say where two
// maps meet: the edges touching, and along the edge the warp's cell on one beside its landing cell on the other.
// 3.0.27-beta.8 (the owner 16.12 «а»: «а эту таблицу можно использовать чтобы выровнять наш 3д режим, там же тоже эти
// стыки не всюду правильно сделаны?» - RO Classic+'s seam table of 266 joins: their offsets ours' portals' to the cell
// for 243, ours edges-touching 20-102 cells further, median 50): the landing rule - across the edge too the warp's
// landing on the warp itself, the two maps' painted borders past their portals over each other (ours drawn there).
// No Windows here.
#include <string>
#include <vector>

namespace uagfx::worldplace {

// a warp between two maps: from cell (x, y) of `from` to (tx, ty) of `to` (the game's cells, y to the north)
struct Link {
    std::string from;
    int x = 0, y = 0;
    std::string to;
    int tx = 0, ty = 0;
};
// the reference pack's routes ("routes": [[map, x, y, dest, dx, dy, kind, ...]]) that are warps ("w") between two maps
std::vector<Link> linksOf(const std::string& packJson);

struct Map {
    std::string map;
    int w = 0, h = 0;                    // its size, the game's cells
    float l = 0, t = 0, sw = 0, sh = 0;  // its tile on the world sheet (pixels, y down)
    float dx = 0, dz = 0;                // its middle from ours, cells (+x east, +z north): the sheet's in, placed out
    int via = 0;                         // 0 the sheet's, 1 an edge touching a placed map's, 2 a warp's cells
    bool keep = true;                    // false: it lies over ours or one placed before it (left out)
    // 3.0.27-beta.8: out - how far the landing rule moved it from where its edges touch (cells; 0 by Rule::Edges)
    float inX = 0, inZ = 0;
};

// 3.0.27-beta.8: Edges - a warp's maps' edges touching (3.0.24-beta.63); Landing - the warp's landing on the warp
enum class Rule { Edges, Landing };

constexpr int kExitReach = 48;     // a warp this near its map's edge leads across it
constexpr int kLandReach = 72;     // its landing this near the other map's facing edge
constexpr float kWarpAside = 200;  // a warp's place this far (cells, either way) from the sheet's: not that edge's
constexpr float kSheetSlack = 4;   // tiles this near (pixels) are side by side
constexpr float kMostOver = 0.2f;  // a map placed this much of it over ours or another: not there (a warp's skipped)

// `theirs` placed round `ours` (its middle at 0, 0): from ours outwards each one a warp leads to from ours or from one
// placed before it (via 2); then the others in their order touching the placed maps they lie beside on the sheet -
// ours first - on each axis (via 1); the sheet's offset on an axis where none lies beside (via 0 when on both). The
// world is not flat everywhere (south of prt_fild01 both Prontera and its guilds' map): a warp that would lay a map
// over ours or one placed is not taken, and a map left over one at the end is not kept.
// 3.0.27-beta.8: by Rule::Landing all as by Edges - which maps, by what, kept or not, all asked where the edges touch
// (a map's own painted border past its portal over ours is no map over ours) - then each moved by the warps it was
// placed by: across their edges in by its portal's and its landing's depths, and with the one it was placed from or
// touches on an axis (inX, inZ)
void place(const Map& ours, std::vector<Map>& theirs, const std::vector<Link>& links, Rule rule = Rule::Edges);
// 3.0.27-beta.8: the next ring (realhz's two steps) by the landing rule: each of `next` a warp leads to across an edge
// from one of `placed` kept (placed by place's Landing) or from one of `next` placed so before it - from it as place
// does (via 2, inX/inZ); one a warp would lay over ours, a kept one of `placed` or one of `next` placed before it
// (where the edges touch) not so placed; the others as they were (the sheet's, via 0)
void placeNext(const Map& ours, const std::vector<Map>& placed, std::vector<Map>& next, const std::vector<Link>& links);

}  // namespace uagfx::worldplace
