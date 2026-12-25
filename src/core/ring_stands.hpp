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
    bool overOurs = false;  // those of its models over our cells go with our ground (overOurs() below)
};

// how far down (+y; the lift not counted) one goes at its place, and its lean (rsw::Model::lean)
struct Change {
    float down = std::numeric_limits<float>::quiet_NaN();
    float lean[2] = {0.0f, 0.0f};
    float at(const rsw::Model& mo, float x, float z) const {  // over x, z
        return down + lean[0] * (x - mo.pos[0]) + lean[1] * (z - mo.pos[2]);
    }
};

// 3.0.27-beta.59 (offline, the 180 rings with the heights of core/seam_lifts): a town laid by its portal reaches over
// our field's cells, where the field's makers painted its edge as they saw it. Its models there stayed where their feet
// were within 10 of our ground (nearring::sitsOnOurs) - with the town laid as high as its road asks, no more as its
// seam did, hardly any: from prt_fild08 Prontera without its gate and the wall by it (22 of 102 left, 81 in .58), from
// yuno_fild12 55 of alde_gld's 277 (137). Now by the ground there, how high a model stands on ours not asked: which of
// `models`, their middles over our cells, stay (1; `files` theirs, null for what has none)
// - the town's makers' ground and ours the same there: land on land, as far apart as under most of them (kSame), or
//   one water on the other;
// - and that no chance, where two slopes cross (Einbech's sheds and rails on ein_fild09's cliff): the same over a
//   square of kSameWide cells, the town's own beside them too - under one of those that touch one another at least: a
//   gate house stands at a moat with its walls, its towers on the lawn beside it.
// That at its middle's place where it stands there or floats; where only a part of its foot is on the ground, its
// middle over water or a hollow (Izlude's great tree on its bank, prt_fild06), on that part. What hangs goes with the
// nearest that holds it, from one that touches it to the next - a crown with its trunk, a deck with its posts -, held
// by none as its place says, but over the town's water. Those over our cells alone: what the town's own hold too, a
// bridge over its water went on over our meadow (alde_gld by yuno_fild01).
// With Place::overOurs changesOf then sets them on our ground.
constexpr float kSame = 10.0f;
constexpr int kSameWide = 7;
std::vector<uint8_t> overOurs(const nearring::Merged& m, const Place& p, const std::vector<rsw::Model>& models,
                              const std::vector<const rsm::Model*>& files);

// 3.0.27-beta.59 (offline, cmd_fild07 looking north-west: nine palms of cmd_fild04's in the open sea): a sea's map's
// land by its edge is laid on the sea's bed where another map's water lies past it (nearring::sinkBackdrop), and what
// stood on it stood on in the air over the sea or deep in it. Which of its `models` go with it (1): one by the half of
// its foot that is on the ground, what is set on it with it (a crown with its trunk), what else hangs as the most of
// the nearest that hold it, held by nothing by the place under its middle - but what floats, on its own water at
// `level` (NaN none). `made`: its corners before that, `laid` the cells laid down (sinkBackdrop's), both of width x
// height cells of `zoom`; `files`: theirs, null for what is not asked
std::vector<uint8_t> onLaid(const ringslopes::Heights& made, const std::vector<uint8_t>& laid, int width, int height,
                            float zoom, float level, const std::vector<rsw::Model>& models,
                            const std::vector<const rsm::Model*>& files);

// 3.0.27-beta.68 (moc_fild02 301,265 and prt_fild06 68,237, where players stand: vines hanging in the sky): a tree of
// the woods is a trunk, its leaves and its vines, each a model of its own and each left out by the cell under its own
// middle. Where the seam goes through one its trunk over our cells was gone and what grew past them hung in the air;
// another, its trunk past them, stood with half its leaves or bare. What grows on another goes with that: leaves,
// blossom, vines (by their files' names) that are off the ground as made - a vine of the woods though it reaches down
// to it -, with the nearest that holds them, from one that touches it to the next; of several as near one that stays
// holds it, the nearest of those. Bushes and grass hold nothing; leaves dug in a hillside bring none back, leaves come
// back by the trunk itself alone, vines by its leaves too. The world sheet's 180 rings: 301 left out with their trees,
// 719 back with theirs, 147 more not back - the ring's ground lies over them there.
struct Grown {
    std::vector<uint8_t> out;  // which are left out now
    std::vector<int32_t> on;   // what each of these grows on, -1 for all else
};
Grown grownOn(const Place& p, const std::vector<rsw::Model>& models, const std::vector<const rsm::Model*>& files,
              const std::vector<uint8_t>& out);

// 3.0.27-beta.68 (core/ring_spans): an end of one that comes down to a height of its own: `of` at x, z (as the models')
// so far down (+y) from where it was made
struct Land {
    int of = 0;
    float x = 0.0f, z = 0.0f, down = 0.0f;
};

// where each of its models goes with the ring's ground as it lies now: `models` as its .rsw places them (before any
// ease), `files` theirs. Its down NaN: no file, or its middle not on the neighbour's own cells (nor on ours with
// Place::overOurs). `given`: those set already (a bridge's spans going on from ours at its height), NaN the others.
// `on` (3.0.27-beta.68): of those over other cells what they grow on (Grown::on), -1 the others: as that goes, NaN
// where the ring's ground lies over their foot by more than kOn. `lands`: the ends that come down (of what hangs)
std::vector<Change> changesOf(const nearring::Merged& m, const Place& p, const std::vector<rsw::Model>& models,
                              const std::vector<const rsm::Model*>& files, const std::vector<float>& given = {},
                              const std::vector<int32_t>& on = {}, const std::vector<Land>& lands = {});

}  // namespace uagfx::ringstands
