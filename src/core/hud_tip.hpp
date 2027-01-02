#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/window_panel.hpp"

// 3.0.29-beta.86 (seen live 2.01.2027: the folded character block's words lay under the mercenary's block): what a
// panel says of the thing pointed at. There is one pointer, so there is one tip for all the panels, over everything
// (win/hud_tip) - drawn in its panel's own document it was under whatever stood where it opened: another panel, the
// chat, a window
namespace uagfx::hudtip {

constexpr uint32_t kName = 0xECEFF5, kMore = 0x9AA3B5;  // the first line's colour, the others'

struct Line {
    panel::Box box;  // in the tip's
    std::string text;
    uint32_t rgb = kMore;
    float px = 13;
    bool bold = false;
};
struct Tip {
    panel::Box box;  // in the picture's pixels
    std::vector<Line> lines;
    float scale = 1;
};

// A name and what is said under it, the box round them (at the picture's corner); `bold`: every line, not only the name
Tip of(const std::vector<std::string>& lines, float scale, bool bold = false);

// A tip left of its panel `by` or under it put on the other side, as far from it, where the picture has no room for it;
// whole in the picture (a panel stands where the player put it: at any edge)
void keep(Tip& tip, const panel::Box& by, int targetW, int targetH);
// From `x` on under its panel, kept so
void under(Tip& tip, const panel::Box& by, float x, int targetW, int targetH);

}  // namespace uagfx::hudtip
