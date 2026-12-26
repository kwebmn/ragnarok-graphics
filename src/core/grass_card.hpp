#pragma once
#include <cstdint>
#include <vector>

namespace uagfx::grass_card {

// 3.0.24-beta.111 (the owner 30.11: the 3D view's grass «огромные стебли, не выглядит как трава, толстые очень»; way Б
// of uaro.kiev.ua/docs/grass-3d/ - «Б»): the cards' picture. A clump of the 3D grass is two or three crossed cards,
// each a picture of many thin blades: two variants side by side (a card takes one, flipped or not), 38 blades each
// from the bottom - G the blade's shade (dark at its root, light to its tip), A its coverage. Made once at the start,
// the same on every machine (its own random numbers); a margin of no blades by the edges and the variants' seam, so
// their mips do not run into each other.
// 3.0.27-beta.80 (F194: since the cards no flower was seen in the 3D view - a head was 3 pixels, a centimetre by the
// character, and averaged away in the mips): the flowers' heads a layer of their own over the blades, laid by the cards
// that bear flowers alone (meadow_ps) - R a head's coverage, B its heart's part of it.
constexpr int kWidth = 512, kHeight = 256;
constexpr int kHeads = 2;  // a variant's
struct Level {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;  // row by row
};
// the picture and its mips down to 1x1: the coverages averaged, the shade averaged by the blades' coverage
std::vector<Level> make();

}  // namespace uagfx::grass_card
