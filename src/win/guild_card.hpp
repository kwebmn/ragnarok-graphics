#pragma once
#include <windows.h>

#include <cstddef>
#include <cstdint>

#include "win/placed_window.hpp"

namespace uagfx::win::guildcardwin {

// 3.0.11-beta.165 (task 6 of the remaining windows: the guild): [interface] guild - the game's guild window (Alt+G;
// each tab a window of its own: 0x3C-0x41 at g_windowMgr + 0x170 on, 4 apart) as one of ours: its tabs by what the
// game keeps (win/guild_facts) and what the server sent, its work by our own packets. The open tab's window is hidden,
// ✕ is its close (6 / 0x87). On the game's thread. 3.0.29-beta.58: a PlacedPart - its place kept in a file
PlacedWindow& window();
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
void beforeGameDraw();
bool key(UINT m, WPARAM wp, LPARAM lp);  // what is typed into its fields; Ctrl+F the members' search
// 3.0.22-beta.27: Alt+G with no guild (the game opens nothing) - how to join one and how to make one
bool altG(UINT m, WPARAM wp, LPARAM lp);
// 3.0.22-beta.26: A uses the chosen skill (writes to the chosen member), Y raises it, X carries it to the hotbar;
// Close: what lies open first, then the window
enum class PadCommand : uint8_t { Up, Down, TabBack, TabOn, Close, Use, Raise, Assign };
void padCommand(PadCommand c);

// 3.0.11-beta.220: the server's guild packets for its tabs (core guildtabs) - the packet tap; 3.0.22-beta.26: a skill
// used (0x011a: the war skills' block)
void packet(uint16_t id, const uint8_t* data, size_t size);

}  // namespace uagfx::win::guildcardwin
