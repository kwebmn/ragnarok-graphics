// 3.0.27-beta.53 (F108; the census of the sheet's 180 rings: of the 86166 dry cells along our map's seams with its
// neighbours 45885 over 12 of colour apart from the cell across, of the 109260 along two neighbours' 56802 - the grass
// south of Prontera ends at the desert's sand in one straight line; 11123 and 21132 with the rim, their own cliffs'
// light and painted shadows): each map's makers painted it up to its own edge alone. The pictures of the cells by a
// seam go on a few cells over the other map's ground, mirrored over the seam, dying out (core/land_rim) - ours over the
// neighbours' (our own map drawn as the game has it), the first of two neighbours' over the next's, both into a gap
// filled between them. In the light of the ground they lie on: it goes over the seams already (core/ring_light,
// core/ring_colour)
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/near_ring.hpp"

namespace uagfx::seamrim {

struct Options {
    const std::vector<uint8_t>* ourTaken = nullptr;  // our cells the land past the edge takes (fillerCellsOf; 0 none)
    // the waters over the merged cells' corners, 4 a cell, NaN none (core/ring_water): nothing from under one or over
    // it
    const std::vector<float>* surface = nullptr;
    std::function<uint32_t(int x, int y, int corner)> colour;  // a corner's light as the ring has it; null: white
};
constexpr float kStepMost = 4.0f;  // the two grounds this far apart in height at the seam at the most: past it a wall
constexpr int kSquare = 32;        // cells: a chunk's

// What is laid over `ring`'s cells (m's ground as the ring draws it, in its places: before nearring::moveToOurs) -
// batches of terrain::kRim alone, each quad on its cell's own two triangles
terrain::Mesh over(const nearring::Merged& m, const gnd::Ground& ring, const terrain::Atlas& atlas,
                   const Options& o = {});

}  // namespace uagfx::seamrim
