#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/window_panel.hpp"

namespace uagfx::pickcard {

// 3.0.11-beta.157 (task 7 of the remaining windows): the game's «choose a thing» windows - the magnifier's list of
// things not known yet (UI window 0x49) and a card's list of the things it goes into (0x4A) - as one card in style A:
// its title and a line under it, a row a thing (its icon, its name), the chosen one outlined in gold, OK and cancel
// the game's own buttons. The parts that need no Windows; the window win/pick_card.
constexpr int kOkButton = 0x76, kCancelButton = 0x77;
struct Entry {
    std::string name;  // UTF-8
    int refine = 0;
    const panel::Picture* icon = nullptr;
    std::string inside;  // 3.0.18-beta.142: its cards and free slots, a forged one's maker ("" none)
    uint32_t info = 0;   // its ITEM_INFO in the game (its card)
    std::string colour = "#eef2f8";  // 3.0.18-beta.144: its name's (its element's)
};
// 3.0.11-beta.171 (the login concept): the row to press OK on at once - the only one; -1 when the player chooses
int autoChoice(size_t entries, int chosen);
// 3.0.24-beta.24 (the spec's «Вибір речі»: «значки и поиск по названию»): the rows a search keeps - by the name, any
// case (Cyrillic too; settings::foldCase), each its place in the game's list; "" all. A list of more than
// kSearchFrom rows has the search
constexpr size_t kSearchFrom = 6;
std::vector<int> shownOf(const std::vector<Entry>& entries, const std::string& search);
inline bool searchable(size_t entries) { return entries > kSearchFrom; }
// 3.0.24-beta.30: the pad's ↑ ↓ over the rows a search keeps - the next shown one after (dir > 0) or before the chosen
// (a hidden one chosen: the next shown that way; none: the first); the ends stay; -1 none shown
int stepShown(const std::vector<int>& shown, int selected, int dir);
// 3.0.29-beta.52: Enter presses its OK; `chatTakes` - the chat's line has the caret or words, Enter is its own
inline bool enterPicks(int chosen, bool typing, bool chatTakes) { return chosen >= 0 && !typing && !chatTakes; }

// 3.0.19-beta.1 (the testers: «тут код карти прописує, а встарому назви»): a Teleport / Warp Portal row naming a map
// (its code, «.gat» or not, any case) - the client's name for it (data\mapnametable.txt via refindex::mapNames: whole,
// a space after each comma) and the code (shown under it); a row naming no map known - as it is, no code
struct Place {
    std::string name, code;
};
Place placeOf(const std::map<std::string, std::string>& names, const std::string& row);

}  // namespace uagfx::pickcard
