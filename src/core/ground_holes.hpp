// 3.0.27-beta.66 (F160, moc_fild07 GAT 326,56 looking south: the sky through the ground at the foot of the towers of
// Morocc's wall): the makers laid no ground under a tower, a house, a flower bed, and it covers fewer cells than they
// left, or lets one look in under it. Such a hole inside a map is given the ground they would have laid there
// (core/as_laid); its heights and its light are drawn over it as a membrane from those round it, so that no shadow's
// edge beside it is drawn again in each cell. The game's own look keeps its dark by a hole (groundcolours::gameCells).
// And in the near ring what stands on a hole of a neighbour's was left out, as over nothing: Morocc's corner towers
// from moc_ruins, moc_fild06, 10 and 19, a part of Geffen's houses, a tower of Rachel's
#pragma once
#include <cstddef>
#include <vector>

#include "core/gnd.hpp"
#include "core/ground_colours.hpp"

namespace uagfx::groundholes {

constexpr int kMost = 64;      // cells: past them an abyss
constexpr float kStep = 8.0f;  // the heights round it, the least to the most: past it a ledge

// Those of `g`, a map's ground just read: with ground on all sides, in a picture of its own and not in the makers'
// black, and no wall drawn down into it (a pit's); none on a map hung in the sky (nearring::hungGround), its islands'
// rims are. Of the ring's 180 maps' 84 pieces inside a map 34, 235 cells on ten maps. How many cells; was (added to):
// they, with nothing of the game's there
size_t mend(gnd::Ground& g, std::vector<groundcolours::GameCell>* was = nullptr);

}  // namespace uagfx::groundholes
