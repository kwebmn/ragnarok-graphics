#include "core/mouse_button.hpp"

#include "test.hpp"

using uagfx::mousebutton::deviceLeft;
using uagfx::mousebutton::held;

// 3.0.27-beta.82 (F196): the live check of .81 - the MCP pulled the «Settings» window by its head and it stayed: the
// drag asked for the hand's button alone
TEST(mouse_button_the_mcps_press_holds_it_as_the_hands_does) {
    CHECK(!held(false, false, 0, true, false));
    CHECK(held(true, false, 0, true, false));    // the hand's
    CHECK(held(false, true, 1, true, false));    // the MCP's left one
    CHECK(!held(false, true, 2, true, false));   // its right one is not the left
    CHECK(held(false, true, 2, false, false));
    CHECK(!held(false, false, 3, true, false));  // the MCP's mouse not given to the game: what it held is no press
}

// Windows' «switch the buttons»: the logical left one is the device's right one, for the hand and for the MCP alike
TEST(mouse_button_swapped_for_the_left_handed) {
    CHECK(deviceLeft(true, false) && !deviceLeft(false, false));
    CHECK(!deviceLeft(true, true) && deviceLeft(false, true));
    CHECK(held(false, true, 2, true, true));
    CHECK(!held(false, true, 1, true, true));
    CHECK(held(false, true, 1, false, true));
}
