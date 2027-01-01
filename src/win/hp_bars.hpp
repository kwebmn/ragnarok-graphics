#pragma once
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/config_choices.hpp"
#include "core/head_bars.hpp"

namespace uagfx::win::hpbarswin {

// 3.0.29-beta.62 (the owner 31.12 «возможно надо подумать как сделать эту полоску более красивее но под стиль старой»):
// [interface] hp_bars - the game's HP gauges under the characters (yours, the homunculus', the mercenary's, the
// party's) drawn anew in their own places (core/hp_bar): uaUI's world layer, under the windows. The game reckons the
// places itself each frame, in the 3D view too. The game's thread.
void frame(HpBars look, const headbars::Switches& on, double k, int targetWidth, int targetHeight);
// Within the game's draw of its windows (win/windows_draw): each shown gauge noted - its place, its numbers - and held
// out of that draw (its shown flag at 0, kept in `held` to put back). Their boxes: the cast's gauges under them stand
// by them (core/gauge_scale)
std::vector<std::array<int, 4>> take(std::vector<std::pair<uint32_t, int32_t>>& held);

}  // namespace uagfx::win::hpbarswin
