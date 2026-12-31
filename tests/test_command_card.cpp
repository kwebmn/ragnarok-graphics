// 3.0.11-beta.206 (the tester's third list: «alt j - command list в старому стилі» - the game's command list, Alt+Y):
// the game's command window (UI window 0x70) as a card (core/command_card) - its three lists (the switches with their
// state, the commands, the windows' Alt keys) on tabs, two columns
#include <string>
#include <vector>

#include "core/command_card.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

std::vector<commandcard::Entry> entries(int n) {
    std::vector<commandcard::Entry> e;
    for (int i = 0; i < n; ++i) e.push_back(commandcard::Entry{"/c" + std::to_string(i), 0x10 + i, -1});
    return e;
}

}  // namespace

// The windows' keys as the game names them: Alt and the letter
TEST(command_card_key_names) {
    CHECK(commandcard::keyName(0x43) == "Alt+C");
    CHECK(commandcard::keyName(0x4A) == "Alt+J");
    CHECK(commandcard::keyName(0x10).empty());
}

// The toggles' states by their codes (the game's list of pairs {state, code}); not a toggle -1
TEST(command_card_states_by_code) {
    std::vector<commandcard::Entry> e = entries(3);
    commandcard::markStates(e, {{1, 0x11}, {0, 0x12}, {1, 0x99}});
    CHECK_EQ(e[0].state, -1);
    CHECK_EQ(e[1].state, 1);
    CHECK_EQ(e[2].state, 0);
}

// The card's height by its longest list, two a row: its place the same on each of its tabs
TEST(command_card_height_by_the_longest_list) {
    CHECK_EQ(commandcard::heightOf(23, 1.0f), 106 + 12 * 32);
    CHECK_EQ(commandcard::heightOf(24, 1.0f), commandcard::heightOf(23, 1.0f));
    CHECK_EQ(commandcard::heightOf(0, 1.0f), commandcard::heightOf(2, 1.0f));  // an empty one: a row's room
    CHECK_EQ(commandcard::heightOf(2, 2.0f), 2 * commandcard::heightOf(2, 1.0f));
}
