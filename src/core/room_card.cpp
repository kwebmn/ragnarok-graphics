#include "core/room_card.hpp"

#include <cmath>

namespace uagfx::roomcard {

cardplace::At place(int w, int h, int bx, int by, int bw, int bh, int targetW, int targetH, float scale) {
    const float s = scale > 0 ? scale : 1.0f;
    const auto whole = [&](int x, int y) { return cardplace::inside(x, y, w, h, targetW, targetH); };
    const cardplace::At at = whole(int(24 * s), int(float(targetH) * 0.16f));
    const bool over = bw > 0 && bh > 0 && at.x < bx + bw && at.x + w > bx && at.y < by + bh && at.y + h > by;
    if (!over) return at;
    const int gap = int(std::lround(12.0f * s)), right = bx + bw + gap;
    return right + w <= targetW ? whole(right, at.y) : whole(at.x, by + bh + gap);
}

}  // namespace uagfx::roomcard
