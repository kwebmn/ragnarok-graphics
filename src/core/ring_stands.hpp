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
//   the ground its end reaches, the water - all at once in balance, so a bridge goes evenly from bank to bank. Its
//   middle never into the ground under it, its foot never out of the water it stood in.
// The world sheet's 180 rings, 442658 models drawn: sunk over 10 against the ground they stand on 481 -> 75, under
// half of what their makers show over ground and water 403 -> 220 (180 of them on a shore the ring's water covers); of
// 431902 touching pairs, one of the two over its ground, over 12 apart 6584 -> 3605. 4 ms a ring.
// 3.0.27-beta.56 (TestHD 23.12: Umbala's walk by um_fild03 in steps of 70 and 50 between two trees; Geffen's wall by
// gef_fild07 in steps where its corner rose by 25-70; ledges by Veins standing out of the slope, a side 80 in the
// air): each moved as a whole, so pieces end to end on a slope came apart. Now what goes on from piece to piece leans
// with the slope (a shear: upright edges stay upright, level ones fall by it): slabs, decks, rails, stairs, walls and
// fences, by their shape or their files' names, never higher than about twice their length - where another of the same
// kind touches them by an end. All else stays upright: houses and the passages between them, towers, trees, lamps, a
// gate or a ruin's wall alone. On the ground they reach the nearest to it; in the air so that their joints close, two
// in line held from folding past kLean (an arch's halves), no end turned up past its last pillar. What lies on a boat
// goes with the boat, a chimney with its house, the flowers on a bridge with that. The same 180 rings, plants left
// out: of the touching pairs over 12 apart 447 -> 155; walls, fences and slabs a corner of which stands over 6 above
// its ground 779 -> 368, over 6 in it 718 -> 390. 10 ms a ring, 45 at the most.

constexpr float kOn = 6.0f;       // the makers' ground no further from a model's bottom: it stands on it
constexpr float kFootUp = 10.0f;  // of a model this near its bottom: its foot
constexpr float kAir = 6.0f;      // raised with its ground's mean - no side of it further over its own by that
constexpr float kLean = 1.2f;     // it leans, two in line fold by no more: down over along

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

// how far down (+y; the lift not counted) one goes at its place, and its lean (rsw::Model::lean)
struct Change {
    float down = std::numeric_limits<float>::quiet_NaN();
    float lean[2] = {0.0f, 0.0f};
    float at(const rsw::Model& mo, float x, float z) const {  // over x, z
        return down + lean[0] * (x - mo.pos[0]) + lean[1] * (z - mo.pos[2]);
    }
};

// where each of its models goes with the ring's ground as it lies now: `models` as its .rsw places them (before any
// ease), `files` theirs. Its down NaN: no file, or its middle not on the neighbour's own cells. `given`: those set
// already (a bridge's spans going on from ours at its height), NaN the others
std::vector<Change> changesOf(const nearring::Merged& m, const Place& p, const std::vector<rsw::Model>& models,
                              const std::vector<const rsm::Model*>& files, const std::vector<float>& given = {});

}  // namespace uagfx::ringstands
