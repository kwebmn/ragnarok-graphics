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

// a texel's four samples (the silhouette's coverage): a rotated grid
constexpr float kSamples[4][2] = {{0.375f, 0.125f}, {0.875f, 0.375f}, {0.125f, 0.625f}, {0.625f, 0.875f}};

void drawBand(Strip& s, const FarMesh& m, const std::vector<Projected>& p, float eyeY, float haze,
              const std::vector<FarTexture>* textures, int row0, int row1) {
    const float w = float(s.w);
    const size_t triangles = m.i.size() / 3;
    for (size_t t = 0; t < triangles; ++t) {
        const uint32_t ia = m.i[t * 3], ib = m.i[t * 3 + 1], ic = m.i[t * 3 + 2];
        const Projected *pa = &p[ia], *pb = &p[ib], *pc = &p[ic];
        if (std::min({pa->dist, pb->dist, pc->dist}) < 20.0f) continue;  // under the eye: not the horizon's
        float xs[3] = {pa->x, pb->x, pc->x};
        const float ys[3] = {pa->y, pb->y, pc->y};
        const int y0 = std::max(row0, int(std::floor(std::min({ys[0], ys[1], ys[2]})))),
                  y1 = std::min(row1 - 1, int(std::floor(std::max({ys[0], ys[1], ys[2]}))));
        if (y0 > y1) continue;
        if (std::max({xs[0], xs[1], xs[2]}) - std::min({xs[0], xs[1], xs[2]}) > w * 0.5f)  // across u 0/1
            for (float& x : xs)
                if (x < w * 0.5f) x += w;
        const int x0 = int(std::floor(std::min({xs[0], xs[1], xs[2]}))),
                  x1 = int(std::floor(std::max({xs[0], xs[1], xs[2]})));
        const float area = (xs[1] - xs[0]) * (ys[2] - ys[0]) - (ys[1] - ys[0]) * (xs[2] - xs[0]);
        if (std::fabs(area) < 1e-9f) continue;
        const FarVertex &va = m.v[ia], &vb = m.v[ib], &vc = m.v[ic];
        const uint8_t flags = t < m.flags.size() ? m.flags[t] : 0;
        // its facing: the corners' turn (as the models' faces are made) against the way to the eye
        const float e1[3] = {vb.pos[0] - va.pos[0], vb.pos[1] - va.pos[1], vb.pos[2] - va.pos[2]};
        const float e2[3] = {vc.pos[0] - va.pos[0], vc.pos[1] - va.pos[1], vc.pos[2] - va.pos[2]};
        const float fn[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                             e1[0] * e2[1] - e1[1] * e2[0]};
        const bool front = fn[0] * -va.pos[0] + fn[1] * (eyeY - va.pos[1]) + fn[2] * -va.pos[2] > 0.0f;
        const bool both = (flags & kTwoSided) != 0;
        const float bias = front || both ? 0.0f : kBackBias;
        const float turn = !front && both ? -1.0f : 1.0f;  // a leaf seen from behind lit as its other side
        const FarTexture* tex = nullptr;
        int level = 0;
        if (textures && t < m.tex.size() && m.tex[t] >= 0 && size_t(m.tex[t]) < textures->size()) {
            tex = &(*textures)[size_t(m.tex[t])];
            // the level: the picture's texels a strip texel holds (both areas)
            const float du1 = vb.uv[0] - va.uv[0], dv1 = vb.uv[1] - va.uv[1];
            const float du2 = vc.uv[0] - va.uv[0], dv2 = vc.uv[1] - va.uv[1];
            const float uvArea = std::fabs(du1 * dv2 - dv1 * du2) * float(kTexSide * kTexSide);
            const float ratio = uvArea / std::max(std::fabs(area), 1e-4f);
            level = ratio > 1.0f ? std::min(int(tex->levels.size()) - 1, int(0.5f * std::log2(ratio) + 0.5f)) : 0;
        }
        // the barycentric weights as linear functions of the texel's place (no division a sample):
        // wa = A0 x + B0 y + C0
        const float inv = 1.0f / area;
        const float A0 = (ys[1] - ys[2]) * inv, B0 = (xs[2] - xs[1]) * inv;
        const float C0 = (xs[1] * ys[2] - ys[1] * xs[2]) * inv;
        const float A1 = (ys[2] - ys[0]) * inv, B1 = (xs[0] - xs[2]) * inv;
        const float C1 = (xs[2] * ys[0] - ys[2] * xs[0]) * inv;
        float sampleA[4], sampleB[4];  // the samples' offsets in the weights
        for (int k = 0; k < 4; ++k) {
            sampleA[k] = A0 * kSamples[k][0] + B0 * kSamples[k][1];
            sampleB[k] = A1 * kSamples[k][0] + B1 * kSamples[k][1];
        }
        for (int y = y0; y <= y1; ++y) {
            const float rowA = B0 * float(y) + C0, rowB = B1 * float(y) + C1;
            for (int x = x0; x <= x1; ++x) {
                const float baseA = A0 * float(x) + rowA, baseB = A1 * float(x) + rowB;
                uint8_t mask = 0;
                for (int k = 0; k < 4; ++k) {
                    const float wa = baseA + sampleA[k], wb = baseB + sampleB[k];
                    if (wa >= 0 && wb >= 0 && wa + wb <= 1.0f) mask = uint8_t(mask | (1u << k));
                }
                if (!mask) continue;
                float wa = baseA + 0.5f * (A0 + B0), wb = baseB + 0.5f * (A1 + B1);  // the texel's middle
                float wc = 1.0f - wa - wb;
                if (wa < 0 || wb < 0 || wc < 0) {  // an edge texel's middle outside: the nearest inside
                    wa = std::max(wa, 0.0f), wb = std::max(wb, 0.0f), wc = std::max(wc, 0.0f);
                    const float sum = wa + wb + wc;
                    wa /= sum, wb /= sum, wc /= sum;
                }
                float albedo[3];
                for (int k = 0; k < 3; ++k) albedo[k] = wa * va.albedo[k] + wb * vb.albedo[k] + wc * vc.albedo[k];
                if (tex) {
                    float c[4];
                    sample(*tex, level, wa * va.uv[0] + wb * vb.uv[0] + wc * vc.uv[0],
                           wa * va.uv[1] + wb * vb.uv[1] + wc * vc.uv[1], c);
                    if (c[3] < 0.5f) continue;  // see-through
                    for (int k = 0; k < 3; ++k) albedo[k] *= c[k];
                }
                const int col = x < s.w ? x : x - s.w;
                const size_t at = size_t(y) * size_t(s.w) + size_t(col);
                s.cover[at] = uint8_t(s.cover[at] | mask);
                const float dist = wa * pa->dist + wb * pb->dist + wc * pc->dist;
                if (!(dist + bias < s.depth[at])) continue;
                s.depth[at] = dist + bias;
                uint8_t* land = &s.land[at * 4];
                uint8_t* light = &s.light[at * 4];
                const bool sea = (flags & kSea) != 0;  // 3.0.27-beta.51: its mark
                for (int k = 0; k < 3; ++k) land[k] = byteOf(sea ? albedo[k] : albedo[k] * s.lit[k]);
                land[3] = 255;
                const float nx = turn * (wa * va.normal[0] + wb * vb.normal[0] + wc * vc.normal[0]);
                const float nz = turn * (wa * va.normal[2] + wb * vb.normal[2] + wc * vc.normal[2]);
                light[0] = byteOf(nx * 0.5f + 0.5f);
                light[1] = byteOf(nz * 0.5f + 0.5f);
                light[2] = sea ? 255 : byteOf((wa * va.shadow + wb * vb.shadow + wc * vc.shadow) * kLandShare);
                light[3] = byteOf(1.0f - std::exp(-std::max(dist - s.hazeFrom, 0.0f) * haze));
            }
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
    s.cover.assign(size_t(s.w) * size_t(s.h), 0);
    std::fill(s.lit, s.lit + 3, 1.0f);
    s.hazeFrom = 0.0f;
}

void draw(Strip& s, const FarMesh& m, float eyeY, float haze, const ParallelFor& run,
          const std::vector<FarTexture>* textures) {
    if (s.w <= 0 || s.h <= 0 || m.i.empty()) return;
    if (s.cover.size() != size_t(s.w) * size_t(s.h)) s.cover.assign(size_t(s.w) * size_t(s.h), 0);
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
        drawBand(s, m, p, eyeY, haze, textures, s.h * int(b) / bands, s.h * (int(b) + 1) / bands);
    });
}

