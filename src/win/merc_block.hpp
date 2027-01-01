#pragma once
#include <windows.h>

namespace uagfx::win::mercblockwin {

// 3.0.11-beta.216 (the owner: «в интерфейсе нету управления наемниками»): the hired mercenary's block (core/merc_block)
// under the party's panel, or the character block - shown while one is hired (the game's flag 0x772F64 and a
// mercenary's class); a click opens or closes its window (win/companion_window) as Ctrl+R does (uaRO.exe FUN_004d96e0:
// DeleteWindow 0x84, else MakeWindow 0x84). Under the same [interface] merc. On the game's thread.
bool hired();
bool toggle();
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);

}  // namespace uagfx::win::mercblockwin
