// 3.0.27-beta.67 (F161, gef_fild14 GAT 38,99 looking south and west: the lawn past the edge like a stadium's, mown in
// rows and columns to the horizon - its picture laid over and over, a little lighter along one side; the same spot of
// weeds every four cells past Einbroch's fields): the land past the edges wears each of its pictures in patches
// kWide cells apart, each turned and shifted its own way, their borders bent and narrow (a wide one blurs: two of a
// picture's places evened out). By the ground the picture lies straight, in the makers' own rows
#pragma once
#include <cstdint>

namespace uagfx::landpatches {

constexpr float kWide = 9.0f, kSoft = 1.2f;  // cells: from a patch's middle to the next one's, of a border
constexpr float kBend = 6.0f, kWave = 6.0f;  // the borders' bends: up to half of it either way, a wave so long
constexpr float kStraight = 6.0f;            // so many cells off the ground straight yet - the line bent as they are
constexpr float kDeep = 10.0f, kDim = 4.0f;  // so deep under water (units) and over so much of it straight again
constexpr float kLeast = 1.0f / 32.0f;       // less of a patch is none
constexpr int kMost = 5;                     // straight and four patches: no two of a kind lie near each other

// what shows of a picture at a place, by kinds: 0 straight, 1 - 4 a patch; in their order, their shares' sum 1
struct Shares {
    int n = 0;
    uint8_t kind[kMost] = {};
    int32_t patch[kMost] = {};  // which one
    float share[kMost] = {};
};
// (x, y) a place in cells of our grid, off how far off the ground, deep how far under water (NaN or less than 0 dry)
Shares at(float x, float y, float off, float deep, uint32_t seed);
// a place of the picture as it lies straight (u, v) to the one it shows in a patch
void turn(int32_t patch, float& u, float& v);

}  // namespace uagfx::landpatches
