#include "core/land_rim.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace uagfx::landrim {
namespace {

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float hash01(int x, int y) {
    uint32_t h = uint32_t(x) * 0x9E3779B1u ^ uint32_t(y) * 0x85EBCA77u;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    h = (h ^ (h >> 12)) * 0x297A2D39u;
    return float((h ^ (h >> 15)) >> 8) / 16777216.0f;
}

// 0-1, smooth over some eight cells
float wander(int cx, int cy) {
    constexpr float kOver = 8.0f;
    const float x = float(cx) / kOver, y = float(cy) / kOver;
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    const float fx = smooth(x - float(ix)), fy = smooth(y - float(iy));
    const float a = hash01(ix, iy), b = hash01(ix + 1, iy), c = hash01(ix, iy + 1), d = hash01(ix + 1, iy + 1);
    return (a + (b - a) * fx) * (1.0f - fy) + (c + (d - c) * fx) * fy;
}

}  // namespace

bool cellOf(const gnd::Ground& g, size_t at, Cell& out) {
    if (at >= g.cells.size() || g.cells[at].top < 0 || size_t(g.cells[at].top) >= g.surfaces.size()) return false;
    const gnd::Surface& s = g.surfaces[size_t(g.cells[at].top)];
    out.texture = s.texture;
    std::copy_n(s.u, 4, out.u);
    std::copy_n(s.v, 4, out.v);
    out.lightmap = size_t(s.lightmap) < g.lightmaps.size() ? int(s.lightmap) : -1;
    return s.texture >= 0;
}

Rim::Rim(const Shown& shown, const std::function<bool(int x, int y)>& land, int ox, int oy, int side)
    : ox_(ox), oy_(oy), side_(side) {
    if (!shown || !land || side <= 0) return;
    const int left = ox - kReach, low = oy - kReach, wide = side + 2 * kReach;
    std::vector<int32_t> number(size_t(wide) * size_t(wide), -1);
    std::vector<Cell> cells;
    for (int y = 0; y < wide; ++y)
        for (int x = 0; x < wide; ++x) {
            Cell c;
            if (!shown(left + x, low + y, c)) continue;
            number[size_t(y) * size_t(wide) + size_t(x)] = int32_t(cells.size());
            cells.push_back(c);
        }
    if (cells.empty() || cells.size() == number.size()) return;
    const auto isShown = [&](int x, int y) {  // off the window: taken for shown, no edge of its own
        return x < 0 || y < 0 || x >= wide || y >= wide || number[size_t(y) * size_t(wide) + size_t(x)] >= 0;
    };
    std::vector<std::pair<int, int>> edge;  // the ground's cells beside one with none, row by row
    for (int y = 0; y < wide; ++y)
        for (int x = 0; x < wide; ++x) {
            if (!isShown(x, y)) continue;
            bool open = false;
            for (int k = 0; k < 9 && !open; ++k) open = !isShown(x + k % 3 - 1, y + k / 3 - 1);
            if (open) edge.push_back({left + x, low + y});
        }
    shows_.assign(size_t(side + 1) * size_t(side + 1), 0.0f);
    bool any = false;
    for (int cy = oy; cy <= oy + side; ++cy)
        for (int cx = ox; cx <= ox + side; ++cx) {
            int least = kReach * kReach;
            for (const auto& [x, y] : edge) {
                const int dx = std::max({x - cx, cx - x - 1, 0}), dy = std::max({y - cy, cy - y - 1, 0});
                least = std::min(least, dx * dx + dy * dy);
            }
            float& at = shows_[size_t(cy - oy) * size_t(side + 1) + size_t(cx - ox)];
            const float far = kCells * (kLeast + (kMost - kLeast) * wander(cx, cy));
            at = least >= kReach * kReach ? 0.0f : 1.0f - smooth(std::sqrt(float(least)) / far);
            any = any || at > 0.0f;
        }
    if (!any) {
        shows_.clear();
        return;
    }
    for (int y = oy; y < oy + side; ++y)
        for (int x = ox; x < ox + side; ++x) {
            if (shows(x, y) + shows(x + 1, y) + shows(x, y + 1) + shows(x + 1, y + 1) <= 0.0f) continue;
            if (isShown(x - left, y - low) || !land(x, y)) continue;
            // its nearest cell of the ground - of two as near the one straight across; the first of the rows
            int bestX = 0, bestY = 0, best = INT32_MAX, straight = 0;
            for (const auto& [ex, ey] : edge) {
                const int dx = x - ex, dy = y - ey, d = dx * dx + dy * dy, s = std::max(std::abs(dx), std::abs(dy));
                if (d < best || (d == best && s > straight)) best = d, straight = s, bestX = ex, bestY = ey;
            }
            if (best == INT32_MAX) continue;
            const int dx = x - bestX, dy = y - bestY;
            const auto into = [](int from, int by) {
                return by > 0 ? from - (by - 1) : by < 0 ? from - (by + 1) : from;
            };
            const int sx = into(bestX, dx), sy = into(bestY, dy);
            Cell c;
            const bool within = sx >= left && sy >= low && sx < left + wide && sy < low + wide;
            const int32_t own = within ? number[size_t(sy - low) * size_t(wide) + size_t(sx - left)] : -1;
            if (own >= 0)
                c = cells[size_t(own)];
            else if (within || !shown(sx, sy, c))
                c = cells[size_t(number[size_t(bestY - low) * size_t(wide) + size_t(bestX - left)])];
            Quad q;
            q.x = x, q.y = y;
            q.cell.texture = c.texture, q.cell.lightmap = c.lightmap;
            q.turned = (dx != 0 ? 1 : 0) | (dy != 0 ? 2 : 0);
            for (int k = 0; k < 4; ++k) q.cell.u[k] = c.u[k ^ q.turned], q.cell.v[k] = c.v[k ^ q.turned];
            quads.push_back(q);
        }
}

float Rim::shows(int cx, int cy) const {
    if (shows_.empty() || cx < ox_ || cy < oy_ || cx > ox_ + side_ || cy > oy_ + side_) return 0.0f;
    return shows_[size_t(cy - oy_) * size_t(side_ + 1) + size_t(cx - ox_)];
}

}  // namespace uagfx::landrim
