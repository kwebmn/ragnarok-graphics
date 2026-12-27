#pragma once
#include <windows.h>

#include <string>
#include <vector>

#include "core/frame.hpp"
#include "win/pad_panels.hpp"

namespace uagfx {
struct Config;
}
namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::nextstepwin {

// 3.0.27-beta.89 (the owner 27.12): [interface] next_step - «Что дальше», the newcomer's card (core/next_step): one
// step at a time under the minimap, its button showing the way (win/minimap_proto's, on the ground too) or opening the
// window the step is about. A window of the stack besides (winstack::Win::NextStep): the first question - whether one
// has played before - and the choice of a first profession. On the game's thread.
void frame(HWND game, bool on, const Config& config, const std::string& iniPath, double k, int targetWidth,
           int targetHeight);
bool leading();  // the way on the ground is the card's now: the tracker does not tell it twice

// The card's buttons for the controller (win/pad_panels); none while there is no card
bool cardShown();
std::vector<padpanels::Button> padButtons();

// The window (win/window_stack)
bool shown();
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool box(int& x, int& y, int& w, int& h);
bool close();  // «Решу позже», or the question put off till the next time in the world

}  // namespace uagfx::win::nextstepwin