void finish(Strip& s) {
    if (s.cover.size() != size_t(s.w) * size_t(s.h)) return;
    for (size_t at = 0; at < s.cover.size(); ++at) {
        const uint8_t c = s.cover[at];
        const int n = (c & 1) + ((c >> 1) & 1) + ((c >> 2) & 1) + ((c >> 3) & 1);
        uint8_t* land = &s.land[at * 4];
        uint8_t* light = &s.light[at * 4];
        if (n == 0 || land[3] == 0) {  // nothing kept here
            for (int k = 0; k < 4; ++k) land[k] = light[k] = 0;
            continue;
        }
        const float f = float(n) / 4.0f;
        for (int k = 0; k < 3; ++k) land[k] = uint8_t(float(land[k]) * f + 0.5f);
        land[3] = uint8_t(255.0f * f + 0.5f);
        for (int k = 0; k < 4; ++k) light[k] = uint8_t(float(light[k]) * f + 0.5f);
    }
    s.cover.clear();
    s.cover.shrink_to_fit();
}

void evenLowRows(Strip& s) {
    if (s.w <= 0 || s.h <= 0 || s.land.size() < size_t(s.w) * size_t(s.h) * 4) return;
    const int last = std::clamp(int(std::lround(horizon::kRowsOver * float(s.h))) - 1, 0, s.h - 1);
    const size_t row = size_t(last) * size_t(s.w) * 4;
    double sum[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (size_t x = 0; x < size_t(s.w); ++x)
        for (int k = 0; k < 4; ++k) {
            sum[k] += s.land[row + x * 4 + size_t(k)];
            sum[4 + k] += s.light[row + x * 4 + size_t(k)];
        }
    uint8_t even[8];
    for (int k = 0; k < 8; ++k) even[k] = uint8_t(std::lround(sum[k] / double(s.w)));
    for (size_t x = 0; x < size_t(s.w) * size_t(s.h - last); ++x)
        for (int k = 0; k < 4; ++k) {
            s.land[row + x * 4 + size_t(k)] = even[k];
            s.light[row + x * 4 + size_t(k)] = even[4 + k];
        }
}

void softLastRows(Strip& s) {
    if (s.w <= 0 || s.h <= 0 || s.land.size() < size_t(s.w) * size_t(s.h) * 4 || s.light.size() < s.land.size())
        return;
    std::vector<uint32_t> sum(size_t(s.w) + 1);
    const int rows = std::min(kSoftRows, s.h);
    for (int r = 0; r < rows; ++r) {
        const int half = int(std::lround(0.5f * kSoftPart * float(s.w) * float(rows - r) / float(rows)));
        if (half < 1) break;  // two boxes this wide each way, one after the other
        const size_t row = size_t(s.h - 1 - r) * size_t(s.w) * 4;
        for (std::vector<uint8_t>* t : {&s.land, &s.light})
            for (int k = 0; k < 8; ++k) {  // the four parts, twice
                uint8_t* line = t->data() + row + size_t(k & 3);
                for (int x = 0; x < s.w; ++x) sum[size_t(x) + 1] = sum[size_t(x)] + line[size_t(x) * 4];
                const uint32_t all = sum[size_t(s.w)], wide = uint32_t(2 * half + 1);
                for (int x = 0; x < s.w; ++x) {
                    const int a = x - half, b = x + half + 1;
                    const uint32_t from = a < 0 ? sum[size_t(a + s.w)] : sum[size_t(a)] + all;
                    const uint32_t to = b > s.w ? sum[size_t(b - s.w)] + 2 * all : sum[size_t(b)] + all;
                    line[size_t(x) * 4] = uint8_t((to - from + wide / 2) / wide);
                }
            }
    }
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
