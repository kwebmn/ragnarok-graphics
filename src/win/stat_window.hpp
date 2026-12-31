#pragma once
#include <windows.h>

#include <cstdint>

namespace uagfx::win {
struct PlacedWindow;
}

namespace uagfx::win::statswin {

// 3.0.11-beta.42 (stage 8 of the new interface, its windows; the owner: «делай окна»): [interface] status -
// «Характеристики» (Alt+A) redrawn (core/stat_window) while the game's own is open: the game's window (UI window 0xB,
// g_windowMgr + 0x80, its class's vtable 0x698700) stays made, its shown flag held at 0; Alt+A and the character
// block's button open and close it as before. The numbers the session's (core/char_status); a «+» asks as its own
// does (FUN_004722a0: the game mode's message 0x20 with the stat, 13 STR .. 18 LUK, and 1). Its place kept in
// uaro-graphics\stats-state.txt. On the game's thread.
void frame(HWND game, bool on, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
void beforeGameDraw();   // just before the game draws its windows (win/windows_draw): its own one hidden
PlacedWindow& window();  // what the windows' stack asks (win/windows_table)

// 3.0.11-beta.92 (the concept «Контроллер в интерфейсе uaRO», stage 6): played with the controller - the D-pad
// chooses a stat (its «+» lit, the line saying what a point gives), A adds a point (the game's own message 0x20), B
// closes; 3.0.11-beta.296: LB / RB the tabs; in «Планування» up and down its rows (the level, the stats, the ASPD
// aimed at), left and right less or more, Y the plan reset; in «Довідка» left and right the class
enum class PadCommand : uint8_t { Up, Down, Raise, Close, Left, Right, TabBack, TabOn, Reset };
void padCommand(PadCommand c);

}  // namespace uagfx::win::statswin
