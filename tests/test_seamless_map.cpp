// 3.0.25-beta.21 (RO Classic+'s «no loading screens», the owner's pick 10.12): a map changed from the world keeps the
// world's last picture on the screen while the next map loads (core/seamless_map.hpp).
#include "core/seamless_map.hpp"
#include "test.hpp"

using namespace uagfx;

// The players' logs of 10.12: a map loads in 0.09-0.7 s (a few 1.2-2.2 s) from its loading picture to its world, the
// old map's last frame 0.14-0.17 s before its first loading picture - no frame between them - and one game frame after
// the game's map start before the world. Held: every frame of the load; the new map's world shown.
TEST(seamless_map_holds_the_worlds_picture_through_a_load) {
    seamless::Hold h;
    CHECK(!h.frame(1000, true, false, true));  // the world: shown
    CHECK(!h.frame(1016, true, false, true));
    CHECK(h.frame(1170, true, true, false));   // the loading picture: not shown, the world's stays on the screen
    CHECK(h.frame(1300, true, true, false));
    CHECK(h.frame(1450, true, true, false));   // the game frame after the map's start
    CHECK(!h.frame(1466, true, false, true));  // the new map's world
    CHECK(!h.frame(1482, true, false, true));
}

TEST(seamless_map_off_shows_the_loading_picture) {
    seamless::Hold h;
    CHECK(!h.frame(1000, false, false, true));
    CHECK(!h.frame(1170, false, true, false));
    CHECK(!h.frame(1300, false, true, false));
    CHECK(!h.frame(1466, false, false, true));
}

// the first map after the character list: no world to keep - the game's loading picture as ever
TEST(seamless_map_the_first_map_shows_the_loading_picture) {
    seamless::Hold h;
    CHECK(!h.frame(1000, true, false, false));  // the character list
    CHECK(!h.frame(1100, true, true, false));
    CHECK(!h.frame(1400, true, true, false));
    CHECK(!h.frame(1500, true, false, true));   // the world
    CHECK(h.frame(9000, true, true, false));    // the next map: held
}

// a load past kMostMs shows the loading picture from then on - a picture standing still that long passes for a hang
TEST(seamless_map_a_long_load_shows_the_loading_picture_after_its_most) {
    seamless::Hold h;
    CHECK(!h.frame(1000, true, false, true));
    CHECK(h.frame(1100, true, true, false));
    CHECK(h.frame(1100 + seamless::kMostMs - 1, true, true, false));
    CHECK(!h.frame(1100 + seamless::kMostMs, true, true, false));
    CHECK(!h.frame(1100 + seamless::kMostMs + 500, true, true, false));  // not held again in the same load
    CHECK(!h.frame(1100 + seamless::kMostMs + 600, true, false, true));
    CHECK(h.frame(20000, true, true, false));  // the next load held again
    CHECK(seamless::kMostMs >= 2000 && seamless::kMostMs <= 3000);
}

// switched off in the middle of a hold: the loading picture at once, and on again not in the same load
TEST(seamless_map_switched_off_meanwhile_lets_go) {
    seamless::Hold h;
    CHECK(!h.frame(1000, true, false, true));
    CHECK(h.frame(1100, true, true, false));
    CHECK(!h.frame(1200, false, true, false));
    CHECK(!h.frame(1300, true, true, false));
    CHECK(!h.frame(1400, true, false, true));
    CHECK(h.frame(5000, true, true, false));
}

// the log's line, once a hold ends: its length, and whether its length let it go
TEST(seamless_map_tells_each_hold_once) {
    seamless::Hold h;
    h.frame(1000, true, false, true);
    CHECK(h.endedMs() < 0.0);
    h.frame(1170, true, true, false);
    CHECK(h.endedMs() < 0.0);
    h.frame(1300, true, true, false);
    CHECK(h.endedMs() < 0.0);
    h.frame(1466, true, false, true);
    CHECK_EQ(h.endedMs(), 296.0);  // from the first loading picture to the new map's world
    CHECK(!h.endedLong());
    h.frame(1482, true, false, true);
    CHECK(h.endedMs() < 0.0);  // told once
    h.frame(5000, true, true, false);
    h.frame(5000 + seamless::kMostMs, true, true, false);
    CHECK_EQ(h.endedMs(), seamless::kMostMs);
    CHECK(h.endedLong());
    h.frame(5000 + seamless::kMostMs + 300, true, false, true);
    CHECK(h.endedMs() < 0.0);  // a load let go before its end says nothing at its end
}
