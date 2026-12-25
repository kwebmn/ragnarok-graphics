#include "core/land_rim.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <utility>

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

// The cliffs standing off the edge: their cells no way of cliff cells of kReach steps at the most leads from to one the
// ground goes over the edge from - told by the ground itself, whichever square asks
class Cliffs {
public:
    Cliffs(Shown ground, Rim::Opens goesOver) : ground_(std::move(ground)), goesOver_(std::move(goesOver)) {}
    bool off(int x, int y) const {
        if (!cliff(x, y)) return false;
        constexpr int kSpan = 2 * kReach + 1;
        std::array<uint8_t, size_t(kSpan) * size_t(kSpan)> seen{};
        std::vector<std::array<int, 2>> now{{x, y}}, next;
        seen[seen.size() / 2] = 1;
        for (int step = 0; step <= kReach && !now.empty(); ++step, now.swap(next)) {
            next.clear();
            for (const auto& [cx, cy] : now)
                for (int k = 0; k < 9; ++k) {
                    const int nx = cx + k % 3 - 1, ny = cy + k / 3 - 1;
                    if (!any(nx, ny) && goesOver_(cx, cy, nx, ny)) return false;
                    if (step == kReach || !cliff(nx, ny)) continue;
                    uint8_t& at = seen[size_t(ny - y + kReach) * size_t(kSpan) + size_t(nx - x + kReach)];
                    if (!at) at = 1, next.push_back({nx, ny});
                }
        }
        return true;
    }

private:
    uint8_t of(int x, int y) const {  // 0 no ground, 1 ground, 2 a cliff
        const auto [it, asked] = known_.try_emplace({x, y}, uint8_t(0));
        Cell c;
        if (asked && ground_(x, y, c)) it->second = c.cliff ? 2 : 1;
        return it->second;
    }
    bool any(int x, int y) const { return of(x, y) != 0; }
    bool cliff(int x, int y) const { return of(x, y) == 2; }
    Shown ground_;
    Rim::Opens goesOver_;
    mutable std::map<std::pair<int, int>, uint8_t> known_;
};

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

std::vector<uint8_t> cliffPictures(const gnd::Ground& g, const std::vector<int16_t>& map, int maps) {
    const size_t pictures = g.textures.size();
    std::vector<uint32_t> cells(pictures * size_t(std::max(maps, 1)), 0), steep(cells.size(), 0);
    for (size_t i = 0; i < g.cells.size(); ++i) {
        const gnd::Cell& c = g.cells[i];
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) continue;
        const int picture = g.surfaces[size_t(c.top)].texture, of = i < map.size() ? map[i] : 0;
        if (picture < 0 || size_t(picture) >= pictures || of < 0 || of >= maps) continue;
        const size_t at = size_t(of) * pictures + size_t(picture);
        const auto [low, high] = std::minmax_element(c.h, c.h + 4);
        ++cells[at], steep[at] += *high - *low > kSteep ? 1 : 0;
    }
    std::vector<uint8_t> cliffs(cells.size(), 0);
    for (size_t k = 0; k < cells.size(); ++k) cliffs[k] = cells[k] && steep[k] * 2 >= cells[k] ? 1 : 0;
    return cliffs;
}

