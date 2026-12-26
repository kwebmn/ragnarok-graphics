// 3.0.11-beta.208 (the tester's third list: «alt c - вже створений чат - в старому стилі»): the game's chat room window
// (UI window 0x1C) in our look (win/room_window) - where it stands
#include "core/room_card.hpp"
#include "test.hpp"

using namespace uagfx;

// At the picture's left, a sixth down, by its real size (3.0.27-beta.85): the whole of it inside
TEST(room_card_place_at_the_left) {
    const auto at = [](int w, int h) { return roomcard::place(w, h, 0, 0, 0, 0, 2244, 1264, 1.0f); };
    CHECK(at(1140, 590).x == 24 && at(1140, 590).y == 202);
    CHECK(at(1140, 1200).x == 24 && at(1140, 1200).y == 64);
    CHECK(at(2230, 590).x == 14 && at(2230, 590).y == 202);
    CHECK(at(3000, 2000).x == 0 && at(3000, 2000).y == 0);
    CHECK_EQ(roomcard::place(1140, 590, 0, 0, 0, 0, 2244, 1264, 1.75f).x, 42);
}

// 3.0.24-beta.67 (the full check 29.11: the room's window over the character's block at the top left on both PCs; the
// owner: «реши»): a window that would stand over the block goes right of it when it fits before the screen's edge,
// else under it; no block (not shown) or no overlap - its place as it was
TEST(room_card_beside_the_character_block) {
    const cardplace::At desktop = roomcard::place(1140, 590, 0, 0, 521, 465, 2244, 1264, 1.0f);  // 29.11
    CHECK(desktop.x == 533 && desktop.y == 202);
    const cardplace::At narrow = roomcard::place(900, 300, 0, 0, 300, 250, 1024, 576, 1.0f);  // no room on the right
    CHECK(narrow.x == 24 && narrow.y == 262);
    const cardplace::At low = roomcard::place(900, 400, 0, 0, 300, 250, 1024, 576, 1.0f);  // nor under it
    CHECK(low.x == 24 && low.y == 176);
    const cardplace::At large = roomcard::place(1140, 590, 0, 0, 521, 465, 3840, 2160, 2.0f);
    CHECK(large.x == 545 && large.y == 345);
    // not over it: the block under the window, over it, at its left, at its right, not shown
    const auto apart = [](int bx, int by, int bw, int bh) {
        const cardplace::At at = roomcard::place(600, 300, bx, by, bw, bh, 2244, 1264, 1.0f);
        return at.x == 24 && at.y == 202;
    };
    CHECK(apart(0, 700, 521, 465));
    CHECK(apart(0, 0, 521, 200));
    CHECK(apart(0, 150, 20, 465));
    CHECK(apart(700, 150, 521, 465));
    CHECK(apart(100, 300, 0, 0));
}
