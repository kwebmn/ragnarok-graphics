#pragma once
#include <cstdint>
#include <string>

// 3.0.29-beta.19 (the survey 30.12, 11): how the anime world lays a town's paving ([effects] anime_paving; shaders.cpp
// handPaving) - after what the town's own pictures show from above
namespace uagfx::animepaving {

constexpr uint32_t kStones = 0;  // round stones, slabs where it is darker: Prontera and what is not listed
constexpr uint32_t kSetts = 1;   // small setts in rows
constexpr uint32_t kFlags = 2;   // square flags
constexpr uint32_t kBricks = 3;   // bricks
constexpr uint32_t kCobbles = 4;  // small round stones
constexpr uint32_t kSandBricks = 5;  // bricks of the sand's colour: Morroc
constexpr int kBit = 19;          // of stage1's second word, three bits

uint32_t kindOf(const std::string& map);

}  // namespace uagfx::animepaving
