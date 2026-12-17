#pragma once
// 3.0.27-beta.20 (the owner 17.12 «похоже там какаято проблема с высотами и склейкой. проверь еще раз, и посмотри
// склейку по мсп»; the check of .19 on TestHD: from moc_fild12 Morocc placed onto its copy 83.5 lower than the
// medians had it, moc_fild19 beside it left at the medians' - a cliff 30 between them, its oasis's water keeping the
// easing between them off; one map moved alone with Morocc breaks its other seams, moc_fild11|10 0 -> 21): a town's
// change of height onto its copy (core/twin_fit) carried on to the near ring's maps by it over their seams - each as
// far as it lies by the town against ours and the others (their heights by the edges' ground not trusted: the
// makers' cliffs and filler there, 68 to 129 apart by how deep one looks on Sograt)

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/near_ring.hpp"

namespace uagfx::seamlift {

// A seam: where p's cells and q's lie side by side in the merged grid (merge's owners: ours -1, the pieces by their
// index, the first placed taking a cell) - its pairs of cells with ground on both sides within kReach straight back
// (our filler split off by the edge: ours behind it), wet those whose both sides' first ground is under its water
// (the levels: ours, the pieces' with their lift; NaN none)
struct Seam {
    int p = -1, q = 0;  // p < q
    size_t pairs = 0, wet = 0;
};
constexpr int kReach = 24;    // ground cells straight back from the seam
constexpr size_t kLeast = 4;  // a seam of fewer pairs passed over
std::vector<Seam> seamsOf(const gnd::Ground& ours, const std::vector<nearring::Piece>& pieces, float ourLevel,
                          const std::vector<float>& levels);

// The change of lift (y) of each piece not `held` carrying those held ones' (`moved`; ours 0) on over the seams: the
// least sum over the seams of their weight x (q's change - p's change)² - the weight the pairs, kWetWeight each wet
// one (flat water no seam eases) - plus `prior` x each change² (one with no seam stays); held ones' 0
constexpr float kPrior = 4.0f;
constexpr float kWetWeight = 8.0f;
std::vector<float> spread(const std::vector<Seam>& seams, const std::vector<float>& moved,
                          const std::vector<uint8_t>& held, float prior = kPrior);

// 3.0.27-beta.26 (moc_fild12 on TestHD 17.12: moc_fild17's sea at ours lifted 9.7 with Morocc - its water off ours,
// our sea's frame laid over it, its beach under the frame's water): a sea's map whose water lies at ours within
// kOneSea (the near ring's rule of .73 for leaving it its own) one sea with ours - held where it is (flat water no
// seam eases); a level not known: not
constexpr float kOneSea = 1.0f;
bool oneSea(float ourLevel, float level);

}  // namespace uagfx::seamlift
