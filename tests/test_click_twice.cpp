#include "core/click_twice.hpp"
#include "test.hpp"

using uagfx::panel::ClickTwice;
using Does = ClickTwice::Does;

// The mouse: one click does its own thing, the second press the other, and the let-go after it nothing more
TEST(click_twice_by_the_mouse) {
    ClickTwice c;
    c.down(false);
    CHECK(c.click() == Does::Once);
    c.down(false);
    CHECK(c.twice() == Does::Twice);
    CHECK(c.click() == Does::Nothing);
    c.down(false);  // the next single click is one again
    CHECK(c.click() == Does::Once);
}

// 3.0.29-beta.60 (the live check of beta.59: the controller's A left the emotion's command in the chat's line, its hint
// said «A - at once»): A on the ring is a press made with the mouse's messages, not a click alone
TEST(click_twice_by_the_controller) {
    ClickTwice c;
    c.down(true);
    CHECK(c.click() == Does::Twice);
    CHECK(c.click() == Does::Twice);  // a click without a press (Enter by the arrows on an element itself)
    c.down(false);
    c.down(true);  // the mouse's press let go elsewhere, then A
    CHECK(c.click() == Does::Twice);
}
