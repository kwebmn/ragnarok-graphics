#include "core/real_horizon_raster.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/horizon.hpp"

namespace uagfx::realhz {
namespace {

struct Projected {
    float x = 0, y = 0;  // the strip's texels: u x width, the row
    float dist = 0;      // horizontal, world units
};

uint8_t byteOf(float v) { return uint8_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

void drawBand(Strip& s, const FarMesh& m, const std::vector<Projected>& p, float haze, int row0, int row1) {
    const float w = float(s.w);
    for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
        const uint32_t ia = m.i[t], ib = m.i[t + 1], ic = m.i[t + 2];
        const Projected *pa = &p[ia], *pb = &p[ib], *pc = &p[ic];
        if (std::min({pa->dist, pb->dist, pc->dist}) < 20.0f) continue;  // under the eye: not the horizon's
        float xs[3] = {pa->x, pb->x, pc->x};
        const float ys[3] = {pa->y, pb->y, pc->y};
        if (std::max({xs[0], xs[1], xs[2]}) - std::min({xs[0], xs[1], xs[2]}) > w * 0.5f)  // across u 0/1
            for (float& x : xs)
                if (x < w * 0.5f) x += w;
        const int y0 = std::max(row0, int(std::floor(std::min({ys[0], ys[1], ys[2]})))),
                  y1 = std::min(row1 - 1, int(std::ceil(std::max({ys[0], ys[1], ys[2]}))));
        if (y0 > y1) continue;
        const int x0 = int(std::floor(std::min({xs[0], xs[1], xs[2]}))),
                  x1 = int(std::ceil(std::max({xs[0], xs[1], xs[2]})));
        const float area = (xs[1] - xs[0]) * (ys[2] - ys[0]) - (ys[1] - ys[0]) * (xs[2] - xs[0]);
        if (std::fabs(area) < 1e-9f) continue;
        const FarVertex &va = m.v[ia], &vb = m.v[ib], &vc = m.v[ic];
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float wa = ((xs[1] - px) * (ys[2] - py) - (ys[1] - py) * (xs[2] - px)) / area;
                const float wb = ((xs[2] - px) * (ys[0] - py) - (ys[2] - py) * (xs[0] - px)) / area;
                const float wc = 1.0f - wa - wb;
                if (wa < 0 || wb < 0 || wc < 0) continue;
                const float dist = wa * pa->dist + wb * pb->dist + wc * pc->dist;
                const int col = ((x % s.w) + s.w) % s.w;
                const size_t at = size_t(y) * size_t(s.w) + size_t(col);
                if (!(dist < s.depth[at])) continue;
                s.depth[at] = dist;
                uint8_t* land = &s.land[at * 4];
                uint8_t* light = &s.light[at * 4];
                for (int k = 0; k < 3; ++k) land[k] = byteOf(wa * va.albedo[k] + wb * vb.albedo[k] + wc * vc.albedo[k]);
                land[3] = 255;
                const float nx = wa * va.normal[0] + wb * vb.normal[0] + wc * vc.normal[0];
                const float nz = wa * va.normal[2] + wb * vb.normal[2] + wc * vc.normal[2];
                light[0] = byteOf(nx * 0.5f + 0.5f);
                light[1] = byteOf(nz * 0.5f + 0.5f);
                light[2] = byteOf(wa * va.shadow + wb * vb.shadow + wc * vc.shadow);
                light[3] = byteOf(1.0f - std::exp(-dist * haze));
            }
    }
}

}  // namespace

void runAll(const ParallelFor& run, size_t count, const std::function<void(size_t)>& body) {
    if (count == 0) return;
    if (run) {
        run(count, body);
        return;
    }
    for (size_t i = 0; i < count; ++i) body(i);
}

void begin(Strip& s, int w, int h) {
    s.w = std::max(1, w), s.h = std::max(1, h);
    s.land.assign(size_t(s.w) * size_t(s.h) * 4, 0);
    s.light.assign(size_t(s.w) * size_t(s.h) * 4, 0);
    s.depth.assign(size_t(s.w) * size_t(s.h), std::numeric_limits<float>::infinity());
}

void draw(Strip& s, const FarMesh& m, float eyeY, float haze, const ParallelFor& run) {
    if (s.w <= 0 || s.h <= 0 || m.i.empty()) return;
    std::vector<Projected> p(m.v.size());
    for (size_t k = 0; k < m.v.size(); ++k) {
        const FarVertex& v = m.v[k];
        const float up = eyeY - v.pos[1];  // up is -y
        const float flat = std::sqrt(v.pos[0] * v.pos[0] + v.pos[2] * v.pos[2]);
        const float len = std::sqrt(flat * flat + up * up);
        p[k].x = horizon::uOf(v.pos[0], v.pos[2]) * float(s.w);
        p[k].y = horizon::rowOfRise(len > 0 ? up / len : 0.0f) * float(s.h);
        p[k].dist = flat;
    }
    const int bands = std::min(kBands, s.h);
    runAll(run, size_t(bands), [&](size_t b) {
        drawBand(s, m, p, haze, s.h * int(b) / bands, s.h * (int(b) + 1) / bands);
    });
}

void mirror(Strip& s, int axisX, int axisZ) {
    const bool fx = axisX < 0, fz = axisZ < 0;
    if ((!fx && !fz) || s.w <= 0 || s.h <= 0) return;
    const int w = s.w;
    std::vector<uint8_t> land(s.land.size()), light(s.light.size());
    std::vector<float> depth(s.depth.size());
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < w; ++x) {
            const int from = fx && fz ? (x + w / 2) % w : fx ? ((w / 2 - 1 - x) % w + w) % w : w - 1 - x;
            const size_t to = size_t(y) * size_t(w) + size_t(x), at = size_t(y) * size_t(w) + size_t(from);
            std::copy(&s.land[at * 4], &s.land[at * 4] + 4, &land[to * 4]);
            std::copy(&s.light[at * 4], &s.light[at * 4] + 4, &light[to * 4]);
            depth[to] = s.depth.empty() ? 0.0f : s.depth[at];
            const uint8_t cover = land[to * 4 + 3];  // both layers premultiplied by it: n -> -n is cover - value
            if (fx) light[to * 4] = uint8_t(std::max(0, int(cover) - int(light[to * 4])));
            if (fz) light[to * 4 + 1] = uint8_t(std::max(0, int(cover) - int(light[to * 4 + 1])));
        }
    s.land = std::move(land);
    s.light = std::move(light);
    if (!s.depth.empty()) s.depth = std::move(depth);
}

}  // namespace uagfx::realhz
