#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/near_ring.hpp"
#include "core/ring_slopes.hpp"

namespace uagfx::ringblack {

// 3.0.27-beta.61 (TestHD 24.12, gef_fild04 339,340 looking east: soot on a hillside between mjolnir_02 and
// mjolnir_06): the makers paint the bottom of a gorge black by its surfaces' colours - the dark of its depth. In the
// ring that bottom lies in the light where the outer side of the gorge, by its map's end, gave way to the map beside
// it, or where the seams' eases raised it: 5537 such cells on 25 of the sheet's maps, 89 thousand pixels in 196 of
// the 1440 looks from inside its 180 rings.
// A neighbour's black, or a dim one by its map's edge, with its fade into the light, is kept as far as the gorge is
// one still: how deep a cell lies between two sides over against each other now, against how deep on its own map; a
// side counts less the farther it is, the hill across a valley is none (65446 cells on 107 rings lighter). Black that
// ends in the full light at once, by no fade, is no depth's but a cave's mouth, and stays: the mines by einbech, the
// tunnels the rails run into on ein_fild04, ein_fild06 and ein_fild07.
// Its makers' pits (Merged::pit, in the black picture) stay as the game has them but for what the eases raised out of
// one beside lit ground (hu_fild02's west: a black wedge over the meadow by hu_fild01's chasm; 1310 cells on 14): the
// picture our ground goes on in there already (nearring::lightMouths), or that of the most lit ground beside it - the
// ground round it goes on over it from there as over a gap (core/gap_pictures); a narrow strip of it amid the pit's
// black stays black.
// The dim they laid along the ends of a map, eight cells wide and more where its world went on no farther, is a dark
// band in the ring beside the lit land of the next map (um_fild04 359,40 looking south-east: a dark green slope,
// um_fild03's north end; gef_fild02's west from prt_fild04; prt_fild09's north and west). An end darker by its colour
// than the land in from it, over ten cells of its length and more, has that land's light: 73 ends of 35 maps, 44203
// cells on 80 rings. A shorter one is a shade on the land, one lower than that land a hollow's. (A whole line of a
// map's edge as dark is its makers' border: outskirts::makersBorderOf, nearring::healFiller.)
// A plain painted black (ra_fild02's), ours, and what lies under water stay as they are.
struct Piece {                                    // a neighbour, as merge had it (Merged::owner its index)
    const ringslopes::Heights* makers = nullptr;  // its corners before the first ease (null: its black left as is)
    const std::vector<uint8_t>* kinds = nullptr;  // its cells' (kindsOf)
    int width = 0, height = 0;                    // its cells
    int x0 = 0, y0 = 0;                           // where its first cell lies in the merged grid
    float lift = 0.0f;                            // how much lower (+) the ring has its ground than its file
};
// what a way across a map comes to: ground, dark; no ground or the makers' filler's picture; their pit; lit ground
enum Kind : uint8_t { kGround = 0, kNothing = 1, kPit = 2, kLit = 3 };
std::vector<uint8_t> kindsOf(const gnd::Ground& g, const std::vector<uint8_t>& pits);

constexpr int kNearSide = 16, kFarSide = 48;  // a gorge's side so many cells off counts whole, so many not at all
constexpr int kReach = 32;         // cells off at most the makers' nothing a gorge ends by, the walls of their pit
constexpr float kDeep = 30.0f;     // so deep, and more: as black as its makers painted it
constexpr float kGorge = 15.0f;    // so deep on its own map at least: a gorge's black, else goes with that round it
constexpr int kNearLit = 8, kFarLit = 24;  // a raised pit's cells from lit ground: lit so near, black again so far

struct Told {
    size_t lightened = 0;  // cells of the black and its fade given a lighter colour
    size_t raised = 0;     // of the pits, given a picture
    size_t ends = 0;       // of the dim along the ends of their maps, lit as the land in from them
};
// the merged ground's, all its heights laid; surface: its corners' waters (ringwater::Waters', 4 a cell, NaN none)
Told lighten(nearring::Merged& m, const std::vector<Piece>& pieces, const std::vector<float>& surface = {});

}  // namespace uagfx::ringblack
