#pragma once
#include <vector>

#include "core/config_choices.hpp"
#include "core/image.hpp"

namespace uagfx {

// What happens to the game's window when the first frame is shown.
enum class WindowAction {
    Leave,       // the window stays as the game (and ROExt) made it: the picture is shown 1:1
    Window,      // a normal window of window_width x window_height (0 = the game's size), centred on the monitor
    Borderless,  // a borderless window over the whole monitor (the monitor's mode never changes)
};

// [display] mode = auto follows the game (spec §4.1): DDSCL_FULLSCREEN becomes borderless, a windowed game keeps its
// window unless window_width / window_height ask for another size. window and borderless override the game.
WindowAction windowAction(const Config& config, bool gameFullscreen);

// 3.0.29-beta.31 (the owner: a check's game in a window «даже если выставлен на полный экран режим»): the client of
// [display] mode = window, in points - the size asked (0: none), else the game's own; a game drawn for the whole screen
// of a mon W x H monitor has no window that large with its frame: two thirds of the screen in its proportions
struct ClientSize {
    int width = 0, height = 0;
};
ClientSize windowClient(int askedW, int askedH, int gameW, int gameH, int monW, int monH);

// Where a width x height picture goes in an outWidth x outHeight window: as large as fits, shape kept, centred, on
// whole pixels. A fractional offset would make every output pixel sample between two source pixels.
Rect fitPicture(int width, int height, int outWidth, int outHeight);

// [display] monitor = N: 0 is the main monitor, then the others in Windows' order (1B review M9: EnumDisplayMonitors
// does not list the main one first). primary: a flag per monitor in enumeration order. Returns the enumeration index
// of monitor N, or -1 when there is no such monitor.
int monitorIndex(const std::vector<bool>& primary, int wanted);

}  // namespace uagfx
