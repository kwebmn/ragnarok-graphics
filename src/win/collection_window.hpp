#pragma once
#include <windows.h>

#include <vector>

#include "win/pad_panels.hpp"

namespace uagfx::win::collectionwin {

// 3.0.25-beta.22 (RO Classic+ 3 and 4 - the owner 10.12 «1, 3,4,5,6,7,8,9»): «Колекція» - the cards and the pets the
// account ever held out of all the server has, the character's kills (win/collection_watch, core/collection_book) - a
// card at the top middle while [interface] collection is on: its tabs, kRows rows, the wheel or ▲ ▼ scroll them; its ✕
// or Esc closes it. Opened by its icon on the character block, its key (Ctrl+L at first) or the pad's tile. Drawn by
// uaUI, passive: its boxes this part's. On the game's thread.
void frame(HWND game, bool on, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool key(UINT m, WPARAM wp, LPARAM lp);  // Esc while it is open
bool isOpen();
void toggle(const char* why);
std::vector<padpanels::Button> padButtons();  // its ✕, tabs, ▲ ▼ for the controller

}  // namespace uagfx::win::collectionwin
