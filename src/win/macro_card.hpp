#pragma once
#include <windows.h>

namespace uagfx::win {
struct LiveCard;
}

namespace uagfx::win::macrocardwin {

// 3.0.11-beta.169 (task 8 of the remaining windows: the chat's macros): [interface] macros - the game's macro window
// (Alt+M; UI window 0x56 at g_windowMgr + 0x1A8, class 0x69C288, SendMsg FUN_004534c0) as a card (core/macro_card):
// its ten fields (+0x64 on: an edit control each - its words FUN_00443300) shown as they are, a click giving that field
// the keys (the manager's SetFocus FUN_004ce510), kept by its Enter (message 0: FUN_00453a10 writes them) before its
// close (✕, 6 / 0x87); the game's window moved off the screen (its fields keep the keys). On the game's thread.
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
bool close();  // Esc: its close
void beforeGameDraw();
LiveCard& card();

}  // namespace uagfx::win::macrocardwin
