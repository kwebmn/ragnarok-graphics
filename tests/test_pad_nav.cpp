#include <vector>

#include "core/pad_nav.hpp"
#include "test.hpp"

using namespace uagfx;
using padnav::Dir;

// 3.0.18-beta.60: the D-pad walks a window's boxes - a grid by rows and columns, a button row under it
TEST(pad_nav_walks_a_grid_and_the_buttons_under_it) {
    std::vector<panel::Box> t;
    for (int r = 0; r < 2; ++r)
        for (int c = 0; c < 3; ++c) t.push_back(panel::Box{10.0f + 50 * c, 40.0f + 50 * r, 40, 40});  // 0..5
    t.push_back(panel::Box{20, 150, 60, 24});   // 6 «Зберегти»
    t.push_back(panel::Box{100, 150, 60, 24});  // 7 «Скасувати»
    t.push_back(panel::Box{170, 6, 20, 20});    // 8 ×
    CHECK_EQ(padnav::first(t), 8);  // the top: the × above the grid
    CHECK_EQ(padnav::next(t, 0, Dir::Right), 1);
    CHECK_EQ(padnav::next(t, 1, Dir::Down), 4);
    CHECK_EQ(padnav::next(t, 4, Dir::Left), 3);
    CHECK_EQ(padnav::next(t, 3, Dir::Left), 3);  // nothing to its left: stays
    CHECK_EQ(padnav::next(t, 3, Dir::Down), 6);
    CHECK_EQ(padnav::next(t, 5, Dir::Down), 7);
    CHECK_EQ(padnav::next(t, 6, Dir::Right), 7);
    CHECK_EQ(padnav::next(t, 2, Dir::Up), 8);
    CHECK_EQ(padnav::next(t, -1, Dir::Down), 8);  // none yet: the first
    CHECK_EQ(padnav::next(std::vector<panel::Box>{}, -1, Dir::Down), -1);
}

// 3.0.27-beta.86 (F209): four rows in sight of a list of eight (the first two scrolled away above, the last two below),
// a tab over it, a button under it, a second list beside it with a row out of its sight
TEST(pad_nav_a_row_out_of_sight_is_reached_only_in_its_own_list) {
    std::vector<padnav::Target> t;
    t.push_back({panel::Box{10, 10, 60, 20}});  // 0 the tab
    for (int i = 0; i < 8; ++i) {               // 1..8 the rows, 30 high from y -20; the list shows 40..160
        const float y = -20 + 30.0f * float(i);
        t.push_back({panel::Box{10, y, 200, 30}, 1, y + 15 > 40 && y + 15 < 160});
    }
    t.push_back({panel::Box{10, 170, 60, 24}});             // 9 the button
    t.push_back({panel::Box{230, 45, 100, 30}, 2, true});   // 10 the other list's
    t.push_back({panel::Box{230, 165, 100, 30}, 2, false});  // 11 out of its sight, level with the button
    t.push_back({panel::Box{230, 75, 100, 30}, 2, false});   // 12 out of its sight, the one under 10
    CHECK(!t[2].seen && t[3].seen && t[6].seen && !t[7].seen);
    CHECK_EQ(padnav::first(t), 0);
    CHECK_EQ(padnav::next(t, 0, Dir::Down), 3);  // from the tab into the list: the first row in sight, not a hidden one
    CHECK_EQ(padnav::next(t, 9, Dir::Up), 6);    // from the button: the last in sight
    CHECK_EQ(padnav::next(t, 6, Dir::Down), 7);  // from the last in sight: the next row, the list scrolls to it
    CHECK_EQ(padnav::next(t, 7, Dir::Down), 8);
    CHECK_EQ(padnav::next(t, 3, Dir::Up), 2);    // the row above it, scrolled away - not the tab
    CHECK_EQ(padnav::next(t, 1, Dir::Up), 1);    // the list's first with nothing above it in sight: the tab is lower
    CHECK_EQ(padnav::next(t, 9, Dir::Right), 10);  // 11 stands level with it, but out of sight
    CHECK_EQ(padnav::next(t, 10, Dir::Down), 12);
    CHECK_EQ(padnav::next(t, 10, Dir::Left), 3);
    CHECK_EQ(padnav::next(t, -1, Dir::Down), 0);
    std::vector<padnav::Target> hidden(t.begin() + 1, t.begin() + 3);  // none in sight at all: the top one of them
    CHECK_EQ(padnav::first(hidden), 0);
}

