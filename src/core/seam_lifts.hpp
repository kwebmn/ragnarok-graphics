#pragma once
// The heights of the maps round ours - each lifted as one piece. 3.0.27-beta.20 (the owner 17.12 «похоже там какаято
// проблема с высотами и склейкой. проверь еще раз, и посмотри склейку по мсп»): a town's change onto its copy carried
// on to the maps by it over their seams. 3.0.27-beta.59 (yuno_fild07 on TestHD 23.12: the castle's bridge leaning 45
// degrees; the census: a warp's two ends 25 apart in height on the median of 458, 256 at the most; a cliff round
// Rachel seen from ra_fild08): all of them laid anew, together. The dry land's medians (nearring::liftOf) know nothing
// of where two maps meet: a map lies where its warps' ends and the ground along its seams ask for it - ours, the
// ring's and the next maps' all at once, and where they contradict each other (the makers' maps close no circle) the
// most of them have it, not a cliff or two. The waters that meet are one water

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/world_place.hpp"

namespace uagfx::seamlift {

// A map by ours, as its makers have it (its heights and its water not lifted)
struct Body {
    std::string map;  // the warps' name of it
    const gnd::Ground* g = nullptr;
    float dx = 0.0f, dz = 0.0f;  // its middle from ours, the game's cells (nearring::Piece)
    float level = std::numeric_limits<float>::quiet_NaN();  // its water's; NaN: none, or no water (lava)
    float lift = 0.0f;   // the height (y, + down) it has now: a held one keeps it, the others lean to it a little
    bool held = false;   // laid by something surer: a town on its copy or by its bridge, a next map by its water
    bool hung = false;   // hung in the sky (nearring::hungGround): no seams - by its warps, after all the others
    bool next = false;   // past the ring: its seams weigh less, those of two such the least
    const std::vector<uint8_t>* left = nullptr;  // its cells that are no ground of its (1 each; nearring::leftFiller)
};

// Where two of them lie side by side, or over a gap of kGap ground cells at the most: p < q, ours -1 (the first laid
// taking a cell, as nearring::merge has it). A side's height is the mean of its first kDeep cells with ground within
// kReach straight back from the seam, its water's surface over a bed
constexpr int kReach = 24;
constexpr int kDeep = 4;
constexpr int kGap = 16;
constexpr size_t kLeast = 4;  // a seam of fewer pairs passed over
struct Seam {
    int p = -1, q = 0;
    std::vector<float> steps;  // a pair of sides each, dry on one at the least: the lift that lays q's at p's
    size_t wet = 0;            // the pairs under water on both sides
    float level = std::numeric_limits<float>::quiet_NaN();  // with the sea past the maps (p == kSea): its level
};
// The sea past the maps: its level at a ground cell of our grid, NaN no sea there. A next map's water that ends by it,
// at its very edge or over kGap of its cells with no ground, meets it: a seam of wet pairs, p kSea
constexpr int kSea = -2;
using SeaAt = std::function<float(int x, int y)>;
std::vector<Seam> seamsOf(const gnd::Ground& ours, bool oursHung, float ourLevel, const std::vector<Body>& bodies,
                          const SeaAt& seaAt = {});

// The warps between two of them: the lift of q that lays its ground by the warp's one end at p's by the other
struct Portal {
    int p = -1, q = 0;
    float step = 0.0f;
};
std::vector<Portal> portalsOf(const std::string& ourMap, const gnd::Ground& ours, const std::vector<Body>& bodies,
                              const std::vector<worldplace::Link>& warps);

// The lifts by them: the least sum of what each is off, squared up to kSoft and straight on past it (a cliff's pairs
// pull no more than others), a wet pair's kSoftWet; then the waters that meet within kOneWater of each other one
// water, the nearest first, and all laid again round them
constexpr double kSoft = 64.0, kSoftWet = 8.0, kOneWater = 32.0;
std::vector<float> liftsOf(float ourLevel, const std::vector<Body>& bodies, const std::vector<Seam>& seams,
                           const std::vector<Portal>& portals);

// all of it
std::vector<float> lay(const std::string& ourMap, const gnd::Ground& ours, bool oursHung, float ourLevel,
                       const std::vector<Body>& bodies, const std::vector<worldplace::Link>& warps,
                       const SeaAt& seaAt = {});

}  // namespace uagfx::seamlift
