#include "core/recheck.hpp"
#include "test.hpp"

using namespace uagfx;
using recheck::Why;

namespace {
constexpr long long kMin = 60 * 1000;
struct Answer {
    int value = 0;
    bool failed = false;
};
}  // namespace

TEST(recheck_the_update_hourly_and_on_the_way_back) {
    CHECK(!recheck::updateDue(Why::Timer, 59 * kMin, false, false));
    CHECK(recheck::updateDue(Why::Timer, 60 * kMin, false, false));
    CHECK(!recheck::updateDue(Why::Front, 9 * kMin, false, false));
    CHECK(recheck::updateDue(Why::Front, 10 * kMin, false, false));
    // no answer the last time: sooner
    CHECK(recheck::updateDue(Why::Timer, 5 * kMin, true, false));
    CHECK(recheck::updateDue(Why::Front, kMin, true, false));
    CHECK(!recheck::updateDue(Why::Front, kMin / 2, true, false));
    // never while the game runs
    CHECK(!recheck::updateDue(Why::Timer, 600 * kMin, true, true));
    CHECK(!recheck::updateDue(Why::Front, 600 * kMin, false, true));
}

TEST(recheck_the_site_every_five_minutes) {
    CHECK(recheck::siteDue(Why::Timer, 5 * kMin, false));
    CHECK(!recheck::siteDue(Why::Timer, 4 * kMin, false));
    CHECK(recheck::siteDue(Why::Front, kMin, false));
    CHECK(!recheck::siteDue(Why::Front, kMin / 2, false));
    CHECK(!recheck::siteDue(Why::Timer, 60 * kMin, true));  // minimised: nobody looks
}

TEST(recheck_quiet_keeps_what_is_shown) {
    recheck::Asked<Answer> a;
    CHECK(a.begin(false, Answer{-1}));  // the start's: a thread, «asking» shown
    CHECK_EQ(a.state.value, -1);
    CHECK(!a.begin(true, Answer{-1}));  // one is under way
    CHECK(a.finish(Answer{7}, false));
    CHECK_EQ(a.state.value, 7);
    CHECK(a.begin(true, Answer{-1}));
    CHECK_EQ(a.state.value, 7);  // quiet: the last answer stays in sight
    CHECK(a.finish(Answer{0, true}, true));  // no answer this time: kept
    CHECK_EQ(a.state.value, 7);
    CHECK(a.begin(true, Answer{-1}));
    CHECK(a.finish(Answer{8}, false));
    CHECK_EQ(a.state.value, 8);
}

TEST(recheck_asked_again_while_asking) {
    // the language or the channel changed while the answer was on its way: asked once more, the old answer not shown
    recheck::Asked<Answer> a;
    CHECK(a.begin(true, Answer{-1}));
    CHECK(!a.begin(false, Answer{-1}));
    CHECK_EQ(a.state.value, -1);  // a press shows «asking»
    CHECK(!a.finish(Answer{1}, false));  // false: ask again
    CHECK_EQ(a.state.value, -1);
    CHECK(a.finish(Answer{2, true}, true));  // a press's failure is told
    CHECK(a.state.failed);
    CHECK(a.begin(true, Answer{-1}));  // the next one is free to go
}