// 3.0.27-beta.86 (F209): a narrow tab, wide rows under it, narrow buttons under those: a row's middle is far from the
// tab's, and the walk went from the tab past the whole list to the button under it
TEST(pad_nav_wide_rows_between_a_tab_and_the_buttons) {
    std::vector<panel::Box> t;
    t.push_back(panel::Box{10, 10, 60, 24});    // 0 «Friends»
    t.push_back(panel::Box{76, 10, 60, 24});    // 1 «Party»
    for (int i = 0; i < 4; ++i) t.push_back(panel::Box{10, 40.0f + 30 * i, 400, 30});  // 2..5
    t.push_back(panel::Box{10, 170, 70, 24});   // 6
    t.push_back(panel::Box{90, 170, 70, 24});   // 7
    t.push_back(panel::Box{340, 170, 70, 24});  // 8
    CHECK_EQ(padnav::next(t, 0, Dir::Down), 2);
    CHECK_EQ(padnav::next(t, 1, Dir::Down), 2);
    CHECK_EQ(padnav::next(t, 2, Dir::Down), 3);
    CHECK_EQ(padnav::next(t, 5, Dir::Down), 7);  // of the buttons under a row the one nearest to its middle
    CHECK_EQ(padnav::next(t, 6, Dir::Up), 5);
    CHECK_EQ(padnav::next(t, 8, Dir::Up), 5);
    CHECK_EQ(padnav::next(t, 2, Dir::Up), 1);
    CHECK_EQ(padnav::next(t, 6, Dir::Right), 7);
    CHECK_EQ(padnav::next(t, 3, Dir::Right), 3);
}

// Of two that stand the same way on, the one the way leads straight to - not a nearer one aside
TEST(pad_nav_straight_on_before_aside) {
    const std::vector<panel::Box> t = {
        panel::Box{100, 10, 40, 20},   // 0
        panel::Box{100, 80, 40, 20},   // 1 straight under it, 50 on
        panel::Box{170, 40, 40, 20},   // 2 aside by 30, 10 on
        panel::Box{100, 200, 40, 20},  // 3
        panel::Box{142, 110, 40, 20},  // 4 aside of 1 by 2, 10 on
    };
    CHECK_EQ(padnav::next(t, 0, Dir::Down), 1);
    CHECK_EQ(padnav::next(t, 1, Dir::Down), 4);
}

