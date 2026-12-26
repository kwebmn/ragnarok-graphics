#include "core/card_place.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.27-beta.81 (F195): «Please wait» stood 64 px over its place for one picture at every change of map - the cards'
// places by their own size, as they are laid out
TEST(card_place_of_a_box_a_third_down) {
    const cardplace::At a = cardplace::box(700, 300, 2244, 1264);
    CHECK_EQ(a.x, 772);
    CHECK_EQ(a.y, 271);  // 421 - 150
    CHECK_EQ(cardplace::box(700, 900, 2244, 1264).y, 0);  // a tall one from the top
}

TEST(card_place_in_the_middle) {
    const cardplace::At a = cardplace::middle(1000, 700, 2244, 1264);
    CHECK_EQ(a.x, 622);
    CHECK_EQ(a.y, 282);
    const cardplace::At b = cardplace::middle(1000, 900, 800, 600);  // 3.0.27-beta.82: its head and cross stay seen
    CHECK_EQ(b.x, 0);
    CHECK_EQ(b.y, 0);
}

// 3.0.27-beta.82 (F197): the windows of the old edition's worked-out sizes stood by them - «My shop» 514 wide at 819 of
// 1280, its cross past the picture's edge
TEST(card_place_of_a_corner_keeps_the_window_whole) {
    const cardplace::At shop = cardplace::inside(819, 144, 514, 342, 1280, 720);
    CHECK_EQ(shop.x, 766);  // its right edge on the picture's
    CHECK_EQ(shop.y, 144);
    const cardplace::At menu = cardplace::inside(1200, 700, 164, 200, 1280, 720);  // a menu at the cursor by the corner
    CHECK_EQ(menu.x, 1116);
    CHECK_EQ(menu.y, 520);
    const cardplace::At kept = cardplace::inside(300, 200, 164, 200, 1280, 720);
    CHECK_EQ(kept.x, 300);
    CHECK_EQ(kept.y, 200);
    const cardplace::At large = cardplace::inside(819, 144, 1400, 900, 1280, 720);  // larger than the picture
    CHECK_EQ(large.x, 0);
    CHECK_EQ(large.y, 0);
}

TEST(card_place_across_the_middle_keeps_its_top) {
    const cardplace::At a = cardplace::across(754, 504, 1280, 720, 129);  // a shop set up
    CHECK_EQ(a.x, 263);
    CHECK_EQ(a.y, 129);
    CHECK_EQ(cardplace::across(754, 600, 1280, 720, 129).y, 120);  // up only as far as its foot needs
    CHECK_EQ(cardplace::across(754, 300, 1280, 720, 129).y, 129);  // a shorter list: the top where it was
    CHECK_EQ(cardplace::across(754, 800, 1280, 720, 129).y, 0);
}

// A chat room's password field, a shop's goods sold out: the window's height changes while it is open, its top does
// not
TEST(card_place_the_top_a_window_was_opened_with) {
    cardplace::Top top;
    CHECK_EQ(top.of(120), 120);
    CHECK_EQ(top.of(95), 120);  // taller now
    top.shut();
    CHECK_EQ(top.of(95), 95);  // opened anew
    top.shut();
    CHECK_EQ(top.of(0), 0);  // at the very top: kept too
    CHECK_EQ(top.of(40), 0);
}

TEST(card_place_of_the_settings) {
    const cardplace::At a = cardplace::settings(1500, 1000, 2244, 1264);
    CHECK_EQ(a.x, 372);
    CHECK_EQ(a.y, 88);
    const cardplace::At b = cardplace::settings(1500, 1000, 1024, 768);  // larger than the picture: from its corner
    CHECK_EQ(b.x, 0);
    CHECK_EQ(b.y, 0);
}

// The whispers' cards (3.0.27-beta.85: by their real size): each next one lower and to the right of the one before,
// the ninth where the first is, all of them inside the picture whole
TEST(card_place_of_several_in_a_cascade) {
    const cardplace::At a = cardplace::cascade(0, 420, 244, 1920, 1080, 1.0f);
    const cardplace::At b = cardplace::cascade(1, 420, 244, 1920, 1080, 1.0f);
    CHECK(a.x == 24 && a.y == 410);
    CHECK(b.x == a.x + 28 && b.y == a.y + 28);
    const cardplace::At again = cardplace::cascade(8, 420, 244, 1920, 1080, 1.0f);
    CHECK(again.x == a.x && again.y == a.y);
    const cardplace::At large = cardplace::cascade(1, 840, 488, 3840, 2160, 2.0f);
    CHECK(large.x == 2 * b.x && large.y == 2 * b.y);
    for (int i = 0; i < 12; ++i)
        for (const int h : {244, 420, 700}) {
            const cardplace::At at = cardplace::cascade(i, 420, h, 1280, 720, 1.0f);
            CHECK(at.x >= 0 && at.y >= 0 && at.x + 420 <= 1280 && at.y + h <= 720);
        }
    CHECK_EQ(cardplace::cascade(3, 420, 900, 400, 720, 1.0f).y, 0);  // larger than the picture: from its corner
    CHECK_EQ(cardplace::cascade(3, 420, 900, 400, 720, 1.0f).x, 0);
}
