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
}

TEST(card_place_of_the_settings) {
    const cardplace::At a = cardplace::settings(1500, 1000, 2244, 1264);
    CHECK_EQ(a.x, 372);
    CHECK_EQ(a.y, 88);
    const cardplace::At b = cardplace::settings(1500, 1000, 1024, 768);  // larger than the picture: from its corner
    CHECK_EQ(b.x, 0);
    CHECK_EQ(b.y, 0);
}
