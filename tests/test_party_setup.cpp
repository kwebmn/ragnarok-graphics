// 3.0.11-beta.158 (task 6 of the remaining windows: the party's settings, Alt+P): the game's «Config Party» window
// (UI window 0x35, core/party_setup) - its three choices of two (the experience, the things picked up, their sharing),
// each pair the game's own radio buttons (message 6 / 0x95 from the button)
#include <vector>

#include "core/party_setup.hpp"
#include "test.hpp"

using namespace uagfx;
namespace ps = uagfx::partysetup;

TEST(party_setup_the_games_ids) {
    CHECK(ps::kChooseMsg == 0x95);
    // the choices' values and their radio buttons (the window's ints: the buttons' pointers, then the value)
    CHECK(ps::kRows[0].buttons == 0x60 && ps::kRows[0].value == 0x68);  // the experience
    CHECK(ps::kRows[1].buttons == 0x6C && ps::kRows[1].value == 0x74);  // the things picked up
    CHECK(ps::kRows[2].buttons == 0x78 && ps::kRows[2].value == 0x80);  // their sharing
}

// 3.0.11-beta.200 (the tester: «виставлення шари в паті не працює ... судячи з шари луту справді не вносить зміни»):
// in a party already, the game sends the experience's choice alone (its OK: the mode's 0x6D, the packet 0x0102) and
// uAthena keeps the things' as the party was made (clif_parse_PartyChangeOption) - those two rows not to be changed
// then, and since .270 not shown; making a party, all three the game made
TEST(party_setup_things_set_when_the_party_is_made) {
    ps::Show sh;
    CHECK(ps::changeable(sh, 0) && ps::changeable(sh, 1) && ps::changeable(sh, 2));
    CHECK((ps::rows(sh) == std::vector<int>{0, 1, 2}));
    sh.present[0] = false;
    CHECK((ps::rows(sh) == std::vector<int>{1, 2}));
    sh.present[0] = true, sh.thingsFixed = true;
    CHECK(ps::changeable(sh, 0) && !ps::changeable(sh, 1) && !ps::changeable(sh, 2));
    CHECK((ps::rows(sh) == std::vector<int>{0}));
    sh.canChange = false;
    CHECK(!ps::changeable(sh, 0));
}

// 3.0.29-beta.58: the controller's row goes over the rows shown alone - before, over all three, whatever was there
TEST(party_setup_the_controller_steps_over_the_shown) {
    ps::Show sh;
    sh.focus = ps::stepped(sh, 1);
    CHECK_EQ(sh.focus, 0);
    sh.focus = ps::stepped(sh, -1);
    CHECK_EQ(sh.focus, 2);
    sh.focus = ps::stepped(sh, 1);
    CHECK_EQ(sh.focus, 0);
    sh.present[0] = false;
    CHECK_EQ(ps::stepped(sh, 1), 1);   // its row is gone: the first of those there
    CHECK_EQ(ps::stepped(sh, -1), 2);  // ... or the last
    sh.present[0] = true, sh.thingsFixed = true, sh.focus = 0;
    CHECK_EQ(ps::stepped(sh, 1), 0);
    sh.present[0] = false;
    CHECK_EQ(ps::stepped(sh, 1), -1);
}

// 3.0.24-beta.155 (R-P2WMJ4: uaRO.exe 0x48587E read at 0x3f7d9fbe a moment after our «a choice pressed»): the game
// makes the experience row's buttons for a party's settings alone - while a party is made their two pointers are
// whatever the heap held, and a press «from» one has the game call it
TEST(party_setup_rows_made_by_the_windows_mode) {
    CHECK(ps::kMode == 0x88 && ps::kModeSettings == 0x46);
    for (int r = 0; r < 3; ++r) CHECK(ps::rowMade(ps::kModeSettings, r));  // 0x484A02 falls into row 0, then 1 and 2
    CHECK(!ps::rowMade(5, 0));  // a party being made: 0x484A02 jumps past it
    CHECK(ps::rowMade(5, 1) && ps::rowMade(5, 2));                          // the things' rows made in any mode
    CHECK(!ps::rowMade(0, 0) && ps::rowMade(0, 1));                         // a mode not set: as made
    CHECK(!ps::rowMade(ps::kModeSettings, 3) && !ps::rowMade(ps::kModeSettings, -1));
}
