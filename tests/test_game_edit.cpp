// 3.0.25-beta.18 (R-U5M8GQ «ставить рандомно або 1 зені або 10 зені»): the game's edit fields' own SetText
#include "core/game_edit.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(game_edit_set_text_by_the_fields_own_class) {
    CHECK(gameedit::setTextFor(0x4431C0) == 0x4431C0);  // the trade window's zeny field, the chat's words
    CHECK(gameedit::setTextFor(0x446210) == 0x446210);  // the chat's name field
    CHECK(gameedit::setTextFor(0x444070) == 0);         // another slot: not a field known
    CHECK(gameedit::setTextFor(0) == 0);
}
