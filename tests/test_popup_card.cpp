// 3.0.11-beta.211 (the tester: «меню взаємодії з іншим гравцем - в старому стилі»): the game's popup menu (UI window
// 0x12: a player's, a chat room member's, a guild member's) as a card (core/popup_card) - its items as the game keeps
// them (each twice, a half row each; a separator once), the number the game's own click gives its owner
#include <string>
#include <vector>

#include "core/popup_card.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

const std::string kSep = "---";

std::vector<std::string> raw() {
    return {"Deal", "Deal", "Chat", "Chat", kSep, "Friend", "Friend", kSep, "Block", "Block"};
}

}  // namespace

// Each item once, the separators kept apart
TEST(popup_card_items) {
    const std::vector<popupcard::Item> it = popupcard::items(raw(), kSep);
    CHECK_EQ(int(it.size()), 6);
    CHECK(it[0].text == "Deal" && !it[0].separator);
    CHECK(it[2].separator && it[3].text == "Friend" && it[4].separator && it[5].text == "Block");
    CHECK(popupcard::items({}, kSep).empty());
    const std::vector<popupcard::Item> odd = popupcard::items({"A", "A", "B"}, kSep);  // a lone last one still shown
    CHECK_EQ(int(odd.size()), 2);
}

// The number the game's click gives: the item's among the items (the separators not counted); none for a separator
TEST(popup_card_pick_numbers) {
    const std::vector<popupcard::Item> it = popupcard::items(raw(), kSep);
    CHECK_EQ(popupcard::pickNumber(it, 0), 0);
    CHECK_EQ(popupcard::pickNumber(it, 1), 1);
    CHECK_EQ(popupcard::pickNumber(it, 2), -1);
    CHECK_EQ(popupcard::pickNumber(it, 3), 2);
    CHECK_EQ(popupcard::pickNumber(it, 5), 3);
    CHECK_EQ(popupcard::pickNumber(it, 9), -1);
}

// 3.0.16-beta.17 (the tester: the pet's menu «без укр перекладу»): the game's pet lines in the player's language
TEST(popup_card_the_pets_menu_translated) {
    CHECK(popupcard::translated("Feed Pet", settings::Lang::Uk) == "Нагодувати");
    CHECK(popupcard::translated("Check the Pet Status", settings::Lang::Ru) == "Состояние питомца");
    CHECK(popupcard::translated("Feed Pet", settings::Lang::En) == "Feed Pet");
    CHECK(popupcard::translated("Trade", settings::Lang::Uk) == "Trade");
}
