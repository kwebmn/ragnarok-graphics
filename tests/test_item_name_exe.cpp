#include <cstdint>

#include "core/item_name_exe.hpp"
#include "test.hpp"

namespace ine = uagfx::item_name_exe;

namespace {
uint32_t at32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
}  // namespace

// 3.0.24-beta.136 (R-SRDKYB): the guard reads the name as the game did, takes " " for a null, ends as the game's code
// and jumps back right before its strlen
TEST(item_name_exe_guard_bytes) {
    const uint32_t cave = 0x12340000;
    const std::vector<uint8_t> g = ine::guard(cave);
    CHECK(g.size() == ine::kGuardSize);
    CHECK(g[0] == 0x8B && g[1] == 0x78 && g[2] == 0x18);  // mov edi,[eax+0x18]
    CHECK(g[3] == 0x85 && g[4] == 0xFF && g[5] == 0x75 && g[6] == 0x05);  // test edi,edi; jnz past the fallback
    CHECK(g[7] == 0xBF && at32(&g[8]) == ine::kFallback);
    CHECK(7 + 5 == 12);  // jnz +5 lands on the or
    CHECK(g[12] == 0x83 && g[13] == 0xC9 && g[14] == 0xFF && g[15] == 0x33 && g[16] == 0xC0);
    CHECK(g[17] == 0xE9 && cave + 22 + at32(&g[18]) == ine::kBack);
}

TEST(item_name_exe_jump_fills_the_eight_bytes) {
    const uint32_t cave = 0x12340000;
    const auto j = ine::jumpTo(cave);
    CHECK(j[0] == 0xE9 && ine::kAt + 5 + at32(&j[1]) == cave);
    CHECK(j[5] == 0x90 && j[6] == 0x90 && j[7] == 0x90);
    CHECK(ine::kBack - ine::kAt == j.size());  // the guard gives back exactly where the replaced bytes ended
}
