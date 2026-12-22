#pragma once
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"

namespace uagfx::snowhold {

// 3.0.27-beta.51 (F87; TestHD 22.12 on .49 and .50: the winter's snow on the cliffs of El Mes, Thanatos' mountain and
// Mjolnir's river in hard-edged triangles, thin dark lines along every crest, a hatch over the far slopes): how much
// snow the ground holds - by its own slope from its cells, not by the picture's depth a pixel to each side, which knows
// one facet at a time. A corner's hold is the upward part of the mean normal of the ground round it (its up to four
// cells whose corner there stands at the same height: a cliff's foot and its top each their own), eased over the cell
// between its corners: a slope's facets, steep and gentle by turns, hold one smooth amount.
// For the card (ground_life_ps), a texel (four floats) a cell, row by row from y 0: its corners as gnd::Cell's (0 (x,
// y), 1 (x + 1, y), 2 (x, y + 1), 3 (x + 1, y + 1)) - each floor(height * kSteps + 0.5) * 256 + a byte, exact in a
// float. The byte: the hold in 127ths, + 128 at a makers' own pit's ground and at a cell they painted black by its
// surface's colour (outskirts::blackCell) - snow there only where they are lit; in a cell with no ground of its own
// (kNoGround: the land past the edges is drawn there) how near such a pit is, 127ths - the land past a chasm's way
// out begins in its black
struct Map {
    int width = 0, height = 0;             // cells, kMargin of no ground round the ground's own
    float originX = 0.0f, originY = 0.0f;  // the cell the world's x 0, z 0 lies at (cells, from cell 0's first corner)
    float side = 10.0f;                    // a cell's, the world's units
    std::vector<float> texels;             // width x height x 4
    bool empty() const { return texels.empty(); }
};
constexpr float kSteps = 8.0f;        // a height's steps a unit
constexpr float kNoGround = 8000.0f;  // the height of a cell with no ground of its own (up is -y: far below)
constexpr int kMargin = 16;           // outskirts::kPitFade: the land's black past a chasm's way out as far
float pack(float height, int low);    // low: the byte
struct Corner {
    float height = 0.0f;
    int low = 0;
};
Corner unpack(float texel);
// The hold of ground `g` as it is drawn: `pits` - 1 or more a cell of the makers' own pits (outskirts::pitsOf,
// nearring::Merged::pit); another size or empty: none. originX, originY: the cell of g the world's x 0, z 0 lies at
Map of(const gnd::Ground& g, const std::vector<uint8_t>& pits, float originX, float originY);
// what the shader reads at the world's x, z (a cell's corners blended as ground_life_ps does): the ground's height,
// its hold, how much of a pit it is, how far its corners' heights lie apart; with no ground there `ground` false and
// the pit alone; false: off the grid
struct Place {
    bool ground = false;
    float height = 0.0f, hold = 0.0f, pit = 0.0f, range = 0.0f;
};
bool at(const Map& m, float x, float z, Place& out);
// 3.0.27-beta.52 (F100; TestHD 22.12 at El Mes on .51: the neighbours' cliffs still in hard-edged triangles of snow -
// season_roofs whitens the steeper slopes of what stands well over the ground, and the ground there was our edge's
// nearest cell's: every neighbour's cliff over its level a roof, white facet by facet): how a point at the height y
// (up is -y, the far bend taken back) stands to the ground under it. byCells: the ground by our map's own .gat cells -
// `inside` false: past them, the nearest one's on their edge; drawn: the ground as it is drawn there (at), null or
// none told: not known. A roof stands over both inside (a bridge's deck is its .gat's ground, a lid over the makers'
// filler the drawn one's), what lies on the ground lies on the cells' (a path on the bridge, not on the bed under it);
// past them by the drawn ground alone. Where none is known there nothing is a roof, and what lies on the ground (the
// wind's ripples) goes on by our edge's level
struct Stand {
    float over = 0.0f;  // how far over the ground: a roof's, a crown's snow by it (roofShare)
    float off = 0.0f;   // how far from it, over or under
};
Stand standOf(float y, float byCells, bool inside, const Place* drawn);
float roofShare(float over);  // how much of a roof what stands so far over the ground is: 0 to 10 units, 1 from 18

}  // namespace uagfx::snowhold
