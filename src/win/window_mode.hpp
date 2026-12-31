#pragma once
#include <windows.h>

#include "core/config.hpp"

namespace uagfx::win {

// [display] mode (core/window_plan.hpp): leave the game's window as it is, make it borderless over the chosen
// monitor (the monitor's mode never changes), or a normal window of window_width x window_height (0 = the game's
// size), centred on that monitor.
void applyWindowMode(HWND hwnd, const Config& config, bool gameFullscreen, int gameWidth, int gameHeight);
// 3.0.29-beta.32: while the game's aware window ([display] dpi_aware) is made in window mode - its place and outer size
// in the monitor's pixels for a client of clientW x clientH points; false, nothing changed: it is made in points
bool awarePlace(int clientW, int clientH, DWORD style, DWORD ex, int& x, int& y, int& w, int& h);

// The game's window black until the renderer shows its first picture. In full screen the client makes its window
// 640x480 with a white background, maximises it and only then creates DirectDraw (registry.md section 2): while the
// renderer starts - its own process, DLSS - nothing repaints it, and the screen stayed black with the white 640x480
// area in its middle (0.10.2: "a white square the size of the login form"). Called at DirectDrawCreateEx, on the
// thread that made the window.
void blackenGameWindow();

// 3.0.11-beta.94 (R-KMG8GE, R-3S33MK: placed at 3840x2160 real pixels, the window 3839x2159 some 40 ms later on every
// start at 175 % - Windows composes the picture with the desktop): the game's own calls that place its window (its
// imports of ShowWindow, SetWindowPos and MoveWindow) told with the uaRO.exe place they come from and the window's real
// size after, the first dozen. In DllMain, before the game makes its window.
void installWindowTrace();

// 3.0.11-beta.292: the game's window's DPI awareness as words for the log ("unaware", "per-monitor aware", ...);
// 3.0.21-beta.16: its [display] dpi_aware (the window made per-monitor aware) removed - no change felt
const char* windowDpiAwareness(HWND hwnd);
// 3.0.22-beta.6 (idea 10, core/dpi_aware; the 3.0.11-beta.292 trial back): [display] dpi_aware - the game's window
// made under a per-monitor DPI aware (v2) context, its creation alone, where it is wanted: Windows keeps its size in
// real pixels (no 3839x2159 at 175 %, no composition) while the game's thread, unaware, is told the scaled sizes as
// before; the window's procedure runs in real pixels. In DllMain after installRoext (its hook is wrapped).
void installDpiAware();

// The calling thread's biggest visible top-level window - the game's (the IME's windows are small or hidden) -
// or null. Part 4: RTX Remix's device is made on it when the renderer starts.
HWND findGameWindow();

}  // namespace uagfx::win
