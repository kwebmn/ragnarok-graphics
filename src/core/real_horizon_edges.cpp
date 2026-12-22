#include "core/real_horizon_edges.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace uagfx::realhz {
namespace {

constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
constexpr float kOn = 0.01f;  // cells: two places are one, rounded

size_t cornerOf(const FarField& f, int i, int j) { return size_t(j) * size_t(f.w + 1) + size_t(i); }

// the corner of f's grid a vertex of its ground's mesh stands on; false: none
bool cornerAt(const FarField& f, const FarVertex& v, size_t& at) {
    const int i = int(std::lround(v.pos[0] / f.zoom + 0.5f * float(f.w)));
    const int j = int(std::lround(v.pos[2] / f.zoom + 0.5f * float(f.h)));
    if (i < 0 || j < 0 || i > f.w || j > f.h) return false;
    at = cornerOf(f, i, j);
    return true;
}

// The nearest of a field's corners with something drawn: where it stands from the place asked for (world units), its
// highest
struct Near {
    float dx = 0.0f, dz = 0.0f, height = 0.0f;
};
// A quarter round a place, from its first to its last cell along x and z
struct Quarter {
    float x0, x1, z0, z1;
};
// f's within kEdgeAcross cells of a place of the world, in that quarter round it or at the place itself, nearer than
// `off` (cells, squared; its own then)
void nearestIn(const FarField& f, float px, float pz, const Quarter& q, float& off, Near& out) {
    if (f.high.empty()) return;
    const float gx = (px - f.x) / f.zoom + 0.5f * float(f.w), gz = (pz - f.z) / f.zoom + 0.5f * float(f.h);
    constexpr float kReach = float(kEdgeAcross);
    const int i0 = std::max(int(std::ceil(gx + std::min(q.x0, -kOn))), 0);
    const int i1 = std::min(int(std::floor(gx + std::max(q.x1, kOn))), f.w);
    const int j0 = std::max(int(std::ceil(gz + std::min(q.z0, -kOn))), 0);
    const int j1 = std::min(int(std::floor(gz + std::max(q.z1, kOn))), f.h);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) {
            const float dx = float(i) - gx, dz = float(j) - gz, d = dx * dx + dz * dz, y = f.high[cornerOf(f, i, j)];
            if (std::isnan(y) || d > kReach * kReach || d >= off) continue;
            if ((dx < q.x0 || dx > q.x1 || dz < q.z0 || dz > q.z1) && d > kOn * kOn) continue;
            off = d;
            out = {dx * f.zoom, dz * f.zoom, y};
        }
}

// 1 a corner with nothing drawn reached from outside the map through such ones: what lies round the ground, not a hole
std::vector<uint8_t> outsideOf(const FarField& f) {
    const int cols = f.w + 1, rows = f.h + 1;
    std::vector<uint8_t> outside(f.high.size(), 0);
    std::vector<uint32_t> open;
    const auto visit = [&](int i, int j) {
        if (i < 0 || j < 0 || i >= cols || j >= rows) return;
        const size_t at = cornerOf(f, i, j);
        if (outside[at] || !std::isnan(f.high[at])) return;
        outside[at] = 1;
        open.push_back(uint32_t(at));
    };
    for (int i = 0; i < cols; ++i) visit(i, 0), visit(i, rows - 1);
    for (int j = 0; j < rows; ++j) visit(0, j), visit(cols - 1, j);
    while (!open.empty()) {
        const int i = int(open.back() % uint32_t(cols)), j = int(open.back() / uint32_t(cols));
        open.pop_back();
        visit(i - 1, j), visit(i + 1, j), visit(i, j - 1), visit(i, j + 1);
    }
    return outside;
}

}  // namespace

FarField fieldOf(const FarMesh& ground, int w, int h, float zoom, float x, float z, float lift, float water) {
    FarField f;
    f.w = w, f.h = h, f.zoom = zoom, f.x = x, f.z = z;
    if (w <= 0 || h <= 0 || !(zoom > 0.0f)) return f;
    f.high.assign(size_t(w + 1) * size_t(h + 1), kNone);
    f.low = f.high;
    for (const FarVertex& v : ground.v) {
        size_t at = 0;
        if (!cornerAt(f, v, at)) continue;
        float &high = f.high[at], &low = f.low[at];
        high = std::isnan(high) ? v.pos[1] : std::min(high, v.pos[1]);  // up is -y
        low = std::isnan(low) ? v.pos[1] : std::max(low, v.pos[1]);
    }
    for (float& y : f.high) y = std::min(y, water) + lift;  // a NaN stays one
    for (float& y : f.low) y += lift;
    return f;
}

