#pragma once
#include <windows.h>

#include "core/mouse_button.hpp"
#include "core/window_drag.hpp"
#include "pad/win/remote.hpp"

namespace uagfx::win {

inline bool buttonsSwapped() { return GetSystemMetrics(SM_SWAPBUTTON) != 0; }

// The logical left (or right) button held by the hand alone
inline bool handHolds(bool left = true) {
    return GetAsyncKeyState(mousebutton::deviceLeft(left, buttonsSwapped()) ? VK_LBUTTON : VK_RBUTTON) < 0;
}

// ... or by the MCP's mouse, given to the game from inside. 3.0.27-beta.82 (F196, the live check of .81: an MCP drag on
// the head of «Settings» left the window where it was): every drag asks here. The windows' sizes (3.0.24-beta.49) and
// the parts' places (3.0.26-beta.11) counted the MCP's button each by itself; a window moved by its head, a skill
// pulled off a card and the reference's maps knew the hand's alone
inline bool buttonHeld(bool left = true) {
    const uapad::remote::Mouse r = uapad::remote::mouse();
    return mousebutton::held(handHolds(left), r.on, r.buttons, left, buttonsSwapped());
}

// 3.0.29-beta.52: in each frame of a window things are dragged out of - one whose button came up outside the game's
// window given up (core/window_drag lost), the places lit for it dark again
inline void giveUpLost(windrag::Press& p) {
    const bool dragged = p.dragging;
    if (windrag::lost(p, buttonHeld(), GetTickCount64()) && dragged) windrag::clear();
}

}  // namespace uagfx::win
