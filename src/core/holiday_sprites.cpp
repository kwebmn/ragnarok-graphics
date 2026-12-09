#include "core/holiday_sprites.hpp"

#include <algorithm>
#include <cmath>

#include "core/holiday.hpp"

namespace uagfx::holiday_sprites {
namespace {

const float kBulbColours[garlands::kColours][3] = {
    {1.0f, 0.82f, 0.5f}, {1.0f, 0.22f, 0.18f}, {0.3f, 0.95f, 0.35f}, {0.35f, 0.55f, 1.0f}, {1.0f, 0.7f, 0.15f}};
const float kSparkColours[holiday::kPalette][3] = {{1.0f, 0.75f, 0.3f},  {1.0f, 0.3f, 0.25f}, {0.4f, 1.0f, 0.45f},
                                                   {0.45f, 0.6f, 1.0f}, {0.8f, 0.45f, 1.0f}, {1.0f, 0.95f, 0.9f}};
constexpr size_t kForSparks = size_t(holiday::kMost) * size_t(holiday::kSparks + 1);  // the bulbs leave them room

float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

struct Eye {
    const View& v;
    float inv[9] = {};
    bool ok = false;
    explicit Eye(const View& view) : v(view) {
        const float* m = v.viewToWorld;
        const float a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], g = m[5], h = m[6], i = m[7], k = m[8];
        const float det = a * (e * k - g * i) - b * (d * k - g * h) + c * (d * i - e * h);
        if (std::fabs(det) < 1e-8f) return;
        const float n[9] = {(e * k - g * i) / det, (c * i - b * k) / det, (b * g - c * e) / det,
                            (g * h - d * k) / det, (a * k - c * h) / det, (c * d - a * g) / det,
                            (d * i - e * h) / det, (b * h - a * i) / det, (a * e - b * d) / det};
        std::copy(n, n + 9, inv);
        ok = true;
    }
    // the world's point to the screen: false behind the eye
    bool screen(const float w[3], float& sx, float& sy, float& z) const {
        const float* m = v.viewToWorld;
        const float x = w[0] - m[9], y = w[1] - m[10], q = w[2] - m[11];
        const float vx = x * inv[0] + y * inv[3] + q * inv[6];
        const float vy = x * inv[1] + y * inv[4] + q * inv[7];
        z = x * inv[2] + y * inv[5] + q * inv[8];
        if (z < v.proj.nearZ + 1.0f) return false;
        sx = (vx / z * v.proj.f0 + v.proj.cx) * v.scale + 0.5f + v.jitterX;
        sy = (vy / z * v.proj.f1 + v.proj.cy) * v.scale + 0.5f + v.jitterY;
        return true;
    }
};

}  // namespace

