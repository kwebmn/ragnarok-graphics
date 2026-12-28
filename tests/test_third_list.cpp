// 3.0.28-beta.24: [frames] third_list - where the card has time left (core/third_list)
#include "core/config.hpp"
#include "core/settings/schema.hpp"
#include "core/third_list.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
bool windows(thirdlist::State& s, double share, int n, uint64_t& at) {
    bool r = false;
    for (int i = 0; i < n; ++i) r = thirdlist::judge(s, share * 500, 500, 1, at += 500);
    return r;
}
}  // namespace

TEST(third_list_while_the_card_has_time) {
    thirdlist::State s;
    uint64_t at = 1000;
    CHECK(windows(s, 0.7, 20, at));   // the 5060 Ti's share
    CHECK(windows(s, 0.99, 1, at));   // one busy half second says nothing
    CHECK(windows(s, 0.85, 1, at));
    CHECK(!windows(s, 0.99, 2, at));  // a busy card: two lists
    CHECK(!windows(s, 0.85, 50, at));  // still near it
    CHECK(!windows(s, 0.5, 5, at));
    CHECK(windows(s, 0.5, 1, at));
}

TEST(third_list_does_not_swing) {
    thirdlist::State s;
    uint64_t at = 1000;
    int turns = 0;
    bool last = true;
    for (int i = 0; i < 1200; ++i) {  // ten minutes of a card busy with three, idle with two
        const bool now = windows(s, last ? 0.99 : 0.6, 1, at);
        if (now != last) ++turns, last = now;
    }
    CHECK(turns <= 20);  // most of them at the start, one in two minutes later
}

TEST(third_list_not_unmeasured_nor_with_frame_generation) {
    thirdlist::State s;
    CHECK(!thirdlist::judge(s, -1, 500, 1, 1000));
    CHECK(!thirdlist::judge(s, 300, 500, 2, 1500));
    CHECK(thirdlist::judge(s, 300, 500, 0, 2000));
}

TEST(config_third_list_on_by_default) {
    CHECK(parseConfig("").thirdList);
    CHECK(!parseConfig("[frames]\nthird_list = 0\n").thirdList);
}
