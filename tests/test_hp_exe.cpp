// 3.0.29-beta.70 (R-JHCJV4): the game's share of the HP left, worked out with no most known - run as it is in the game
#include <cstdint>

#include "core/hp_exe.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

struct Share {
    int32_t share = -1;
    bool low = false;  // the game's jge not taken
};

// As the game comes to it: shl eax, 2; cdq; then the call in place of its idiv and cmp
Share shareOf(int32_t hp, int32_t most) {
    int32_t a = hp * 100, d = a >> 31;
    uint8_t less = 0;
    asm volatile(
        "lea -256(%%rsp), %%rsp\n\t"  // past the red zone
        "call uagfx_hp_share\n\t"
        "setl %[less]\n\t"
        "lea 256(%%rsp), %%rsp"
        : "+a"(a), "+d"(d), [less] "=&b"(less)
        : "c"(most)
        : "cc", "memory");
    return {a, less != 0};
}

}  // namespace

TEST(hp_exe_the_share_of_the_hp) {
    CHECK_EQ(shareOf(853, 853).share, 100);
    CHECK(!shareOf(853, 853).low);
    CHECK_EQ(shareOf(213, 853).share, 24);
    CHECK(shareOf(213, 853).low);
    CHECK_EQ(shareOf(214, 853).share, 25);
    CHECK(!shareOf(214, 853).low);
    CHECK_EQ(shareOf(0, 853).share, 0);
    CHECK(shareOf(0, 853).low);
}

TEST(hp_exe_no_most_known_is_the_whole_of_it) {
    for (const int32_t hp : {0, 1, 853, 99999}) {
        CHECK_EQ(shareOf(hp, 0).share, 100);
        CHECK(!shareOf(hp, 0).low);  // no cry
    }
}

TEST(hp_exe_in_place_of_the_games_own) {
    const uint8_t* c = hp_exe::kShareCode;
    CHECK_EQ(sizeof hp_exe::kShareCode, size_t(5));    // a call's
    CHECK(c[0] == 0xF7 && c[1] == 0xF9);               // idiv ecx
    CHECK(c[2] == 0x83 && c[3] == 0xF8 && c[4] == 25);  // cmp eax, 25
}
