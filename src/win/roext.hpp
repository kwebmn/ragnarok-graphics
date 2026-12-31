#pragma once
#include <windows.h>

namespace uagfx::win {

// 3.0.1-beta.8: ROExt's work (core/roext.hpp) at the driver's load, through uaRO.exe's import slots - when ROExt
// itself is gone: its dinput8.dll moved aside by the installer (uaro-graphics\original), [client] roext on, no ROExt
// the game loads from its folder. The game's window as ROExt made it (CreateWindowExA), its messages (PeekMessageA:
// the mouse buttons, Alt+F4, Ctrl+W, Scroll Lock, the wait behind other windows), its text's code page.
void installRoext();
// Whether it does ROExt's work (the game's window too, win/window_mode)
bool roextWorks();
// The game's window, on its thread: its messages are changed
void roextTakes(HWND game);
// Its lines for the driver's log, which opens later (at the driver's start: real_ddraw)
void logRoext();

}  // namespace uagfx::win
