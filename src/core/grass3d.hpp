#pragma once
#include <cstdint>

namespace uagfx::grass3d {

// 3.0.19-beta.33 (the owner: «кстати, я так траву в 3д и не увидел»; the 3D view's concept: «объёмная трава с
// цветами»): the 3D view's grass - blades in the world, not grass_ps's lengths in the picture's pixels made for the
// game's own distance. The renderers' grass3d_vs makes a triangle a blade, its root on what the picture shows under
// it, on a grid the world's own round the eye (the blades stay put as it moves): side x side of them, step apart,
// thinned past 60 % of its reach. Fewer and further apart for a weak card or keep_fps (EffectSettings::grassThin).
// 3.0.24-beta.111 (the owner: «огромные стебли, не выглядит как трава, толстые очень» - way Б, «пучки-картинки»): a
// clump of cards each 0.9 units (the same reach - 120 a side; 1.1 and 80 for a weak card), 43 200 root slots for the
// blades' 145 200
// 3.0.24-beta.112 (the owner: «оставляй такую, можно гуще»): each 0.8 units (136 a side: the same reach), 55 488
constexpr int kSide = 136, kSideThin = 80;
constexpr float kStep = 0.8f, kStepThin = 1.1f;
// 3.0.24-beta.111 (the owner: «огромные стебли, не выглядит как трава, толстые очень», way Б of
// uaro.kiev.ua/docs/grass-3d/): a clump of crossed cards - kCardsNear in the first ring, kCardsFar further off -,
// each a picture of many thin blades (core grass_card), six vertices a card (two triangles). Until now
// (3.0.20-beta.47, the meadow) a tuft of four bent blades 0.22-0.33 wide, widened past 27.5 units to keep their width
// on the screen: some 5.5 million vertices a frame; now some 600 000
constexpr uint32_t kCardsNear = 3, kCardsFar = 2, kCardVertices = 6;
// 3.0.20-beta.25 (R-6YX3UF «трава в 3д режимі трошки далі не видна і якась вона не дуже»: none past some 55 units, its
// edge thinned at random): rings of roots round the eye - the first as the grid was, each further one twice as far
// out, its roots twice as far apart (side x side of them again, those of the rings within left out).
// 3.0.20-beta.27 (R-TBD86F «когда идешь трава двигается не естественно»; the owner: «и трава не такая как вид
// сверху»): beta.25's rings had roots of their own, their blades twice and four times as wide and taller - walking, a
// ring's edge went along with the eye and the grass at a place changed its blades as it crossed. The roots now the top
// view's (grass_ps: a half unit's cell of the world each, in the same spot); a ring takes the cells of its own step's
// corners alone - the nearer rings' roots in the same spots, a level each (bladeLevel) -, the finer ones growing in
// round them as the eye nears (bladePresence); a blade's width and height going with the distance, not the ring
constexpr int kRings = 3, kRingsThin = 2;
struct Grid {
    int side = kSide;
    float step = kStep;
    int rings = kRings;
    uint32_t roots() const { return uint32_t(side) * uint32_t(side); }  // a ring's
    uint32_t clumps() const { return roots() * uint32_t(rings); }        // the roots of them all
    uint32_t tuftVertices(int ring) const { return (ring == 0 ? kCardsNear : kCardsFar) * kCardVertices; }
    uint32_t vertices() const { return roots() * (tuftVertices(0) + tuftVertices(1) * uint32_t(rings - 1)); }
    float stepOf(int ring) const { return step * float(1 << ring); }
    float fullTo() const { return float(side / 4) * step; }  // every root up to it
    float reachOf(int ring) const { return float(side / 2) * stepOf(ring); }  // from the eye
    float reach() const { return reachOf(rings - 1); }
};
inline Grid gridFor(bool thin) { return thin ? Grid{kSideThin, kStepThin, kRingsThin} : Grid{kSide, kStep, kRings}; }
// What the roots and their clumps do on it - which grow, how tall, how they fade and hold from frame to frame - is the
// shaders' (meadow_roots_ps, meadow_hold_ps, meadow_vs, meadow_ps)
}  // namespace uagfx::grass3d
