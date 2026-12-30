#pragma once

#include <algorithm>
#include <cstdint>

// 3.0.29-beta.8, [effects] anime_drawn: how large a picture of the world is drawn anew (gpu/drawn_pictures.cpp), how
// wide its filter reaches and how many are made a frame.
namespace uagfx::drawnpic {

struct Plan {
    int width = 0, height = 0, levels = 1;
    float step = 1.0f;       // the filter's step, texels of the picture
    float stepLevel = 0.0f;  // the picture's level those are read from
    float ownLevel = 0.0f;   // ... and its finest strokes
    uint64_t texels = 0;     // of its first level
};

// A picture as it is, the largest halved down to `most` a side; one under 512 doubled up to it, so that its borders
// are as fine as the others'. The filter's width goes with the picture: a house's wall is one drawing at any size.
inline Plan planFor(int width, int height, int most) {
    Plan p;
    width = std::max(1, width);
    height = std::max(1, height);
    const int side = std::max(width, height);
    int shift = 0, up = 0;
    while ((side >> shift) > most) ++shift;
    while (!shift && (side << up) * 2 <= std::min(most, 512) && up < 2) ++up;
    p.width = std::max(1, (width >> shift) << up);
    p.height = std::max(1, (height >> shift) << up);
    p.ownLevel = float(shift);
    p.step = std::clamp(float(side) / 640.0f, 0.3f, 4.0f);
    for (float s = p.step; s >= 2.0f; s *= 0.5f) p.stepLevel += 1.0f;
    while ((p.width >> p.levels) >= 1 || (p.height >> p.levels) >= 1) ++p.levels;
    p.texels = uint64_t(p.width) * uint64_t(p.height);
    return p;
}

// 3.0.29-beta.13, [effects] anime_hand: a picture taken apart into clean colours and lines - first at the game's own
// size (an HD client's are four times larger: `hd` once one of them was seen), its two parts twice that.
struct HandPlan {
    int baseWidth = 0, baseHeight = 0;  // the game's own size
    bool shrunk = false;                // smaller than the picture
    Plan plan;                          // each part's size and levels; texels: of both
    // 3.0.29-beta.26: the lines are looked for at twice the game's size on a weak card too (`halved`: its parts are
    // half of that) - looked for in a part's 256 the thin ones were lost, roofs and bark left bare (Direct3D 11)
    int fullWidth = 0, fullHeight = 0;
    bool halved = false;
    uint64_t cost = 0;  // of a frame's share
};
inline HandPlan handPlanFor(int width, int height, int most, bool hd) {
    HandPlan h;
    width = std::max(1, width);
    height = std::max(1, height);
    const int side = std::max(width, height);
    int shift = side >= 1024 ? 2 : side >= 512 ? (hd ? 2 : 1) : side >= 256 && hd ? 1 : 0;
    while ((side >> shift) * 2 > std::max(most, 512)) ++shift;
    h.baseWidth = std::max(1, width >> shift);
    h.baseHeight = std::max(1, height >> shift);
    h.shrunk = shift > 0;
    h.fullWidth = h.baseWidth * 2;
    h.fullHeight = h.baseHeight * 2;
    h.halved = std::max(h.fullWidth, h.fullHeight) > most;
    h.plan.width = h.halved ? h.baseWidth : h.fullWidth;
    h.plan.height = h.halved ? h.baseHeight : h.fullHeight;
    while ((h.plan.width >> h.plan.levels) >= 1 || (h.plan.height >> h.plan.levels) >= 1) ++h.plan.levels;
    h.plan.texels = uint64_t(h.plan.width) * uint64_t(h.plan.height) * 2;
    h.cost = h.plan.texels * (h.halved ? 2 : 1);
    return h;
}

// A share of the frame: one is always let through, then until its texels are spent.
struct Counter {
    uint64_t frame = 0;  // texels this frame
    uint32_t made = 0;
    uint64_t bytes = 0;
    int idle = 0;   // frames since the last one
    bool told = true;
    bool room(uint64_t texels, uint64_t most) const { return !frame || frame + texels <= most; }
    void take(const Plan& p, uint64_t cost = 0) {
        frame += cost ? cost : p.texels;
        ++made;
        bytes += p.texels * 16 / 3;
        idle = 0;
        told = false;
    }
    void gone(uint64_t of) { bytes -= std::min(bytes, of); }
    // a frame begun; true: a run of them over - for the log
    bool next() {
        frame = 0;
        if (told || ++idle < 60) return false;
        return told = true;
    }
};

}  // namespace uagfx::drawnpic
