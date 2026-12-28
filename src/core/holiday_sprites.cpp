#include "core/holiday_sprites.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/holiday.hpp"

namespace uagfx::holiday_sprites {
namespace {

const float kBulbColours[garlands::kColours][3] = {
    {1.0f, 0.82f, 0.5f}, {1.0f, 0.22f, 0.18f}, {0.3f, 0.95f, 0.35f}, {0.35f, 0.55f, 1.0f}, {1.0f, 0.7f, 0.15f}};
const float kSparkColours[holiday::kPalette][3] = {{1.0f, 0.75f, 0.3f},  {1.0f, 0.3f, 0.25f}, {0.4f, 1.0f, 0.45f},
                                                   {0.45f, 0.6f, 1.0f}, {0.8f, 0.45f, 1.0f}, {1.0f, 0.95f, 0.9f}};
constexpr float kLongest = 16.0f;  // an icicle's length and width at the most, and more (core/garlands)
constexpr size_t kForSparks = size_t(holiday::kMost) * size_t(holiday::kSparks + 1);  // the bulbs leave them room

float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// 3.0.28-beta.28: what is past the whole number, std::fmod(x, 1.0) to the bit (the clock never under 0) - fmod was the
// most of a light in sight, thousands a frame
double share(double x) { return x >= 0.0 && x < 1e15 ? x - double(int64_t(x)) : std::fmod(x, 1.0); }

// a length on the screen: std::hypot's for places of pixels, without its call
float reach(float x, float y) { return float(std::sqrt(double(x) * x + double(y) * y)); }

struct Eye {
    const View& v;
    float inv[9] = {};
    float aside[2] = {}, along[2] = {}, room = 0.0f;
    float side[2] = {};  // the farther side of the screen from its middle, pixels (3.0.28-beta.28)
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
        const float fx = std::fabs(v.proj.f0 * v.scale), fy = std::fabs(v.proj.f1 * v.scale);
        const float mx = std::fabs(v.proj.cx * v.scale + 0.5f + v.jitterX);
        const float my = std::fabs(v.proj.cy * v.scale + 0.5f + v.jitterY);
        aside[0] = std::max(mx, float(v.width) + mx) + 16.0f, aside[1] = std::max(my, float(v.height) + my) + 16.0f;
        along[0] = fx, along[1] = fy;
        const float cx = v.proj.cx * v.scale + 0.5f + v.jitterX, cy = v.proj.cy * v.scale + 0.5f + v.jitterY;
        side[0] = std::max(std::fabs(cx), std::fabs(float(v.width) - cx)) + 16.0f;
        side[1] = std::max(std::fabs(cy), std::fabs(float(v.height) - cy)) + 16.0f;
        room = 4.0f * (2.0f * std::max(fx, fy) + aside[0] + aside[1]);
        ok = true;
    }
    // surely out of sight, whatever is drawn at it within `size` of it (3.2 sizes of a bulb, an icicle to its tip): no
    // division. `room`: how far a place `size` aside moves on the screen at the depth 1, four times over
    bool away(const float w[3], float size) const {
        const float* m = v.viewToWorld;
        const float x = w[0] - m[9], y = w[1] - m[10], q = w[2] - m[11];
        const float z = x * inv[2] + y * inv[5] + q * inv[8];
        if (z < v.proj.nearZ - size) return true;
        const float vx = std::fabs(x * inv[0] + y * inv[3] + q * inv[6]);
        const float vy = std::fabs(x * inv[1] + y * inv[4] + q * inv[7]);
        const float free = room * size;
        return z > 16.0f * size && (vx * along[0] > aside[0] * z + free || vy * along[1] > aside[1] * z + free);
    }
    // 3.0.28-beta.28: a ball of the world with nothing of it to show: behind the eye, past `most`, or beyond a side of
    // the screen (planes through the eye; the 16 pixels of `side` room for what is drawn some pixels wide at least)
    bool ballAway(const float w[3], float radius, float most) const {
        const float* m = v.viewToWorld;
        const float x = w[0] - m[9], y = w[1] - m[10], q = w[2] - m[11];
        const float z = x * inv[2] + y * inv[5] + q * inv[8];
        if (z < v.proj.nearZ - radius || z > most + radius) return true;
        const float vx = std::fabs(x * inv[0] + y * inv[3] + q * inv[6]);
        const float vy = std::fabs(x * inv[1] + y * inv[4] + q * inv[7]);
        return vx * along[0] - side[0] * z > radius * std::sqrt(along[0] * along[0] + side[0] * side[0]) ||
               vy * along[1] - side[1] * z > radius * std::sqrt(along[1] * along[1] + side[1] * side[1]);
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

void build(const View& v, const std::vector<garlands::Bulb>& bulbs, const Winter& winter, float night, double now,
           float fireworks, Frame& out) {
    out.count = 0;
    out.bulbs = out.sparks = out.icicles = out.puffs = 0;
    out.x0 = out.y0 = 1e30f;
    out.x1 = out.y1 = -1e30f;
    if (!v.viewToWorld || v.width <= 0 || v.height <= 0) return;
    const Eye eye(v);
    if (!eye.ok) return;
    const float w = float(v.width), h = float(v.height);
    const auto off = [w, h](float x, float y, float half) {
        return x < -half || y < -half || x > w + half || y > h + half;
    };
    // the quad holiday_vs makes for it (the same reach): a light round its middle with its streak; an icicle round
    // the middle of its root and tip; a puff its lumps past its radius
    const auto put = [&](float sx, float sy, float size, float depth, int kind, float tx, float ty, float bright,
                         const float* rgb, float extra = 0.0f) {
        const float streak = kind == 4 || (tx == 0.0f && ty == 0.0f) ? 0.0f : reach(tx, ty);
        float mx = sx, my = sy, half = 3.2f * size + streak;
        if (kind == 3) mx = sx + tx * 0.5f, my = sy + ty * 0.5f, half = 0.5f * streak + size + 2.0f;
        if (kind == 4) half = 1.3f * size + 1.0f;
        if (mx < -half || my < -half || mx > w + half || my > h + half || out.count >= kMost) return false;
        float* d = out.data[3 * out.count];
        d[0] = sx, d[1] = sy, d[2] = size, d[3] = depth;
        float* e = out.data[3 * out.count + 1];
        e[0] = float(kind), e[1] = tx, e[2] = ty, e[3] = bright;
        float* c = out.data[3 * out.count + 2];
        c[0] = rgb[0], c[1] = rgb[1], c[2] = rgb[2], c[3] = extra;
        out.x0 = std::min(out.x0, mx - half);
        out.y0 = std::min(out.y0, my - half);
        out.x1 = std::max(out.x1, mx + half);
        out.y1 = std::max(out.y1, my + half);
        ++out.count;
        return true;
    };
    // 3.0.25-beta.13: the breath first - a few, at the characters' faces; white and a little cold, dimmer at night
    const float daylight = 1.0f - 0.55f * std::clamp(night, 0.0f, 1.0f);
    if (winter.puffs) {
        const float rgb[3] = {0.93f * daylight, 0.96f * daylight, 1.0f * daylight};
        for (const breath::Puff& p : *winter.puffs) {
            breath::PuffNow pn;
            if (!breath::puffAt(p, float(now), pn) || pn.thick <= 0.0f) continue;
            const float at[3] = {pn.x, pn.y, pn.z};
            float sx = 0.0f, sy = 0.0f, z = 0.0f;
            if (!eye.screen(at, sx, sy, z)) continue;
            const float radius = pn.radius * v.proj.f0 * v.scale / z;
            if (radius < 0.75f) continue;
            // its way on the screen (radians): where it is a moment later; none - up, as it rises
            float way = -1.5707964f;
            breath::PuffNow later;
            float lx = 0.0f, ly = 0.0f, lz = 0.0f;
            if (breath::puffAt(p, std::min(float(now) + 0.05f, p.born + breath::kLife), later)) {
                const float at2[3] = {later.x, later.y, later.z};
                if (eye.screen(at2, lx, ly, lz) && std::hypot(lx - sx, ly - sy) > 1e-3f)
                    way = std::atan2(ly - sy, lx - sx);
            }
            if (put(sx, sy, radius, std::max(z - p.pull, 1.0f), 4, p.seed, way, pn.thick, rgb)) ++out.puffs;
        }
    }
    // the garlands: each bulb twinkling on its own, brighter at night, fading far off in the 3D view
    const bool icicles = winter.icicles && !winter.icicles->empty() && v.axes.known();
    if (v.axes.known()) {
        // 3.0.25-beta.13: with the icicles, the bulbs half the room
        const size_t room = icicles ? (kMost - kForSparks) / 2 : kMost - kForSparks;
        const float light = 0.5f + 0.5f * std::clamp(night, 0.0f, 1.0f);
        static thread_local Runs runs;
        const std::vector<Runs::Ball>& balls = runs.of(bulbs);
        const float most = v.wide ? 1000.0f : 1e30f;  // faded out past it (fade below)
        for (size_t i = 0; i < bulbs.size(); ++i) {
            if (out.count >= room) break;
            if (i % kRun == 0) {
                const Runs::Ball& ball = balls[i / kRun];
                const map::Point c = map::toWorld(v.axes, map::Point{ball.at[0], ball.at[1], ball.at[2]});
                const float middle[3] = {c.x, c.y, c.z};
                if (eye.ballAway(middle, ball.radius + 3.2f * kBulbSize, most)) {
                    i += kRun - 1;
                    continue;
                }
            }
            const garlands::Bulb& b = bulbs[i];
            const map::Point p = map::toWorld(v.axes, map::Point{b.x, b.y, b.z});
            const float at[3] = {p.x, p.y, p.z};
            if (eye.away(at, kBulbSize)) continue;
            float sx = 0.0f, sy = 0.0f, z = 0.0f;
            if (!eye.screen(at, sx, sy, z)) continue;
            const float size = std::max(1.4f, kBulbSize * v.proj.f0 * v.scale / z);
            const float fade = v.wide ? 1.0f - smooth(500.0f, 1000.0f, z) : 1.0f;
            if (fade <= 0.0f || off(sx, sy, 3.2f * size)) continue;  // 3.0.28-beta.17: the sine of those in sight alone
            const float twinkle = 0.6f + 0.4f * std::sin(6.2831853f * float(share(now * 0.5 + b.phase)));
            const float* rgb = kBulbColours[b.colour % garlands::kColours];
            if (put(sx, sy, size, z, 0, 0.0f, 0.0f, light * twinkle * fade, rgb)) ++out.bulbs;
        }
    }
    // 3.0.25-beta.13: the icicles - those in sight and a pixel and more long, the nearest first when they are more
    // than the room; faded far off in the 3D view
    if (icicles) {
        struct Seen {
            float sx, sy, z, tx, ty, width, fade;
            const garlands::Icicle* icicle;
        };
        static thread_local std::vector<Seen> seen;
        seen.clear();
        static thread_local Runs runs;
        const std::vector<garlands::Icicle>& all = *winter.icicles;
        const std::vector<Runs::Ball>& balls = runs.of(all);
        const float most = v.wide ? 700.0f : 1e30f;  // faded out past it (fade below)
        for (size_t n = 0; n < all.size(); ++n) {
            if (n % kRun == 0) {
                const Runs::Ball& ball = balls[n / kRun];
                const map::Point c = map::toWorld(v.axes, map::Point{ball.at[0], ball.at[1], ball.at[2]});
                const float middle[3] = {c.x, c.y, c.z};
                if (eye.ballAway(middle, ball.radius + kLongest, most)) {
                    n += kRun - 1;
                    continue;
                }
            }
            const garlands::Icicle& i = all[n];
            const map::Point r = map::toWorld(v.axes, map::Point{i.x, i.y, i.z});
            const float root[3] = {r.x, r.y, r.z};
            // 3.0.28-beta.17: a map's thousands, most of them out of sight - by the root alone, with no division: the
            // tip is `length` off at most, Eye::away's room holds it
            if (eye.away(root, i.length)) continue;
            float sx = 0.0f, sy = 0.0f, z = 0.0f, px = 0.0f, py = 0.0f, pz = 0.0f;
            if (!eye.screen(root, sx, sy, z)) continue;
            const float fade = v.wide ? 1.0f - smooth(300.0f, 700.0f, z) : 1.0f;
            if (fade <= 0.0f) continue;
            const map::Point t = map::toWorld(v.axes, map::Point{i.x, i.y + i.length, i.z});
            const float tip[3] = {t.x, t.y, t.z};
            if (!eye.screen(tip, px, py, pz)) continue;
            const float tx = px - sx, ty = py - sy, span = reach(tx, ty);
            if (span < 1.5f) continue;
            const float half = 0.5f * span + 4.0f;
            if (sx + tx * 0.5f < -half || sy + ty * 0.5f < -half || sx + tx * 0.5f > w + half ||
                sy + ty * 0.5f > h + half)
                continue;
            seen.push_back(Seen{sx, sy, z, tx, ty, std::max(0.8f, i.width * v.proj.f0 * v.scale / z), fade, &i});
        }
        const size_t room = kMost - kForSparks > out.count ? kMost - kForSparks - out.count : 0;
        if (seen.size() > room) {
            std::nth_element(seen.begin(), seen.begin() + long(room), seen.end(),
                             [](const Seen& a, const Seen& b) { return a.z < b.z; });
            seen.resize(room);
        }
        // ice, white and a little blue, dimmer at night; now and then a glint running down it (kGlintEvery seconds
        // apart, each its own moment by its phase: a few of them at a time)
        const float rgb[3] = {0.8f * daylight, 0.9f * daylight, 1.0f * daylight};
        for (const Seen& e : seen) {
            const float cycle = float(share(now / double(kGlintEvery) + double(e.icicle->phase)));
            const float glint = cycle < kGlintShare ? cycle / kGlintShare : -1.0f;
            if (put(e.sx, e.sy, e.width, e.z, 3, e.tx, e.ty, e.fade, rgb, glint)) ++out.icicles;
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