// A friend's row with its own buttons in it; the cross beside the tabs, a little lower than they are
TEST(pad_nav_a_button_inside_a_row_and_two_side_by_side) {
    const std::vector<panel::Box> t = {
        panel::Box{10, 40, 400, 30},   // 0 a row
        panel::Box{300, 44, 40, 22},   // 1 its button
        panel::Box{350, 44, 40, 22},   // 2 its other button
        panel::Box{10, 68, 400, 30},   // 3 the next row, two pixels over the first
        panel::Box{10, 8, 60, 24},     // 4 a tab
        panel::Box{390, 12, 20, 24},   // 5 the cross
        panel::Box{10, 104, 400, 90},  // 6 a card
        panel::Box{180, 168, 60, 22},  // 7 the button at its foot
        panel::Box{100, 142, 60, 20},  // 8 a chip level with the card's middle: beside, not under it
    };
    CHECK_EQ(padnav::next(t, 0, Dir::Right), 1);
    CHECK_EQ(padnav::next(t, 1, Dir::Right), 2);
    CHECK_EQ(padnav::next(t, 2, Dir::Left), 1);
    CHECK_EQ(padnav::next(t, 1, Dir::Left), 0);
    CHECK_EQ(padnav::next(t, 0, Dir::Down), 3);
    CHECK_EQ(padnav::next(t, 3, Dir::Up), 0);
    CHECK_EQ(padnav::next(t, 4, Dir::Right), 5);
    CHECK_EQ(padnav::next(t, 4, Dir::Down), 0);  // not the cross, though it reaches lower than the tab
    CHECK_EQ(padnav::next(t, 5, Dir::Left), 4);
    CHECK_EQ(padnav::next(t, 5, Dir::Up), 5);
    CHECK_EQ(padnav::next(t, 3, Dir::Down), 6);
    CHECK_EQ(padnav::next(t, 6, Dir::Down), 7);
    CHECK_EQ(padnav::next(t, 6, Dir::Left), 8);
    CHECK_EQ(padnav::next(t, 8, Dir::Down), 7);
    CHECK_EQ(padnav::next(t, 7, Dir::Down), 7);
}

// «Settings»: a switch pressed - its row gets «Default» beside it, and the number of the window's controls is another
TEST(pad_nav_the_walk_stays_on_its_element) {
    int a = 0, b = 0, c = 0, back = 0, other = 0;
    const std::vector<padnav::Target> was = {{panel::Box{10, 10, 40, 20}, 1, true, &a},
                                             {panel::Box{10, 40, 40, 20}, 1, true, &b},
                                             {panel::Box{10, 70, 40, 20}, 1, true, &c}};
    std::vector<padnav::Target> now = was;
    CHECK_EQ(padnav::kept(was, 1, now), 1);
    CHECK_EQ(padnav::kept(was, -1, now), -1);  // none was
    CHECK_EQ(padnav::kept(was, 3, now), -1);
    now.insert(now.begin() + 1, {panel::Box{60, 40, 40, 20}, 1, true, &back});
    CHECK_EQ(padnav::kept(was, 1, now), 2);
    CHECK_EQ(padnav::kept(was, 0, now), 0);
    // as many as before, but others: the element, not its number - moved down by a row told over it
    now = {{panel::Box{10, 10, 40, 20}, 1, true, &other}, {panel::Box{10, 40, 40, 20}, 1, true, &a},
           {panel::Box{10, 70, 40, 20}, 1, true, &b}};
    CHECK_EQ(padnav::kept(was, 1, now), 2);
    // gone («Default» pressed: nothing to take back any more): the nearest in sight to where it stood
    now = {{panel::Box{10, 10, 40, 20}, 1, true, &a}, {panel::Box{10, 44, 40, 20}, 1, false, &other},
           {panel::Box{10, 74, 40, 20}, 1, true, &c}, {panel::Box{90, 40, 40, 20}, 1, true, &back}};
    CHECK_EQ(padnav::kept(was, 1, now), 0);
    now[0].box.y = -20;
    CHECK_EQ(padnav::kept(was, 1, now), 2);
    now[2].seen = now[3].seen = now[0].seen = false;
    CHECK_EQ(padnav::kept(was, 1, now), -1);  // nothing in sight
    CHECK_EQ(padnav::kept(was, 1, {}), -1);
    // pictures' boxes have no elements: the same place, or the nearest to it
    std::vector<padnav::Target> boxes = {{panel::Box{10, 10, 40, 20}}, {panel::Box{10, 40, 40, 20}}};
    std::vector<padnav::Target> more = {{panel::Box{80, 0, 20, 20}}, {panel::Box{10, 10, 40, 20}},
                                        {panel::Box{10, 40, 40, 20}}};
    CHECK_EQ(padnav::kept(boxes, 1, boxes), 1);
    CHECK_EQ(padnav::kept(boxes, 1, more), 2);
}