void build(const View& v, const std::vector<garlands::Bulb>& bulbs, float night, double now, float fireworks,
           Frame& out) {
    out.count = 0;
    out.bulbs = out.sparks = 0;
    out.x0 = out.y0 = 1e30f;
    out.x1 = out.y1 = -1e30f;
    if (!v.viewToWorld || v.width <= 0 || v.height <= 0) return;
    const Eye eye(v);
    if (!eye.ok) return;
    const float w = float(v.width), h = float(v.height);
    const auto put = [&](float sx, float sy, float size, float depth, int kind, float tx, float ty, float bright,
                         const float* rgb) {
        const float half = 3.2f * size + std::hypot(tx, ty);
        if (sx < -half || sy < -half || sx > w + half || sy > h + half || out.count >= kMost) return false;
        float* d = out.data[3 * out.count];
        d[0] = sx, d[1] = sy, d[2] = size, d[3] = depth;
        float* e = out.data[3 * out.count + 1];
        e[0] = float(kind), e[1] = tx, e[2] = ty, e[3] = bright;
        float* c = out.data[3 * out.count + 2];
        c[0] = rgb[0], c[1] = rgb[1], c[2] = rgb[2], c[3] = 0.0f;
        out.x0 = std::min(out.x0, sx - half);
        out.y0 = std::min(out.y0, sy - half);
        out.x1 = std::max(out.x1, sx + half);
        out.y1 = std::max(out.y1, sy + half);
        ++out.count;
        return true;
    };
    // the garlands: each bulb twinkling on its own, brighter at night, fading far off in the 3D view
    if (v.axes.known()) {
        const size_t room = kMost - kForSparks;
        const float light = 0.5f + 0.5f * std::clamp(night, 0.0f, 1.0f);
        for (const garlands::Bulb& b : bulbs) {
            if (out.count >= room) break;
            const map::Point p = map::toWorld(v.axes, map::Point{b.x, b.y, b.z});
            const float at[3] = {p.x, p.y, p.z};
            float sx = 0.0f, sy = 0.0f, z = 0.0f;
            if (!eye.screen(at, sx, sy, z)) continue;
            const float size = std::max(1.4f, kBulbSize * v.proj.f0 * v.scale / z);
            const float fade = v.wide ? 1.0f - smooth(500.0f, 1000.0f, z) : 1.0f;
            const float twinkle = 0.6f + 0.4f * std::sin(6.2831853f * float(std::fmod(now * 0.5 + b.phase, 1.0)));
            if (fade <= 0.0f) continue;
            const float* rgb = kBulbColours[b.colour % garlands::kColours];
            if (put(sx, sy, size, z, 0, 0.0f, 0.0f, light * twinkle * fade, rgb)) ++out.bulbs;
        }
    }
    if (fireworks <= 0.0f) return;
    const float show = std::min(fireworks, 1.0f) * (0.6f + 0.4f * std::clamp(night, 0.0f, 1.0f));
    const float* m = v.viewToWorld;
    // the 3D view: round the character, before the camera - its sight's way made level, the world's up (the file's -y)
    const bool world = v.wide && v.centreKnown && v.axes.known();
    float up[3] = {0.0f, -float(v.axes.y), 0.0f}, fwd[3] = {m[6], m[7], m[8]}, right[3] = {0.0f, 0.0f, 0.0f};
    if (world) {
        const float along = fwd[0] * up[0] + fwd[1] * up[1] + fwd[2] * up[2];
        for (int k = 0; k < 3; ++k) fwd[k] -= along * up[k];
        const float len = std::sqrt(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
        if (len < 1e-4f) return;
        for (float& f : fwd) f /= len;
        right[0] = up[1] * fwd[2] - up[2] * fwd[1];
        right[1] = up[2] * fwd[0] - up[0] * fwd[2];
        right[2] = up[0] * fwd[1] - up[1] * fwd[0];
    }
    const float perUnit = h / 650.0f;  // the game's view: a burst's size on the screen
    for (const holiday::Burst& b : holiday::burstsAt(now, fireworks)) {
        float centre[3] = {0.0f, 0.0f, 0.0f};
        if (world) {
            const float off = std::atan2(b.z, b.x) / 3.1415927f;  // -1 - 1: within a radian of the sight's way
            const float away = std::hypot(b.x, b.z);
            const float cw = std::cos(off), sw = std::sin(off);
            for (int k = 0; k < 3; ++k)
                centre[k] = v.centre[k] + (fwd[k] * cw + right[k] * sw) * away + up[k] * b.up;
        }
        for (const holiday::Spark& s : holiday::sparksAt(b, now)) {
            const int kind = s.size > holiday::kSparkSize ? 2 : 1;
            const float* rgb = kSparkColours[s.colour % holiday::kPalette];
            const float bright = s.bright * show;
            if (world) {
                float at[3], was[3];
                for (int k = 0; k < 3; ++k) {
                    at[k] = centre[k] + right[k] * s.x - up[k] * s.y + fwd[k] * s.z;
                    was[k] = at[k] - (right[k] * s.vx - up[k] * s.vy + fwd[k] * s.vz) * kStreak;
                }
                float sx = 0.0f, sy = 0.0f, z = 0.0f, px = 0.0f, py = 0.0f, pz = 0.0f;
                if (!eye.screen(at, sx, sy, z)) continue;
                if (!eye.screen(was, px, py, pz)) px = sx, py = sy;
                const float size = std::max(1.2f, s.size * v.proj.f0 * v.scale / z);
                if (put(sx, sy, size, z, kind, sx - px, sy - py, bright, rgb)) ++out.sparks;
            } else {
                const float sx = b.screenX * w + s.x * perUnit, sy = b.screenY * h + s.y * perUnit;
                const float size = std::max(1.2f, s.size * perUnit * 0.8f);
                const float tx = s.vx * kStreak * perUnit, ty = s.vy * kStreak * perUnit;
                if (put(sx, sy, size, 0.0f, kind, tx, ty, bright, rgb)) ++out.sparks;
            }
        }
    }
}

}  // namespace uagfx::holiday_sprites
