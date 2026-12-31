#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/near_ring.hpp"
#include "core/parallel.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"

namespace uagfx::ringslopes {

// 3.0.27-beta.54 (TestHD 22.12, Geffen's west gate in winter: a bare bright green wall 55 high, hard teeth of snow at
// its end - where gef_fild04's makers have a flat plateau): the walls the ring's own easing made. near_ring's eases
// carry a seam's height over 16-24 cells of a border from the NEAREST place of the seam: where that jumps, or where a
// strip a few cells wide lies between two maps, a cell or two take the whole of it - the census of the world sheet's
// 180 rings: 39858 cells steeper than 20 a cell whose makers had them flat (7286 over 40), on 167 of them. And houses
// by the seams on ground turned under them (a side of the ground's change under a foot more than 20 over the other's:
// 548 on 89 rings) - a side in the air, a side in the ground. Here, once the seams are stitched: a cell as steep by
// our doing given its makers' slope back, the change it took spread over the ground kReach cells round it as a sheet
// held at its rim; the ground under a house of a neighbour's moved as one. 39858 -> 6499 (894 over 40: by our own
// cliffs, chasms, the held), the houses 548 -> 121.

// a ground's corners, as its makers left them (taken before the first ease)
using Heights = std::vector<std::array<float, 4>>;
Heights heightsOf(const gnd::Ground& g);

struct Piece {                      // a neighbour, as merge had it (Merged::owner its index)
    const Heights* makers = nullptr;
    int width = 0, height = 0;      // its cells
    int x0 = 0, y0 = 0;             // where its first cell lies in the merged grid
    float level = std::nanf("");    // its water, lifted (NaN: none known): a corner stays on its side of it
    bool held = false;              // left as it lies: placed by its bridge, hung in the sky
    const std::vector<uint8_t>* houses = nullptr;  // its cells under a house of its (houseCells): moved as one
};

constexpr float kSteep = 12.0f;  // a cell as steep ours, with kMade of it more than its makers'
constexpr float kMade = 8.0f;
constexpr int kReach = 16;       // cells round one the change goes over

struct Told {
    size_t steep = 0;    // cells steep by our doing
    size_t turned = 0;   // cells of the houses' the change turned
    size_t corners = 0;  // corners moved
};
// the merged ring's, after nearring::stitch: ours, the lids, the held, the pits and the filled gaps' water stay.
// moved: each merged cell's change (its corners' mean, down +y) added to it - the models there go with their ground
// run: with helpers the ground's separate lots by them, to the same heights
Told spread(nearring::Merged& m, const std::vector<Piece>& pieces, std::vector<float>* moved = nullptr,
            const parallel::For& run = {});

// a model that stands on a wide foot, as a house does: what of it lies within kFootUp of its bottom kFootWide wide at
// least both ways, kHouseTall high - a tree's foot is its trunk, a bush is low. box: that foot as the map places it
// (x0, z0, x1, z1: the .rsw's places)
constexpr float kFootUp = 10.0f, kFootWide = 40.0f, kHouseTall = 30.0f;
bool houseFoot(const rsw::Model& at, const rsm::Model& file, float box[4]);
// the cells under it, 1 each in `cells` (g's own; made as large as it when empty)
void houseCells(const gnd::Ground& g, const float box[4], std::vector<uint8_t>& cells);

}  // namespace uagfx::ringslopes
