#pragma once
#include <windows.h>

#include <cstdint>

#include "pad/win/game_window.hpp"

// 3.0.18-beta.167 (step 3, the shared layer): two lines nearly every redrawn window had its own copy of
namespace uagfx::win {

// A press, a release or a double click of a mouse button (37 copies before)
inline bool mouseButton(UINT m) {
    return m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDOWN ||
           m == WM_RBUTTONUP || m == WM_RBUTTONDBLCLK || m == WM_MBUTTONDOWN || m == WM_MBUTTONUP;
}

// A box of the target's pixels (x, y, w, h) in the game window's `client` pixels, a pixel larger right and down - the
// place the game's mouse is kept from (49 copies before)
inline RECT clientBox(const RECT& client, int targetW, int targetH, float x, float y, float w, float h) {
    return RECT{LONG(int64_t(x) * client.right / targetW), LONG(int64_t(y) * client.bottom / targetH),
                LONG(int64_t(x + w) * client.right / targetW + 1), LONG(int64_t(y + h) * client.bottom / targetH + 1)};
}

// A part's box (x, y, w, h of the target's pixels) kept from the game's mouse: a click there is the part's, not the
// world's (34 copies before). `all`: no click anywhere is the game's (a part dragged, its menu open). No target or
// window yet: as it was
inline void keepMouse(uapad::gamewindow::Blocker who, HWND game, int targetW, int targetH, float x, float y, float w,
                      float h, bool all = false) {
    RECT client{};
    if (targetW <= 0 || targetH <= 0 || !GetClientRect(game, &client)) return;
    const RECT r = clientBox(client, targetW, targetH, x, y, w, h);
    uapad::gamewindow::setBlocked(who, game, &r, all);
}

// ... given back: the part is not there
inline void freeMouse(uapad::gamewindow::Blocker who) {
    uapad::gamewindow::setBlocked(who, nullptr, nullptr, false);
}

// A point of the game's window (Windows' size of it: uaRO.exe is not DPI-aware) in the target's pixels
inline bool toTarget(HWND game, int targetW, int targetH, int x, int y, float& tx, float& ty) {
    RECT client{};
    if (!GetClientRect(game, &client) || client.right <= 0 || client.bottom <= 0) return false;
    tx = float(x) * float(targetW) / float(client.right);
    ty = float(y) * float(targetH) / float(client.bottom);
    return true;
}

}  // namespace uagfx::win
