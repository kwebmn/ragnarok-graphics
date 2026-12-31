// 3.0.11-beta.110 (the concept «Концепция окон и инвентаря», stage 2): the windows' drags as one - a press on a thing
// becomes the window's own drag once the cursor moved past 10 pixels times the scale (till let go); let go, a drag
// gives its thing (the game's drag begun and let go there: «Речі», «Навички», «Спорядження»), a click nothing; what is
// dragged told to the windows that take it (core/window_drag)
#include "core/window_drag.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(window_drag_a_press_becomes_a_drag_past_ten_pixels) {
    windrag::Press p;
    CHECK(windrag::released(p) < 0);  // nothing pressed
    windrag::pressed(p, 3, 100, 100);
    CHECK(!windrag::moved(p, 108, 100, 1.0f));  // a hand's shake
    CHECK(windrag::moved(p, 111, 100, 1.0f));
    CHECK(windrag::moved(p, 100, 100, 1.0f));  // dragging till let go
    CHECK_EQ(windrag::released(p), 3);
    CHECK(windrag::released(p) < 0 && p.index < 0);
    windrag::pressed(p, 5, 100, 100);
    CHECK(!windrag::moved(p, 115, 100, 2.0f));  // 20 pixels at the scale 2
    CHECK(windrag::released(p) < 0);            // a click
}

TEST(window_drag_tells_what_is_dragged) {
    CHECK(windrag::now().kind == windrag::Kind::None);
    windrag::set(windrag::Thing{windrag::Kind::Item, 1750, 0x8000, 10});
    CHECK(windrag::now().kind == windrag::Kind::Item && windrag::now().id == 1750 && windrag::now().location == 0x8000);
    windrag::clear();
    CHECK(windrag::now().kind == windrag::Kind::None);
}

// 3.0.29-beta.52: the button came up outside the game's window - its message never comes. The thing hung on the cursor,
// and the next click put it down where it happened to be: on the ground
TEST(window_drag_let_go_outside_the_window_is_given_up) {
    windrag::Press p;
    CHECK(!windrag::lost(p, false, 1000));  // nothing pressed
    windrag::pressed(p, 3, 100, 100);
    CHECK(windrag::moved(p, 150, 100, 1.0f));
    CHECK(!windrag::lost(p, true, 1000));
    CHECK(!windrag::lost(p, false, 1010));  // its message may still be on its way
    CHECK(!windrag::lost(p, false, 1010 + windrag::kLostMs - 1));
    CHECK(!windrag::lost(p, true, 2000));  // down again: counted anew
    CHECK(!windrag::lost(p, false, 3000));
    CHECK(windrag::lost(p, false, 3000 + windrag::kLostMs));
    CHECK(p.index < 0 && !p.dragging);  // given up, nothing let go
    CHECK(windrag::released(p) < 0);
}
