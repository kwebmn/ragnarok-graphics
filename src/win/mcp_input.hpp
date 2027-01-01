#pragma once
#include <windows.h>

#include <string>

#include "core/mcp.hpp"

namespace uagfx::win::mcpinput {

// 3.0.22-beta.35 (the owner 20.11: «проверяй» - the login's cards, the game's windows): the MCP's keys and clicks, run
// on the MCP server's thread - the game's frames go on meanwhile and see the key held, the cursor moved, the button
// pressed. 3.0.22-beta.37 (the owner: «я хочу чтобы клиент мог работать в фоне, когда ты проверки делаешь»): given
// from inside the game - the window's messages, its cursor and buttons through its DirectInput mouse, Ctrl, Shift,
// Alt as it asks them (pad/win/remote) - its window behind others too; real input (SendInput, the game in front) only
// where the game's mouse is not read through uaRO Pad.

struct Game {
    HWND window = nullptr;
    int width = 0, height = 0;  // the game's own picture - its cursor's pixels
};

// "" - the game's window shown and in front (real input's need); else why not
std::string ready(HWND window);
// The key with its modifiers pressed and let go, held for a few frames; 3.0.29-beta.67: or holdMs (0: not said)
mcp::CallResult key(const Game& g, const mcp::KeyCombo& k, int holdMs, const std::string& words);
// The cursor at (x, y) of a screenshot `width` wide, the button pressed and let go (twice for a double click); the
// cursor stays there. The answer tells where the game's own cursor went. Inside the game only: `shift` held with it
// (3.0.26-beta.10), the button held `holdMs` (3.0.29-beta.67; 0: not said)
mcp::CallResult click(const Game& g, double x, double y, int width, bool right, bool twice,
                      bool shift, int holdMs);
// 3.0.22-beta.40 (the owner: «навожу»): the game's cursor held at (x, y) of a screenshot `width` wide for `seconds`
// without a click - its tips shown; a key or a click ends it
mcp::CallResult hover(const Game& g, double x, double y, int width, int seconds);
// 3.0.24-beta.46 (the audit 28.11): the left button pressed at (x, y), the cursor led to (x2, y2) in steps, let go
// there - from inside the game only (its DirectInput mouse through uaRO Pad)
mcp::CallResult drag(const Game& g, double x, double y, double x2, double y2, int width);
// 3.0.24-beta.48: the wheel's notches at (x, y), Ctrl or Shift held for them when asked - from inside the game only.
// 3.0.29-beta.69: those no window of the driver's takes are the game's own (its camera: nearer, farther; with Shift its
// tilt), as the player's wheel
mcp::CallResult wheel(const Game& g, double x, double y, int width, int notches, bool ctrl, bool shift);
// 3.0.24-beta.53 (item 15): UTF-8 words typed as the game's characters (`codePage`) - its window's WM_CHAR each, as
// the keyboard's letters come after TranslateMessage; never an Enter (core/mcp checks it)
// 3.0.29-beta.48: told by a message of our own, a WM_CHAR from the window's procedure on (win/window_switch) - Windows
// reads a WM_CHAR posted by another thread by that thread's keyboard layout and gives it by the game's: «мікрофон»
// typed from an English one came as «i?e?ioii»
constexpr UINT kTyped = WM_APP + 0x3A8;
mcp::CallResult type(const Game& g, const std::string& utf8, unsigned codePage);
// 3.0.27-beta.86: a controller's `buttons` (uapad::PadButton) pressed and let go `times` in a row, each held `holdMs`;
// the controller stays plugged in for kPadStaysMs after it
constexpr unsigned kPadStaysMs = 15000;
mcp::CallResult pad(const Game& g, uint16_t buttons, int times, int holdMs, const std::string& words);
// Each frame on the game's thread: a hover whose time is up let go, the controller unplugged
void tick();

}  // namespace uagfx::win::mcpinput
