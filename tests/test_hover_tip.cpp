// 3.0.27-beta.67 (the MCP check of .66: «Clothing · right click: its card» stuck out from under the card that very
// click had opened): the tip of a cell pointed at in «Речі», the cart, the storage, the trade and the skill bar by one
// rule
#include "core/hover_tip.hpp"
#include "test.hpp"

using uagfx::HoverTip;

TEST(hover_tip_after_the_pointer_has_rested_on_a_cell) {
    HoverTip t;
    CHECK(!t.frame(-1, 1000) && !t.frame(-1, 9000));  // nothing pointed at, however long
    CHECK(!t.frame(3, 9000));
    CHECK(!t.frame(3, 9399));
    CHECK(t.frame(3, 9400));  // 0.4 s
    CHECK(t.frame(3, 20000));
    CHECK(!t.frame(4, 20001));  // another cell: from the start
    CHECK(!t.frame(4, 20400));
    CHECK(t.frame(4, 20401));
    CHECK(!t.frame(-1, 20402));
    CHECK(!t.frame(4, 20403) && !t.frame(4, 20802) && t.frame(4, 20803));  // away and back: anew
}

TEST(hover_tip_silent_for_the_cell_whose_card_was_opened) {
    HoverTip t;
    t.frame(3, 1000);
    CHECK(t.frame(3, 1400));
    t.opened(3);
    CHECK(!t.frame(3, 1401) && !t.frame(3, 60000));  // its card says the same and more
    CHECK(!t.frame(4, 60001) && t.frame(4, 60401));  // another cell's tip as ever, the card open or not
    CHECK(!t.frame(3, 60402) && t.frame(3, 60802));  // back at the first one: its own again
}

// The click before the tip has come up, and one in the very frame the pointer came to the cell: none comes up later
TEST(hover_tip_a_card_opened_at_once_keeps_it_away) {
    HoverTip t;
    t.frame(3, 1000);
    t.opened(3);
    CHECK(!t.frame(3, 1100) && !t.frame(3, 1400) && !t.frame(3, 5000));
    t.frame(8, 6000);
    t.opened(5);  // no frame has seen the pointer there yet
    CHECK(!t.frame(5, 6010) && !t.frame(5, 6410) && !t.frame(5, 9000));
    CHECK(!t.frame(8, 9010) && t.frame(8, 9410));
}
