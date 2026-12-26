#include "core/card_shift.hpp"

#include "core/card_place.hpp"
#include "test.hpp"

using namespace uagfx;

// A card moved by the pointer: its shift stays when its layout's place changes, a hand of it stays on the screen
TEST(card_shift_follows_the_pointer_and_stays) {
    cardshift::Shift s;
    int x = 600, y = 300;
    s.apply(x, y, 1000, 2244, 1264, 84);
    CHECK_EQ(x, 600);
    CHECK_EQ(y, 300);
    s.grab(700, 320);
    s.follow(650, 400);
    x = 600, y = 300;
    s.apply(x, y, 1000, 2244, 1264, 84);
    CHECK_EQ(x, 550);
    CHECK_EQ(y, 380);
    s.grab(560, 390);  // taken again where it stands now
    s.follow(560, 390);
    x = 600, y = 300;
    s.apply(x, y, 1000, 2244, 1264, 84);
    CHECK_EQ(x, 550);
    CHECK_EQ(y, 380);
}

TEST(card_shift_leaves_a_hand_on_the_screen) {
    cardshift::Shift s;
    s.follow(-5000, -5000);
    int x = 600, y = 300;
    s.apply(x, y, 1000, 2244, 1264, 84);
    CHECK_EQ(x, 84 - 1000);
    CHECK_EQ(y, 0);  // its head never over the screen's top
    s.grab(0, 0);
    s.follow(9000, 9000);
    x = 600, y = 300;
    s.apply(x, y, 1000, 2244, 1264, 84);
    CHECK_EQ(x, 2244 - 84);
    CHECK_EQ(y, 1264 - 84);
}

// 3.0.27-beta.82 (F198): a window in the middle by its own size, pulled by its bottom right corner - its left top
// corner stands still while it grows and after it is let go; it used to grow both ways, the corner left behind
TEST(card_shift_a_window_pulled_by_its_corner_keeps_the_other) {
    cardshift::Shift s;
    const auto placed = [&s](int w, int h, bool pulled) {
        cardplace::At at = cardplace::middle(w, h, 2244, 1264);
        if (pulled) s.keep(at.x, at.y);
        s.apply(at.x, at.y, w, 2244, 1264, 84);
        return at;
    };
    CHECK_EQ(placed(1000, 700, false).x, 622);
    for (int w = 1000; w <= 1200; w += 50) {
        const cardplace::At at = placed(w, w * 7 / 10, true);
        CHECK_EQ(at.x, 622);
        CHECK_EQ(at.y, 282);
    }
    const cardplace::At after = placed(1200, 840, false);  // let go
    CHECK_EQ(after.x, 622);
    CHECK_EQ(after.y, 282);
}

TEST(card_shift_a_window_not_yet_placed_is_not_held) {
    cardshift::Shift s;
    s.keep(622, 282);
    int x = 622, y = 282;
    s.apply(x, y, 1000, 2244, 1264, 84);
    CHECK_EQ(x, 622);
    CHECK_EQ(y, 282);
}
