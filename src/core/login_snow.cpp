#include "core/login_snow.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace uagfx::loginsnow {
namespace {

float hashed(uint32_t i, uint32_t salt) {  // 0-1, the flake's own
    uint32_t h = i * 2654435761u ^ salt * 2246822519u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return float(h >> 8) / 16777216.0f;
}

float wrap(double v, float span) {
    const double m = std::fmod(v, double(span));
    return float(m < 0.0 ? m + span : m);
}

}  // namespace

void flakes(double seconds, int width, int height, float scale, std::vector<Flake>& out) {
    out.clear();
    if (width <= 0 || height <= 0 || scale <= 0.0f) return;
    // 3.0.25-beta.8: by the interface's own area (one a 4200 square pixels; beta 7's one a 9000 of the screen's)
    const double area = double(width) * double(height) / (double(scale) * double(scale));
    const int count = std::clamp(int(area / 4200.0), 40, 600);
    out.reserve(size_t(count));
    // the far ones the most, the near ones the fewest; sizes, speeds (pixels a second), lightness by the depth (beta 8
    // bigger and clearer: beta 7's {1.6, 2.6, 3.8}, {0.35, 0.58, 0.85} looked like stars)
    static const float kSize[3] = {2.4f, 3.8f, 6.4f}, kFall[3] = {16.0f, 30.0f, 52.0f};
    static const float kAlpha[3] = {0.5f, 0.72f, 0.92f};
    const float margin = 12.0f * scale;
    const float spanX = float(width) + 2.0f * margin, spanY = float(height) + 2.0f * margin;
    const float wind = 9.0f * scale;  // all of them a little aside, as one wind
    for (int i = 0; i < count; ++i) {
        const uint32_t n = uint32_t(i);
        const float pick = hashed(n, 1);
        const int depth = pick < 0.45f ? 0 : pick < 0.8f ? 1 : 2;
        const float speed = kFall[depth] * scale * (0.85f + 0.3f * hashed(n, 2));
        const float sway = (2.0f + 4.0f * hashed(n, 3)) * scale * (0.6f + 0.2f * float(depth));
        const float freq = 0.5f + 0.7f * hashed(n, 4), phase = 6.2831853f * hashed(n, 5);
        Flake f;
        f.depth = depth;
        f.size = kSize[depth] * scale * (0.8f + 0.4f * hashed(n, 6));
        f.alpha = kAlpha[depth] * (0.85f + 0.15f * hashed(n, 7));
        f.y = wrap(double(hashed(n, 8)) * spanY + seconds * double(speed), spanY) - margin;
        const double drift =
            seconds * double(wind) * (0.5 + 0.25 * depth) + double(sway) * std::sin(seconds * freq + phase);
        f.x = wrap(double(hashed(n, 9)) * spanX + drift, spanX) - margin;
        out.push_back(f);
    }
}

void dots(const std::vector<Flake>& flakes, std::vector<Dot>& out) {
    out.clear();
    out.reserve(flakes.size() * 7);
    for (const Flake& f : flakes)
        for (const Layer& l : kLayers) {
            const uint32_t a = uint32_t(std::clamp(f.alpha * l.alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
            const float r = f.size * l.radius;
            if (r <= 0.0f || !a) continue;
            const uint32_t argb = a << 24 | (l.rgb & 0xFFFFFFu);
            if (2.0f * r < 4.0f) {  // small: a square of the disc's area, r √π across
                const float side = r * 1.7724539f;
                out.push_back({f.x - side * 0.5f, f.y - side * 0.5f, side, side, argb});
                continue;
            }
            const float waist = 0.6f * r;  // a plus: the bar across, then the top's and the bottom's pieces
            out.push_back({f.x - r, f.y - waist, 2.0f * r, 2.0f * waist, argb});
            out.push_back({f.x - waist, f.y - r, 2.0f * waist, r - waist, argb});
            out.push_back({f.x - waist, f.y + waist, 2.0f * waist, r - waist, argb});
        }
}

}  // namespace uagfx::loginsnow
