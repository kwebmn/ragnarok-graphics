#include "core/hud_tip.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace uagfx::hudtip {
namespace {
constexpr float kSide = 11, kEdge = 5, kLineH = 17, kPx = 13, kApart = 6;  // the concept's, at scale 1
}

Tip of(const std::vector<std::string>& lines, float scale, bool bold) {
    Tip t;
    t.scale = scale > 0 ? scale : 1.0f;
    if (lines.empty()) return t;
    const float s = t.scale;
    float widest = 0;
    for (const std::string& words : lines) {
        const bool name = t.lines.empty();
        Line l;
        l.text = words;
        l.rgb = name ? kName : kMore;
        l.px = kPx * s;
        l.bold = name || bold;
        l.box = panel::Box{kSide * s, (kEdge + kLineH * float(t.lines.size())) * s,
                           panel::wordsWidth(words, l.px, l.bold), kLineH * s};
        widest = std::max(widest, l.box.w);
        t.lines.push_back(std::move(l));
    }
    t.box.w = std::ceil(widest + 2 * kSide * s);
    t.box.h = std::ceil((2 * kEdge + kLineH * float(lines.size())) * s);
    return t;
}

void keep(Tip& tip, const panel::Box& by, int targetW, int targetH) {
    panel::Box& b = tip.box;
    const float left = by.x - (b.x + b.w), below = b.y - (by.y + by.h);
    if (left >= 0 && b.x < 0) b.x = by.x + by.w + left;
    if (below >= 0 && b.y + b.h > float(targetH)) b.y = by.y - below - b.h;
    b.x = std::clamp(b.x, 0.0f, std::max(0.0f, float(targetW) - b.w));
    b.y = std::clamp(b.y, 0.0f, std::max(0.0f, float(targetH) - b.h));
}

void under(Tip& tip, const panel::Box& by, float x, int targetW, int targetH) {
    tip.box.x = x, tip.box.y = by.y + by.h + kApart * tip.scale;
    keep(tip, by, targetW, targetH);
}

}  // namespace uagfx::hudtip
