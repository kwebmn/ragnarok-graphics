#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/game_camera.hpp"
#include "core/own_ground.hpp"

namespace uagfx::mirrorneed {

// 3.0.28-beta.25 (measured 28.12, Payon and Prontera in the 3D view: the water's mirror 7-10 % of the renderer's
// thread): the world's opaque things were put into it whole every frame - the houses behind the camera too, and with
// no water in sight. Which of them can show in it, and which stand by a light whose shadows are drawn

// The world turned over the water's level (up is -y), as the game's camera sees it
struct Mirror {
    own_ground::View view;
    camera::Projection p;
    int width = 0, height = 0;
    float level = 0.0f;
};

// `margin`: the picture's half angles so many times wider - for what is noted this frame and drawn in the next one's
inline bool make(const float viewToWorld[12], int width, int height, float level, float margin, Mirror& out) {
    if (width <= 0 || height <= 0 || !(margin > 0.0f) || !own_ground::viewOf(viewToWorld, out.view)) return false;
    out.p = camera::projectionFor(width, height);
    out.p.f0 /= margin, out.p.f1 /= margin;
    out.width = width, out.height = height, out.level = level;
    return true;
}

inline bool shows(const Mirror& m, const float lo[3], const float hi[3]) {
    if (lo[1] > m.level + 0.05f) return false;  // all of it under the water (mirror_ps leaves it out)
    const float a[3] = {lo[0], 2.0f * m.level - hi[1], lo[2]}, b[3] = {hi[0], 2.0f * m.level - lo[1], hi[2]};
    float nearest = 0.0f;
    return own_ground::boxInView(m.view, m.p, m.width, m.height, a, b, 1e30f, nearest);
}

struct Light {
    float at[3];
    float reach;
};

constexpr float kMargin = 1.25f;       // of the half angles: the camera turned within a frame
constexpr float kLightRoom = 64.0f;    // past a light's reach: it moves or comes up a frame later
constexpr uint32_t kWaterFrames = 600;  // the mirror's things gathered so long after the last water in sight

// 3.0.28-beta.26 (28.12, Payon, Prontera and Alberta: the water drawn every frame, all of it behind the houses and
// under the ground - its mirror made for nothing): whether the water shows. The card counts its pixels that pass the
// depth, the answer comes a list or three later; where it cannot be asked, the water's draw is taken for water seen
class WaterSeen {
public:
    void frame() { now_ += now_ - at_ <= kWaterFrames ? 1u : 0u; }  // stands once it is long ago: never wraps round
    void drawn(bool asked) {
        if (!asked) at_ = now_;
    }
    void told(bool shows) {
        if (shows) at_ = now_;
    }
    bool lately() const { return now_ - at_ <= kWaterFrames; }

private:
    uint32_t now_ = kWaterFrames + 1, at_ = 0;
};

// What this frame's casters are wanted for
struct Need {
    bool made = false, mirror = false;
    Mirror by;
    std::vector<Light> lights;

    bool none() const { return !mirror && lights.empty(); }
    bool wants(const float lo[3], const float hi[3]) const {
        if (mirror && shows(by, lo, hi)) return true;
        for (const Light& l : lights) {
            float d2 = 0.0f;
            for (int k = 0; k < 3; ++k) {
                const float e = std::max({lo[k] - l.at[k], l.at[k] - hi[k], 0.0f});
                d2 += e * e;
            }
            if (d2 < (l.reach + kLightRoom) * (l.reach + kLightRoom)) return true;
        }
        return false;
    }
};

// The things of the mirror in their order into draws, those next to each other of one look joined: `keep` their
// numbers, `Look` tells one from another
struct Draw {
    uint32_t first = 0, count = 0;  // vertices as put together
    size_t of = 0;                  // the first of its things
};
template <class Caster>
std::vector<Draw> drawsOf(const std::vector<Caster>& casters, const std::vector<uint32_t>& keep) {
    std::vector<Draw> out;
    uint32_t at = 0;
    for (const uint32_t k : keep) {
        const Caster& c = casters[k];
        const Caster* last = out.empty() ? nullptr : &casters[out.back().of];
        if (last && last->texture == c.texture && last->alphaTest == c.alphaTest && last->ref == c.ref)
            out.back().count += c.count;
        else
            out.push_back(Draw{at, c.count, k});
        at += c.count;
    }
    return out;
}

}  // namespace uagfx::mirrorneed
