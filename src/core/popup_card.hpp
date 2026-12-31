#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/settings/strings.hpp"

namespace uagfx::popupcard {

// 3.0.11-beta.211 (the tester: «меню взаємодії з іншим гравцем - в старому стилі»): the game's popup menu (UI window
// 0x12 - a player's in the world, a chat room member's, a guild member's) as a card in style A at the click: its
// items as the game keeps them (each pushed twice - a half row each - a separator once), a click giving its owner the
// number the game's own click gives (the item's among the items). The parts that need no Windows; the window
// win/popup_window.
struct Item {
    std::string text;  // UTF-8
    bool separator = false;
    bool operator==(const Item& o) const { return text == o.text && separator == o.separator; }
};
std::vector<Item> items(const std::vector<std::string>& raw, const std::string& separator);
int pickNumber(const std::vector<Item>& items, int row);  // -1: a separator or none
// 3.0.16-beta.17 (the tester: «контекстне меню [пета] без укр перекладу»): an item of the game's own English words in
// the player's language - the pet's menu (msgstringtable 593-597); any other as it is, and English as it is
std::string translated(const std::string& text, settings::Lang lang);

}  // namespace uagfx::popupcard
