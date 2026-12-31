// 3.0.29-beta.57: a scroll bar's thumb in shares of its track (core/scroll_bar) - the shop's list and cart, «Навички»
#include <cmath>

#include "core/scroll_bar.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(scroll_bar_thumb_as_long_as_what_is_seen) {
    const scrollbar::Thumb top = scrollbar::thumb(0, 10, 40), end = scrollbar::thumb(30, 10, 40);
    CHECK(top.at == 0 && std::abs(top.size - 0.25f) < 1e-5f);
    CHECK(std::abs(end.at + end.size - 1) < 1e-5f);  // to the track's very end
    CHECK_EQ(scrollbar::thumb(0, 10, 10).size, 0.0f);  // all of it seen
    CHECK_EQ(scrollbar::thumb(0, 10, 0).size, 0.0f);
    CHECK_EQ(scrollbar::thumb(0, 10, 100000).size, scrollbar::kLeast);  // however long: still to be caught
    CHECK(std::abs(scrollbar::thumb(99990, 10, 100000).at - 0.95f) < 1e-5f);
}

TEST(scroll_bar_brought_under_the_pointer) {
    CHECK_EQ(scrollbar::brought(0, 10, 40), 0.0f);
    CHECK_EQ(scrollbar::brought(1, 10, 40), 30.0f);
    CHECK(std::abs(scrollbar::brought(0.5f, 10, 40) - 15) < 1e-3f);
    CHECK_EQ(scrollbar::brought(-3, 10, 40), 0.0f);
    CHECK_EQ(scrollbar::brought(7, 10, 40), 30.0f);
    CHECK_EQ(scrollbar::brought(0.5f, 10, 8), 0.0f);  // nothing to scroll
    // Where the thumb is, it stays when its middle is pressed
    const scrollbar::Thumb t = scrollbar::thumb(12, 10, 40);
    CHECK(std::abs(scrollbar::brought(t.at + t.size / 2, 10, 40) - 12) < 1e-3f);
}
