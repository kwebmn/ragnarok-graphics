// 3.0.27-beta.64 (F157, seen from a place one can walk to: hu_fild03 GAT 379,280 looking east - the hillside to Hugel
// in pale green rectangles, brown and green meeting in one straight line): the ground filled between two maps
// (nearring::fillGaps; the census of the sheet's 180 rings: 32922 cells on 53 of them, up to 16 wide) wore the last
// cell of its nearer side over and over, row by row. Both maps' own ground goes on into it instead, as their makers
// would have laid it (Merged::past) - each whole by its own edge, so no seam there; in between the one passes softly
// into the other along a winding way. So over the cells raised out of a pit's black (core/ring_black)
#pragma once
#include <cstddef>
#include <cstdint>

#include "core/near_ring.hpp"

namespace uagfx::gappictures {

struct Told {
    size_t cells = 0;  // of Merged::filled, now nearring::kGapPainted
    size_t over = 0;   // Merged::over's (core/seam_rim draws them)
};
// after nearring::layPast (without it nothing is painted). The cells keep their light and heights; a pit's stay as they
// are, so do those no map's ground comes to. seed: how the ways between the maps wind
Told paint(nearring::Merged& m, uint32_t seed);

}  // namespace uagfx::gappictures
