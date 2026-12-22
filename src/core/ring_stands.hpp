#pragma once
#include <limits>
#include <vector>

#include "core/near_ring.hpp"
#include "core/ring_slopes.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"

namespace uagfx::ringstands {

// 3.0.27-beta.55 (TestHD 23.12, ve_fild07 looking at Veins: a corner of a roof out of the slope; Geffen's town wall
// sunk to its battlements from the eight fields round it; bridges, piers and mine rails in steps): where the
// neighbours' models go when the seams' easing moves their ground. Each went with the ground under its middle, its
// cell's four corners' mean. A wall stands at a step's foot, its middle on the step's upper cell: Geffen's on the
// town's floor at 0, the land behind it 40 higher - that land laid down to the field by 35, the wall with it, the
// floor and the houses as they were; a bridge's piece by what the gorge's bottom under it did. Here
// - what stands on the ground at its middle goes with that very place, one dug in there (the makers' ground over its
//   foot) never lower than with the ground it stands on;
// - what hangs, and what comes out of the water, goes with what holds it: what is under it, what touches it by a side,
//   the ground its end reaches, the water - all at once in balance, so a bridge goes evenly from bank to bank. Never
//   into the ground under it, never with its foot out of the water it stood in.
// The world sheet's 180 rings, 442658 models drawn: sunk over 10 against the ground they stand on 481 -> 75, under
// half of what their makers show over ground and water 403 -> 220 (180 of them on a shore the ring's water covers); of
// 431902 touching pairs, one of the two over its ground, over 12 apart 6584 -> 3605. 4 ms a ring.

constexpr float kOn = 6.0f;       // the makers' ground no further from a model's bottom: it stands on it
constexpr float kFootUp = 10.0f;  // of a model this near its bottom: its foot
constexpr float kAir = 6.0f;      // raised with its ground's mean - no side of it further over its own by that

struct Place {                                    // a neighbour, as merge had it
    const ringslopes::Heights* makers = nullptr;  // its corners before the first ease
    int width = 0, height = 0;                    // its cells
    float zoom = 10.0f;
    int x0 = 0, y0 = 0;                           // where its first cell lies in the merged grid
    int index = 0;                                // Merged::owner of its cells
    float lift = 0;
    float water = std::numeric_limits<float>::quiet_NaN();  // its own water's level, not lifted; NaN: none
    const std::vector<float>* surface = nullptr;            // ringwater::Waters::surface: the ring's waters
};

// how far down (+y; the lift not counted) each of its models goes with the ring's ground as it lies now: `models` as
// its .rsw places them (before any ease), `files` theirs. NaN: no file, or its middle not on the neighbour's own
// cells. `given`: those set already (a bridge's spans going on from ours at its height), NaN the others
std::vector<float> changesOf(const nearring::Merged& m, const Place& p, const std::vector<rsw::Model>& models,
                             const std::vector<const rsm::Model*>& files, const std::vector<float>& given = {});

}  // namespace uagfx::ringstands
