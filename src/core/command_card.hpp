#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace uagfx::commandcard {

// 3.0.11-beta.206 (the tester's third list: «alt j - command list в старому стилі» - the game's command list, its
// Alt+Y): the game's command window (UI window 0x70) as a card in style A at the screen's middle - its three lists on
// tabs, two columns: the switches (/battlemode, /noctrl ... with their state, the game's on/off), the commands (/sit,
// /where ...) and the windows by their Alt keys; a click does what the game's click does. The parts that need no
// Windows; the window win/command_window.

struct Entry {
    std::string text;  // UTF-8: the game's command, or a window's name
    int code = 0;      // the game's command code (mode message 0x2F), or a window's key (Alt+)
    int state = -1;    // a switch's: 1 on, 0 off; -1 none
};
// Each entry's state from the game's pairs {state, code} (its switches' list)
void markStates(std::vector<Entry>& entries, const std::vector<std::pair<int, int>>& states);
std::string keyName(int vk);  // «Alt+C»; "" for a key not a letter

// The card's height with its longest list of `most` entries (the theme's .cw: two a row): its place is worked out by
// it, the same on each of its tabs
int heightOf(size_t most, float scale);

}  // namespace uagfx::commandcard
