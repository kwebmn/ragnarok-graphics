// 3.0.27-beta.29 (near_ring's easeBetween; 3.0.27-beta.43: its own unit - the ring's waters are carried by it too,
// core/ring_water): a change given at some points of a grid carried over the points round them
#pragma once
#include <cstdint>
#include <vector>

namespace uagfx::nearring {

struct Carried {
    std::vector<float> change;     // each point's (NaN: none within reach)
    std::vector<float> distance;   // to the nearest point given over `mine`'s points (chamfer 1 and 1.414)
    std::vector<int32_t> nearest;  // that point (-1: none reached)
};

// given: w x h, the change at the points it is known at (NaN: elsewhere); mine: the points it goes over; cells: the
// reach. A point's: the given ones' within the reach, each weighed by its nearness (1 - d^2 / reach^2)^2 / (d^2 + 0.5)
// - a given one its own; where those round it all change alike (within a quarter), the nearest one's
Carried carry(const std::vector<float>& given, const std::vector<uint8_t>& mine, int w, int h, int cells);

}  // namespace uagfx::nearring
