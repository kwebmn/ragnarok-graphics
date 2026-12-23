// 3.0.27-beta.43 (the live check of .42 on TestHD 22.12: across the river by Payon's bridge a black strip and a dry
// pebble bed): the waters of the near ring as one, worked out on the merged grid after its ground is eased. Before -
// each neighbour's by its own file: two neighbours' given each the other's level at their seam, the water on the cells
// wet in the file alone though the easing had laid the ground beside them under it, the slope to ours begun at the
// piece's rectangle (under ours, placed by the portals) and not at our edge. The census of the 74 rings, edges where a
// water hangs over ground lower than its end or two of them meet in a step: 7 thousand, their heights 112 thousand
// units in all; so: 4 edges, 35 units
#pragma once
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/near_ring.hpp"
#include "core/terrain.hpp"

namespace uagfx::ringwater {

struct Level {
    float y = 0.0f;  // lifted, up is -y; NaN: no water
    float waves = 0.0f;
};

// The merged grid's cells under their owner's water as the maps have them (nearring::merge's, before any easing; ours
// by the healed ground): a cell with a top, a corner under its level less the waves' height (terrain::water's rule).
// pieces: by their order
std::vector<uint8_t> wetCells(const nearring::Merged& m, const std::vector<Level>& pieces, const Level& ours);

struct Waters {
    std::vector<float> surface;  // over each merged cell's corners, 4 a cell, lifted; NaN: no water there
    size_t flooded = 0;          // cells dry in their map under a water let in over a seam
    size_t dried = 0;            // cells wet in their map raised over it by the easing
    size_t fallen = 0;           // cells of the pools fallen down a chasm's side, none now
};

// The surface over the eased ground (m), `wet` of it before (wetCells). Ours flat at its level on its wet cells. The
// neighbours from the highest water down: at its seam points with a water there already - ours, or a neighbour's
// higher - that one's surface (the higher keeps its own), at its wet cells' seam points with ground lower than its
// level and no water on it that ground (no water hanging over it); the change from its level carried into its own
// ground, none nearring::kBorderMost off (nearring::carry, smoothstep). Its water then on its wet cells still under the
// surface and, from them and from the seams it is let in over, on its cells under it step by step through edges under
// it - none on a hollow no water reaches. A gap filled across (Merged::filled) its nearest piece's
Waters over(const nearring::Merged& m, const std::vector<uint8_t>& wet, const std::vector<Level>& pieces,
            const Level& ours);
constexpr float kFloodLeast = 0.25f;  // ground this far under the surface at the least let in to
// 3.0.27-beta.52 (F103; hu_fild01's north on TestHD 22.12: a tilted plate of water in the air over the chasm's end - a
// pool of hu_fild02's, 7 deep by its edge, our chasm's floor 81 under it): a piece of a neighbour's water that meets no
// other, more than half of its cells let down with their ground further than kFallen from their level and a cell of it
// steeper than kSteepest (its corners apart along a side) lies on a chasm's side as no water does: none
constexpr float kFallen = 16.0f, kSteepest = 3.0f;

// 3.0.27-beta.58 (F119): that surface over a corner of a merged cell (k: its first, its next along x, along y, across),
// NaN none; `of`: whose the cell is (Merged::owner), -2 off the grid
float surfaceAt(const nearring::Merged& m, const std::vector<float>& surface, int x, int y, int k, int& of);

// The neighbours' water laid (none of ours): a quad a cell at its corners' surface, level ones joined into rectangles
// - nearring::kWaterRun cells a side at the most, within blocks at its multiples in our cells -, those touching our map
// a quad a cell (a corner at every cell's on our outline: the renderer waves them as the game waves its own there);
// in our places (the middle at 0), the picture every four cells going on from our water's
terrain::Mesh meshOf(const nearring::Merged& m, const gnd::Ground& ours, const std::vector<float>& surface);

}  // namespace uagfx::ringwater
