// 3.0.27-beta.46 (F49, TestHD 22.12, gef_fild10's west edge in the game's own view): the light painted on the near
// ring's ground - its cells' lightmaps - eased across the ring's seams. Each map's makers painted its trees' and
// cliffs' shadows on its own ground to its edge: along a seam they were cut off in a straight line, ours and theirs
// (the census of the 74 rings, neighbouring texels over 0.2 of the light apart: 23.5 % of them along our seams, 24.3 %
// along those between two neighbours, 4.7 % inside the maps; now 0.01 % on both); and the cells healed or filled
// between them were lit each by the one cell they took their surface from - a shadow's edge through that one drawn
// again in each (gef_fild01's west: a dark comb)
#pragma once
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

#include "core/land_light.hpp"
#include "core/near_ring.hpp"

namespace uagfx::ringlight {

constexpr int kReach = 8;   // cells a seam's light is eased over, whole at the seam
constexpr int kLent = 24;   // cells into a healed or filled patch the light of a neighbour's edge is carried

struct Eased {
    size_t cells = 0;      // the ring's cells whose light was changed
    size_t lent = 0;       // of them healed or filled ones
    size_t lightmaps = 0;  // the lightmaps made for them
    size_t ours = 0;       // ours' lightmaps with the makers' black taken off their outer texels by the ring
    // for the ground's light without ours' painted shadows ([view3d] shadows, sun_shadows::giveOwn): the lightmaps
    // whose brightness is another there - eased to ours lit where it is painted dark - rising, and that brightness
    std::vector<uint32_t> at;
    std::vector<std::array<uint8_t, 64>> sunless;
};

// 3.0.27-beta.62 (F150): the light of the land past the ring - of the ground beside it, by its cells under the waters
// (surface: theirs over the ring's cells, ringwater::Waters::surface; level: ours', NaN none) the mean of ours', as
// the land's beds are lit; no field: that mean all along
struct Land {
    const landlight::Field* field = nullptr;
    const std::vector<float>* surface = nullptr;
    float level = std::numeric_limits<float>::quiet_NaN();
};

// The merged grid's tops' light: a healed or filled cell's from the edges round its patch - a neighbour's first, else
// ours and the land's past the ring (Land) -; two neighbours' along their seam to the middle of theirs;
// the ring's outer edge to the land's; and all of it to ours along our edge. Each cell's change its seam's within
// `cells`, less the farther (smoothstep), never past the light it is eased to; at the seam itself texel by texel. Ours'
// drawn light stays as it is - the outer texels of its lightmaps by the ring alone, the makers' black at their map's
// edge, take the drawn ones' beside them; a cell changed gets a surface of its own and a lightmap after all the others.
// lit: ours' level with no shadow (sun_shadows::Sunless::lit) for `sunless`; -1: none wanted
Eased ease(nearring::Merged& m, int lit = -1, int cells = kReach, const Land& land = {});

// 3.0.27-beta.63 (F156; xmas looking north: a thin black line winding over the snow along the map's edge, the land
// going on past it - on 178 of the 180 ring maps, 28 581 cells): a ground's own ends - its edge, its makers' filler
// (`filler`: outskirts::fillerCellsOf's) -, by which they left a lightmap's outer texels black, as the drawn ones
// beside them. A cell of them gets another lightmap after the file's, one for those lit alike. For our own ground just
// read, whether a ring is merged with it or not; the cells changed
size_t mendEnds(gnd::Ground& g, const std::vector<uint8_t>& filler);

}  // namespace uagfx::ringlight
