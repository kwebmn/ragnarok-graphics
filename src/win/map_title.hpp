#pragma once

#include "core/config_choices.hpp"

namespace uagfx::win::maptitlewin {

// 3.0.29-beta.62 (the owner: «когда заходишь на карту там по центру вверху пишется на какую карту ты зашел»):
// [interface] map_title - the place's name at the top of the screen for four seconds on entering it (core/map_title),
// with the levels of its monsters from the reference; in the world's layer: under the panels and the windows, and the
// mouse goes through it. `moves`: [interface] animations. Each frame, on the game's thread.
void frame(MapTitleLook look, bool moves, double k, int targetWidth, int targetHeight);

}  // namespace uagfx::win::maptitlewin
