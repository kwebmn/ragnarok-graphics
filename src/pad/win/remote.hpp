#pragma once
#include <cstdint>

#include "pad/core/logic/pad.hpp"

namespace uapad::remote {

// 3.0.22-beta.37 (the owner 20.11: «я хочу чтобы клиент мог работать в фоне, когда ты проверки делаешь, чтобы не
// ставить его на передний план»): the MCP's input given to the game from inside - the game's cursor driven to a point
// and its buttons through its DirectInput mouse (made up while the window is behind others and the device is not the
// game's), Ctrl, Shift and Alt as the game asks GetAsyncKeyState; the player's own mouse and keyboard untouched. Set
// from the MCP server's thread, read on the game's.

struct Mouse {
    bool on = false;
    int x = 0, y = 0;     // the game thread's client points (GetClientRect there)
    uint8_t buttons = 0;  // the device's: 1 left, 2 right
};
void setMouse(const Mouse& m);
// A press of it to come, before its window message; a part of the driver's took it (bit i: the device's button i) -
// that one is not among mouse()'s buttons (uapad::RemotePress)
void press();
void claim(uint8_t buttons);
Mouse mouse();
// 3.0.29-beta.69 (the 3D view's distance could not be checked: WM_MOUSEWHEEL reaches the driver's own windows alone,
// the game counts its device's): the wheel's notches for the game while that mouse is on, + away from the hand, - to
// it; given one a poll. A notch a part of the driver's took by its message is not for the game
void turnWheel(int notches);
int takeWheel();        // the next one: 1, -1 or 0
int dropWheel();        // those not given yet, let go; how many
void noteWheelTaken();  // a part took its message
bool wheelTaken();      // ... since this was asked last

void setMods(bool ctrl, bool shift, bool alt);
// 3.0.27-beta.86: the key pressed with them, while it is held (0 none) - a window the arrows walk asks Windows whether
// the one it was told of is still down (win/key_nav): it was not, and the press was lost
void setKey(int vk);
int key();
bool down(int vk);  // the held key; VK_CONTROL, VK_SHIFT, VK_MENU and their left and right ones

// 3.0.27-beta.86: a controller of the MCP's (its `pad`), beside the player's own; connected false - none
void setPad(const PadState& p);
PadState pad();
void notePadRead();  // the pad's part has read it
bool padRead();      // ... since this was asked last

// The game's mouse device polled through the pad's wrapper (its GetDeviceState) - the MCP's mouse can work
void notePolled();
bool polled();

}  // namespace uapad::remote
