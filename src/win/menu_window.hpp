#pragma once
#include <windows.h>

#include <cstdint>

#include "core/menu_window.hpp"

namespace uagfx::win {
struct LiveCard;
}

namespace uagfx::win::menuwin {

// 3.0.11-beta.140 (the owner «давай» to the first of the game's windows not redrawn yet): [interface] menu - the game's
// menu and its death screen redrawn (core/menu_window, uikit/menu_live): Esc while alive opens UI window 0x30
// (g_windowMgr + 0xD8, its class's vtable 0x699248, SendMsg FUN_0047d550), the death 0x13 (+0xDC, 0x6992E0,
// FUN_0047d9f0) - or 0x88 with a Token of Siegfried (item 7621) in the bag (+0x218, 0x69A8E8, FUN_0049b990). The
// game's window stays made, its shown flag held at 0; our buttons press its own (message 6 with the button's id) - the
// game does what its own did (the game mode's 0x1B restart: 0 the save point, 1 character select; 0x65 the exit; 0x10A
// the token's revival) and deletes its window. Esc stays the game's (it closes its window, or opens it). On the game's
// thread.
// `hits`: 3.0.11-beta.277, [interface] death_recap - the last hits on the death screen
void frame(HWND game, bool on, bool hits, double k, int targetWidth, int targetHeight);
LiveCard& card();
// 3.0.29-beta.70: a packet of the server's as the game reads it - raised on the spot, the death's window is closed
void packet(uint16_t id, const uint8_t* packet);
bool shown();                            // the pad: dead and it is closed - B asks for it again
bool key(UINT m, WPARAM wp, LPARAM lp);  // ↑ ↓ choose, Enter presses - while it shows
void beforeGameDraw();                   // its game's window hidden
// 3.0.18-beta.121 (the concept «Ігровий інтерфейс»): one of ours pressed in the menu (Settings, Layout, Test, Report),
// once; Back - none
uagfx::menuwin::Action takeAsk();
// Played with the controller: the D-pad chooses, A presses, B «Повернутися до гри»
enum class PadCommand : uint8_t { Up, Down, Press, Back };
void padCommand(PadCommand c);

}  // namespace uagfx::win::menuwin
