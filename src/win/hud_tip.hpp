#pragma once
#include "core/hud_tip.hpp"

namespace uagfx::win::hudtipwin {

// 3.0.29-beta.86: what a panel says of the thing pointed at, over every panel and window of ours - said in each frame
// it is to be seen, inside the part's own frame(); in a frame nobody says anything it is gone (uaui::end)
void say(const hudtip::Tip& tip);

}  // namespace uagfx::win::hudtipwin
