#pragma once
#include <windows.h>

#include <string>

#include "core/config_choices.hpp"

namespace uagfx {
class FrameRecord;
}
namespace uagfx::gpu {
class Renderer;
}
namespace uagfx::win {
class WindowSwitch;
}

// 3.0.29-beta.50 (the code audit's task 15): the parts of the driver's interface - the panels, the windows, the marks
// on the ground -, one list of them. A present lays each out in turn (its frame, timed by its name: the log's «the
// driver's parts»), the scene's end draws what stands under the game's own windows, between them and over them
// (win/context drawInterface). A new part: its row in interface_parts.cpp.
namespace uagfx::win::interfaceparts {

// What a present hands to its parts
struct Frame {
    HWND window;
    const Config& ui;      // the interface's settings - under Pause the old client's
    const Config& config;  // the file's
    const EffectSettings& effects;
    gpu::Renderer& renderer;
    const std::string& map;
    const std::string& iniPath;
    unsigned settingsReads;  // how many times the file has been read
    bool foreground;
    unsigned codePage;  // the game's words'
    double k;           // the target's pixels a game's one, the target's size
    int width, height;
};
void frame(const Frame& f);

void drawPanels(FrameRecord& record, gpu::Renderer& renderer);   // under the NPC's picture and the windows
void drawWindows(FrameRecord& record, gpu::Renderer& renderer);  // under the game's own windows and its cursor
void drawOver(FrameRecord& record, gpu::Renderer& renderer, WindowSwitch& windows);  // over all of them

// 3.0.25-beta.7 (the seasons page's 26-27): a part of the winter's interface - [effects] seasons and its own box,
// December to February («Season» → «Winter»: on any day)
bool winter(const EffectSettings& effects, bool part);

}  // namespace uagfx::win::interfaceparts
