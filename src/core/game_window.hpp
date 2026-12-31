#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace uagfx::gamewindow {

// 3.0.29-beta.33 (the owner: «мы можем как-то без слоя ROExt работать?»): the game's window as it is made - one place
// for its frame, place and size (win/window_mode createGameWindow), [display]'s keys. Till then they were [roext]'s, a
// hook of its own beside the DPI one: the two set the size one after the other (1920 x 1080 came out 1100 x 617).
struct Settings {  // the defaults: the uaRO client's own dinput8.ini
    bool lock = true;    // [display] window_lock: borderless, held in place
    bool onTop = false;  // window_on_top: above the other windows
    // window_x, window_y, game_width, game_height: the picture's size at that place when both sizes are set, else over
    // the screen's work area (locked) or as the game asks
    int x = 0, y = 0, width = 1600, height = 863;
    bool sized() const { return width > 0 && height > 0; }
};

// The keys: [display]'s, and what they were in [roext] before 3.0.29-beta.33
struct Key {
    const char* name;
    const char* old;
};
constexpr Key kKeys[] = {{"window_lock", "window_lock"}, {"window_on_top", "window_on_top"},
                         {"window_x", "window_x"},       {"window_y", "window_y"},
                         {"game_width", "window_width"}, {"game_height", "window_height"}};

// [display]'s keys and values for them
std::vector<std::pair<std::string, std::string>> iniValues(const Settings& s);
// uaro-graphics.ini's text with [roext]'s window keys as [display]'s (one that is there already stays); no old key: as
// it was
std::string keysMoved(const std::string& ini);
// The other way: for a version before 3.0.29-beta.33 put back over this one
std::string keysBack(const std::string& ini);

// The game's main window as uaRO.exe makes it (windowed or full screen; ROExt's test)
bool isGameWindow(uint32_t exStyle, uint32_t style, bool parent, bool menu, bool param);

struct Plan {
    uint32_t style = 0, exStyle = 0;
    bool place = false;  // false: the game's own place and size
    int x = 0, y = 0, width = 0, height = 0;
};
// Its style: borderless when locked, else captioned
uint32_t styleOf(const Settings& s);
// Both sizes set: that client size at its place (the frame of `frameWidth` x `frameHeight` around it), locked or not;
// else locked: over `workArea` (left, top, right, bottom); else the game's own
Plan plan(const Settings& s, const int workArea[4], int frameWidth, int frameHeight);

}  // namespace uagfx::gamewindow
