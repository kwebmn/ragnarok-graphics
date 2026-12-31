#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/game_window.hpp"

namespace uagfx::roext {

// 3.0.1-beta.8 (our own libraries in place of the client's old ones, step 4): ROExt's work - the client's 8.7 KB
// dinput8.dll, which Windows' DirectInput loads from the game's folder - in the driver (win/roext.cpp): the game's
// mouse buttons and keys, its CPU behind other windows, its text's code page (its window: core/game_window since
// 3.0.29-beta.33). The installer moves dinput8.dll aside and brings dinput8.ini's settings into uaro-graphics.ini.
struct Settings {  // the defaults: the uaRO client's own dinput8.ini
    bool mouseButtons = false;  // the 3rd-5th mouse buttons as F24, F23, F22 (bindable in the game)
    bool altF4 = false;         // Alt+F4 as F4 in the game, Alt+Print Screen closes it
    bool minimizeKey = false;   // Ctrl+W minimizes the game
    int freeCpu = 4;            // ms waiting for input while the window is behind and has nothing to do; 0 none
    int codePage = -1;          // the game's text's code page; -1 Windows' own, 65001 UTF-8
};

// dinput8.ini as ROExt reads it (GetPrivateProfileInt in [ROExt], its own defaults for a key not there: its mouse
// buttons on, AutoFreeCPU 250 ms), the width rounded up to 4 as ROExt does
Settings fromDinput8Ini(const std::string& text);
gamewindow::Settings windowFromDinput8Ini(const std::string& text);
// uaro-graphics.ini's [roext] keys and values for them
std::vector<std::pair<std::string, std::string>> iniValues(const Settings& s);

// A message as the game takes it from its queue (PeekMessageA)
struct Message {
    uint32_t message;
    uint32_t wParam;
    int32_t lParam;
};
// As ROExt changes it: the mouse buttons, Alt+F4, Ctrl+W; false - dropped (Scroll Lock's keys, always)
bool transform(Message& m, const Settings& s, bool ctrlDown);

// ROExt's AutoFreeCPU: how long the game waits for input now, its queue empty - `freeCpu` ms behind another window, 0
// in front (`front`). 3.0.27-beta.69: 0 while a map loads, whose some 101 pictures each empty the queue.
int freeCpuMs(int freeCpu, bool front, bool loading);

}  // namespace uagfx::roext
