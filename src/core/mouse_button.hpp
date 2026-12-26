#pragma once
#include <cstdint>

namespace uagfx::mousebutton {

// 3.0.27-beta.82 (F196). Windows may swap the mouse's buttons for the left-handed: the logical left one, which the
// messages name, is the device's right one then; GetAsyncKeyState and the MCP's mouse (pad/win/remote.hpp) both count
// the device's own.
constexpr bool deviceLeft(bool left, bool swapped) { return left != swapped; }

// Whether a logical button is held: by the hand (`hand` - what GetAsyncKeyState tells of its device's one), or by the
// MCP's mouse given to the game from inside (`buttons`: 1 the device's left one, 2 its right one).
constexpr bool held(bool hand, bool remote, uint8_t buttons, bool left, bool swapped) {
    return hand || (remote && (buttons & (deviceLeft(left, swapped) ? 1 : 2)) != 0);
}

}  // namespace uagfx::mousebutton