Edges edgesOf(const std::vector<FarField>& all, size_t self, float land) {
    Edges out;
    if (self >= all.size() || all[self].high.empty()) return out;
    const FarField& f = all[self];
    const std::vector<uint8_t> outside = outsideOf(f);
    out.drops.assign(f.high.size(), 0.0f);
    out.outX = out.outZ = out.drops;
    // past the ground's edge: a cell off the grid or by a corner with nothing
    const auto past = [&](int i, int j) {
        if (i < 0 || j < 0 || i >= f.w || j >= f.h) return true;
        const size_t a = cornerOf(f, i, j), b = cornerOf(f, i, j + 1);
        return outside[a] || outside[a + 1] || outside[b] || outside[b + 1];
    };
    constexpr float kFar = 1e9f;
    constexpr int kSide = 2 * kEdgeEase + 1;
    std::array<float, size_t(kSide) * size_t(kSide)> part;  // of an edge's drop at each corner round it
    for (int k = 0; k < kSide * kSide; ++k) {
        const float away = std::hypot(float(k % kSide - kEdgeEase), float(k / kSide - kEdgeEase));
        const float t = std::min(away / float(kEdgeEase), 1.0f);
        part[size_t(k)] = 1.0f - t * t * (3.0f - 2.0f * t);
    }
    for (int j = 0; j <= f.h; ++j)
        for (int i = 0; i <= f.w; ++i) {
            const size_t at = cornerOf(f, i, j);
            if (std::isnan(f.high[at])) continue;
            const float px = f.x + (float(i) - 0.5f * float(f.w)) * f.zoom;
            const float pz = f.z + (float(j) - 0.5f * float(f.h)) * f.zoom;
            bool open[4];  // the four cells round it: no ground of its own (0 left and near, 1 right, 2 far, 3 both)
            for (int k = 0; k < 4; ++k) open[k] = past(i - 1 + (k & 1), j - 1 + (k >> 1));
            float down = 0.0f, nearest = kFar;
            for (int k = 0; k < 4; ++k) {
                if (!open[k]) continue;
                // the quarter's sides with it, but one along its own ground
                const float sideX = open[k ^ 1] ? -kOn : kOn, sideZ = open[k ^ 2] ? -kOn : kOn;
                constexpr float kReach = float(kEdgeAcross);
                Quarter q{sideX, kReach, sideZ, kReach};
                if (!(k & 1)) q.x0 = -kReach, q.x1 = -sideX;
                if (!(k & 2)) q.z0 = -kReach, q.z1 = -sideZ;
                float off = kFar;
                Near to{0.0f, 0.0f, land};
                for (size_t other = 0; other < all.size(); ++other)
                    if (other != self) nearestIn(all[other], px, pz, q, off, to);
                down = std::max(down, to.height - f.low[at]);  // up is -y
                if (off < nearest) nearest = off, out.outX[at] = to.dx, out.outZ[at] = to.dz;
            }
            if (down <= 0.0f) continue;
            for (int v = std::max(j - kEdgeEase, 0); v <= std::min(j + kEdgeEase, f.h); ++v)
                for (int u = std::max(i - kEdgeEase, 0); u <= std::min(i + kEdgeEase, f.w); ++u) {
                    float& drop = out.drops[cornerOf(f, u, v)];
                    drop = std::max(drop, down * part[size_t((v - j + kEdgeEase) * kSide + u - i + kEdgeEase)]);
                }
        }
    for (size_t at = 0; at < out.drops.size(); ++at)
        if (std::isnan(f.high[at])) out.drops[at] = 0.0f;
    return out;
}

void reachOut(FarMesh& ground, const FarField& f, const Edges& edges) {
    if (edges.outX.empty() || edges.outX.size() != f.high.size()) return;
    for (FarVertex& v : ground.v) {
        size_t at = 0;
        if (cornerAt(f, v, at)) v.pos[0] += edges.outX[at], v.pos[2] += edges.outZ[at];
    }
}

void lower(gnd::Ground& g, const std::vector<float>& drops) {
    if (drops.size() != size_t(g.width + 1) * size_t(g.height + 1)) return;
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i) {
            gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
            for (int k = 0; k < 4; ++k)
                c.h[k] += drops[size_t(j + (k >> 1)) * size_t(g.width + 1) + size_t(i + (k & 1))];
        }
}

void lower(std::vector<rsw::Model>& models, const FarField& f, const std::vector<float>& drops) {
    if (drops.empty() || drops.size() != f.high.size()) return;
    for (rsw::Model& m : models) {
        const float gx = m.pos[0] / f.zoom + 0.5f * float(f.w), gz = m.pos[2] / f.zoom + 0.5f * float(f.h);
        if (!(gx >= 0.0f && gz >= 0.0f && gx <= float(f.w) && gz <= float(f.h))) continue;
        const int i = std::min(int(gx), f.w - 1), j = std::min(int(gz), f.h - 1);
        const float u = gx - float(i), v = gz - float(j);
        const float* a = &drops[cornerOf(f, i, j)];
        const float* b = &drops[cornerOf(f, i, j + 1)];
        m.pos[1] += (a[0] + (a[1] - a[0]) * u) * (1.0f - v) + (b[0] + (b[1] - b[0]) * u) * v;
    }
}

}  // namespace uagfx::realhz