Rim::Rim(const Shown& shown, const std::function<bool(int x, int y)>& land, int ox, int oy, int side,
         const Opens& opens, const Laid& laid)
    : ox_(ox), oy_(oy), side_(side) {
    if (!shown || !land || side <= 0) return;
    const int left = ox - kReach, low = oy - kReach, wide = side + 2 * kReach;
    std::vector<int32_t> number(size_t(wide) * size_t(wide), -1);
    std::vector<Cell> cells;
    bool cliffs = false;
    for (int y = 0; y < wide; ++y)
        for (int x = 0; x < wide; ++x) {
            Cell c;
            if (!shown(left + x, low + y, c)) continue;
            number[size_t(y) * size_t(wide) + size_t(x)] = int32_t(cells.size());
            cells.push_back(c);
            cliffs = cliffs || c.cliff;
        }
    if (cells.empty() || cells.size() == number.size()) return;
    const auto isShown = [&](int x, int y) {  // off the window: taken for shown, no edge of its own
        return x < 0 || y < 0 || x >= wide || y >= wide || number[size_t(y) * size_t(wide) + size_t(x)] >= 0;
    };
    // from the ground's cell (x, y) to the one beside it with none
    const Rim::Opens goesOver = [&](int x, int y, int nx, int ny) {
        return !opens || ((x == nx) != (y == ny) && land(nx, ny) && opens(x, y, nx, ny));
    };
    std::vector<std::pair<int, int>> edge;  // the ground's cells beside one with none, row by row
    for (int y = 0; y < wide; ++y)
        for (int x = 0; x < wide; ++x) {
            if (!isShown(x, y)) continue;
            bool open = false;
            for (int k = 0; k < 9 && !open; ++k) {
                const int nx = x + k % 3 - 1, ny = y + k / 3 - 1;
                open = !isShown(nx, ny) && goesOver(left + x, low + y, left + nx, low + ny);
            }
            if (open) edge.push_back({left + x, low + y});
        }
    if (edge.empty()) return;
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
            if (at < 0.5f / 255.0f) at = 0.0f;  // none in a vertex's colour
            any = any || at > 0.0f;
        }
    if (!any) {
        shows_.clear();
        return;
    }
    // the ground's cell there, off the window too; false: none
    const auto groundAt = [&](int x, int y, Cell& c) {
        const int wx = x - left, wy = y - low;
        if (wx < 0 || wy < 0 || wx >= wide || wy >= wide) return shown(x, y, c);
        const int32_t own = number[size_t(wy) * size_t(wide) + size_t(wx)];
        if (own >= 0) c = cells[size_t(own)];
        return own >= 0;
    };
    const Cliffs standing(groundAt, goesOver);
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
            const int dx = x - bestX, dy = y - bestY, over = (dx != 0 ? 1 : 0) | (dy != 0 ? 2 : 0);
            // the ground's cells from the edge in, as many as the land's from it: the last of them mirrored here
            const int steps = std::max(std::abs(dx), std::abs(dy)) - 1;
            const auto into = [steps](int from, int by, int step) {
                const int whole = by > 0 ? by - 1 : by < 0 ? by + 1 : 0;
                return from - (steps > 0 ? int(std::lround(double(whole) * step / steps)) : 0);
            };
            Cell own;
            const bool told = laid && laid(x, y, bestX, bestY, own);
            const auto before = [&](int gx, int gy) {  // whether they end before this one
                if (!told) return cliffs && standing.off(gx, gy);
                Cell its;  // their light alone: a cliff's would lie as a dark band on the level ground
                return !groundAt(gx, gy, its) || its.cliff;
            };
            int step = steps;
            bool back = false;
            for (int k = 1; k <= steps; ++k) {  // a cliff off the edge: the ground before it, there and back
                if (!before(into(bestX, dx, k), into(bestY, dy, k))) continue;
                step = steps % (2 * k), back = step >= k;
                if (back) step = 2 * k - 1 - step;
                break;
            }
            Cell c;
            if (!groundAt(into(bestX, dx, step), into(bestY, dy, step), c)) groundAt(bestX, bestY, c);
            Quad q;
            q.x = x, q.y = y;
            q.cell.texture = c.texture, q.cell.lightmap = c.lightmap, q.cell.cliff = c.cliff;
            q.turned = back ? 0 : over;
            for (int k = 0; k < 4; ++k) q.cell.u[k] = c.u[k ^ q.turned], q.cell.v[k] = c.v[k ^ q.turned];
            if (told) {
                q.cell.texture = own.texture;
                std::copy_n(own.u, 4, q.cell.u), std::copy_n(own.v, 4, q.cell.v);
            }
            quads.push_back(q);
        }
}

float Rim::shows(int cx, int cy) const {
    if (shows_.empty() || cx < ox_ || cy < oy_ || cx > ox_ + side_ || cy > oy_ + side_) return 0.0f;
    return shows_[size_t(cy - oy_) * size_t(side_ + 1) + size_t(cx - ox_)];
}

}  // namespace uagfx::landrim