// The first press puts the ring on the window's own things: on the cross - the topmost of nearly every window - A
// would close it
TEST(pad_nav_does_not_begin_on_the_cross) {
    std::vector<padnav::Target> t(3);
    t[0].box = panel::Box{300, 8, 24, 24}, t[0].cross = true;
    t[1].box = panel::Box{10, 80, 60, 24};
    t[2].box = panel::Box{10, 50, 200, 24};
    CHECK_EQ(padnav::first(t), 2);
    CHECK_EQ(padnav::next(t, -1, Dir::Down), 2);
    CHECK_EQ(padnav::next(t, 2, Dir::Up), 0);  // reached all the same
    t[1].seen = t[2].seen = false;             // rows scrolled out of sight before the cross, too
    CHECK_EQ(padnav::first(t), 2);
    t.resize(1);
    CHECK_EQ(padnav::first(t), 0);  // nothing else there is
    CHECK_EQ(padnav::first(std::vector<padnav::Target>{}), -1);
}

// 3.0.27-beta.87 (F213, seen live): «Settings» - the chips of a pane that scrolls, its switches at the pane's right
// edge, the window's own buttons under the pane. The walk went from the chip past every switch to the button that
// stands more nearly under it, and back the same way
TEST(pad_nav_the_rows_of_its_own_list_first) {
    std::vector<padnav::Target> t;
    t.push_back({panel::Box{30, 48, 603, 25}});                     // 0 the search
    for (int i = 0; i < 4; ++i)                                     // 1..4 the areas on the left
        t.push_back({panel::Box{25, 86 + 24.0f * float(i), 155, 24}, 1});
    t.push_back({panel::Box{381, 172, 36, 18}, 2});                 // 5 «New»
    t.push_back({panel::Box{435, 206, 29, 18}, 2});                 // 6 «HD»
    t.push_back({panel::Box{588, 206, 44, 18}, 2});                 // 7 «Original»
    t.push_back({panel::Box{602, 265, 30, 17}, 2});                 // 8 a switch
    t.push_back({panel::Box{602, 299, 30, 17}, 2});                 // 9
    t.push_back({panel::Box{480, 333, 40, 17}, 2});                 // 10 a chip again
    t.push_back({panel::Box{306, 453, 109, 19}});                   // 11 «Arrange the interface»
    t.push_back({panel::Box{557, 453, 77, 19}});                    // 12 «All to defaults»
    t.push_back({panel::Box{25, 330, 155, 24}, 1});                 // 13 the last area
    CHECK_EQ(padnav::next(t, 5, Dir::Down), 6);
    CHECK_EQ(padnav::next(t, 6, Dir::Down), 8);
    CHECK_EQ(padnav::next(t, 8, Dir::Down), 9);
    CHECK_EQ(padnav::next(t, 9, Dir::Down), 10);
    CHECK_EQ(padnav::next(t, 10, Dir::Down), 12);  // the pane has no more: the window's own
    CHECK_EQ(padnav::next(t, 11, Dir::Up), 10);
    CHECK_EQ(padnav::next(t, 12, Dir::Up), 10);    // not «Original» straight above it, past three rows
    CHECK_EQ(padnav::next(t, 10, Dir::Up), 9);
    CHECK_EQ(padnav::next(t, 8, Dir::Up), 7);
    CHECK_EQ(padnav::next(t, 5, Dir::Up), 0);
    CHECK_EQ(padnav::next(t, 1, Dir::Down), 2);    // the areas: their own column
    CHECK_EQ(padnav::next(t, 4, Dir::Down), 13);
    CHECK_EQ(padnav::next(t, 13, Dir::Down), 11);
    CHECK_EQ(padnav::next(t, 1, Dir::Up), 0);
    CHECK_EQ(padnav::next(t, 5, Dir::Left), 4);    // to the side: into another list as before
    CHECK_EQ(padnav::next(t, 10, Dir::Left), 13);  // level with it - not «HD» of its own list, higher up
}
