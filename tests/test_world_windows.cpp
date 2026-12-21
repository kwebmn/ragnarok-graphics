// 3.0.11-beta.195 (the tester: «повідомлення про застосування скіла кимось (над головою у монка ...) перекриває це
// вікно»): the game's windows of the world - drawn under the driver's windows
#include <cstdint>

#include "core/world_windows.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(world_windows_the_bars_words_and_signs) {
    CHECK(worldwindows::worldWindow(0x696D4C));  // an actor's HP/SP gauge (3.0.11-beta.191)
    CHECK(worldwindows::worldWindow(0x696CB4));  // its other gauge
    CHECK(worldwindows::worldWindow(0x696C18));  // its cast's
    CHECK(worldwindows::worldWindow(0x696068));  // the words over a head: the chat, a skill's shout
    CHECK(worldwindows::worldWindow(0x6966A4));  // a chat room's sign
    CHECK(worldwindows::worldWindow(0x69673C));  // a shop's sign
}

TEST(world_windows_not_the_interface) {
    CHECK(!worldwindows::worldWindow(0x699248));  // the menu (UI window 0x30)
    CHECK(!worldwindows::worldWindow(0x698EB8));  // the skill card (0x2E)
    CHECK(!worldwindows::worldWindow(0x6988C8));  // the shop's bar (0x32)
    CHECK(!worldwindows::worldWindow(0));
}

// 3.0.24-beta.153 (R-G24V3K «Опис предметів з інвентаря ховається за вікном самого інвентаря»): the game mode's own
// tooltip - the balloon at its + 0x1C that CMode 0x4F5880 makes for a hover over the game's windows (the old
// inventory's item names), of the words' class - is the interface's: drawn in the game's order, over its window
TEST(world_windows_the_mode_s_tooltip_is_the_interface_s) {
    const uint32_t tip = 0x0A1B2C30, words = 0x0B00F040;
    CHECK(!worldwindows::worldWindowOf(0x696068, tip, tip));    // the inventory's item name
    CHECK(worldwindows::worldWindowOf(0x696068, words, tip));   // the words over a head
    CHECK(worldwindows::worldWindowOf(0x696D4C, words, tip));   // an actor's gauge
    CHECK(worldwindows::worldWindowOf(0x696068, words, 0));     // no tooltip now
    CHECK(!worldwindows::worldWindowOf(0x699248, words, tip));  // the menu: the interface's as ever
}

// 3.0.27-beta.43 (15 times in the last 400 reports' logs: «the game's window (class 0x69B048, 400x500) opened over the
// driver's panels at 968, 268 - moved to 752, 200»): the NPC's picture stays where its script puts it - drawn to stand
// on the screen's bottom edge, it hung in the air, cut at the waist, once moved off the driver's panels as a window is
TEST(world_windows_stay_where_the_game_puts_them) {
    CHECK(worldwindows::staysPut(worldwindows::kNpcPicture));
    CHECK(worldwindows::staysPut(0x69B048));
    CHECK(worldwindows::staysPut(0x696D4C));   // an actor's gauge
    CHECK(worldwindows::staysPut(0x69673C));   // a shop's sign
    CHECK(!worldwindows::staysPut(0x699248));  // the menu: moved off them as it opens
    CHECK(!worldwindows::staysPut(0));
}
