#pragma once
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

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
// 3.0.27-beta.53 (F104): under the ground's cells a row whose first texel is the land's header (its cells across and
// down, the land's cell the ground's cell 0 begins at), then the land's own cells (addLand)
struct Map {
    int width = 0, height = 0;             // cells, kMargin of no ground round the ground's own
    float originX = 0.0f, originY = 0.0f;  // the cell the world's x 0, z 0 lies at (cells, from cell 0's first corner)
    float side = 10.0f;                    // a cell's, the world's units
    int landWidth = 0, landHeight = 0;     // the land's cells, kLandCell of the ground's a side; 0: none
    float landX = 0.0f, landY = 0.0f;      // the land's cell the ground's cell 0's first corner lies at
    int ownWidth = 0, ownHeight = 0;       // our own map's cells round the world's 0 (addWaters); 0: no waters told
    int stride = 0, rows = 0;              // the card's texture: texels a row (the wider of the two), rows
    std::vector<float> texels;             // stride x rows x 4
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
// 3.0.27-beta.53 (F104, TestHD 22.12, hu_fild01's north on .52: the snow on the slopes past the map's edge in hard
// rectangular steps): the land past the ground (outskirts::build's mesh, laid from the first corner of our own map,
// `width` x `height` cells round the world's 0) into the map - at each of its cells' corners the height it is drawn at
// and the hold of its corners' smooth normals; the ground's own where that is drawn there, and along the ground's edge
// one hold for both. Its curtains and its soft layers none of it
constexpr int kLandCell = 2;
void addLand(Map& m, const terrain::Mesh& land, int width, int height);
// 3.0.27-beta.58 (F125; the census of the 180 maps with neighbours: 2.1 million cells of their dry land lower than
// our water bare in the winter - near half of all that is seen round Einbroch and Rachel -, 0.7 million of the beds
// under their higher waters white through them, Geffen 80 thousand): the snow stops at the water that lies at a
// place, not at our map's all over. The waters past our own map (`width` x `height` cells) as they are drawn -
// `water`'s chunks from `firstChunk`, the sea's `frame` (outskirts::seaFrame's triangles) - into a map with its land:
// under the land's cells two of them a texel across and down, each the line of the highest water at its middle (a
// corner of its four of the ground's: a water on any of them has it), kNoWater where none lies. No level is carried
// past a shore: the ground beyond the cells its water lies on is over the soft unit nearly everywhere (carried on
// over it more cells are wrong, more hard edges, not fewer). The land's cells with water given
constexpr float kNoWater = 1e9f;  // the line where none lies: far below (water::snowWaterLine's)
size_t addWaters(Map& m, const terrain::Mesh& water, size_t firstChunk, const std::vector<float>& frame, int width,
                 int height);
// The height the snow stops at at the world's x, z as the shader takes it (snowLine; the snow over it
// water::snowOverWater): on our own map, and while no waters are told, `ours` - our water's one line, as it was; past
// it that of the land's cell there, eased to those beside it with water (a water let down from one map's level to
// another's - Prontera's sea to Izlude's: by one level a cell the snow lay in steps along the shore), kNoWater on a
// cell with none
float lineAt(const Map& m, float x, float z, float ours);
// what the shader reads at the world's x, z (a cell's corners blended as ground_life_ps does): the ground's height,
// its hold, how much of a pit it is, how far its corners' heights lie apart; with no ground there the land's
// (3.0.27-beta.53), the pit how near one is; none of either: `ground` false and the pit alone; false: off both grids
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
