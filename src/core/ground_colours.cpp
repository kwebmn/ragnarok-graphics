#include "core/ground_colours.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "core/outskirts.hpp"

namespace uagfx::groundcolours {

void normalOf(const gnd::Ground& g, int x, int y, int k, float apart, float out[3],
              const std::vector<uint8_t>* gone) {
    out[0] = 0.0f, out[1] = 1.0f, out[2] = 0.0f;
    if (x < 0 || y < 0 || x >= g.width || y >= g.height || g.cells.size() < size_t(g.width) * size_t(g.height)) return;
    const gnd::Cell& own = g.cells[size_t(y) * size_t(g.width) + size_t(x)];
    if (own.top < 0) return;
    const int gx = x + (k & 1), gy = y + (k >> 1);
    float sum[3] = {0.0f, 0.0f, 0.0f};
    for (int cy = std::max(gy - 1, 0); cy <= std::min(gy, g.height - 1); ++cy)
        for (int cx = std::max(gx - 1, 0); cx <= std::min(gx, g.width - 1); ++cx) {
            const size_t at = size_t(cy) * size_t(g.width) + size_t(cx);
            const gnd::Cell& c = g.cells[at];
            const int corner = (gx - cx) | (gy - cy) << 1;
            if (c.top < 0 || !(std::fabs(c.h[corner] - own.h[k]) <= apart)) continue;
            if (gone && at < gone->size() && (*gone)[at]) continue;
            for (int t = 0; t < 2; ++t) {
                if (corner == (t ? 0 : 3)) continue;  // the triangle not at that corner
                // the heights' change along x and z over the triangle 0 1 2, then 1 3 2
                const float dx = t ? c.h[3] - c.h[2] : c.h[1] - c.h[0], dz = t ? c.h[3] - c.h[1] : c.h[2] - c.h[0];
                const float l = std::sqrt(dx * dx + g.zoom * g.zoom + dz * dz);
                if (!(l > 0.0f)) continue;
                sum[0] -= dx / l, sum[1] += g.zoom / l, sum[2] -= dz / l;
            }
        }
    const float l = std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
    if (!(l > 0.0f)) return;
    for (int a = 0; a < 3; ++a) out[a] = sum[a] / l;
}

uint32_t easedTint(uint32_t tint, uint32_t mean, float cells) {
    float t = std::clamp(cells / kTintFade, 0.0f, 1.0f);
    t = t * t * (3.0f - 2.0f * t);
    uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const float a = float((tint >> shift) & 0xFFu), b = float((mean >> shift) & 0xFFu);
        out |= uint32_t(a + (b - a) * t + 0.5f) << shift;
    }
    return out;
}

Corners cornersOf(const gnd::Ground& g, const terrain::Sun& sun, const std::vector<uint8_t>& filler,
                  float waterLevel) {
    Corners c;
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return c;
    const auto cellAt = [w](int x, int y) { return size_t(y) * size_t(w) + size_t(x); };
    const auto top = [&](int x, int y) -> const gnd::Surface* {
        if (x < 0 || y < 0 || x >= w || y >= h) return nullptr;
        const int s = g.cells[cellAt(x, y)].top;
        return s >= 0 && size_t(s) < g.surfaces.size() ? &g.surfaces[size_t(s)] : nullptr;
    };
    const auto land = [&](int x, int y) {
        return top(x, y) && (cellAt(x, y) >= filler.size() || !filler[cellAt(x, y)]);
    };
    std::vector<uint8_t> black(g.textures.size(), 0);
    for (size_t t = 0; t < black.size(); ++t) black[t] = outskirts::fillerTexture(g.textures[t]) ? 1 : 0;
    const auto under = [&](int x, int y) {  // the map's water (NaN: none)
        const float* at = g.cells[cellAt(x, y)].h;
        return 0.25f * (at[0] + at[1] + at[2] + at[3]) > waterLevel;
    };
    // 3.0.27-beta.48: a pit's of the makers' own (outskirts::pitsOf) - black whatever its colour
    const auto pit = [&](int x, int y) {
        const int t = top(x, y)->texture;
        return t >= 0 && size_t(t) < black.size() && black[size_t(t)] != 0 && !under(x, y);
    };
    double sum[3][3] = {};
    size_t cells[3] = {};  // the dry ones, those under the water, the dry ones in the makers' dark paint
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!land(x, y) || pit(x, y)) continue;
            const uint32_t tint = top(x, y)->color;
            const uint32_t most = std::max({(tint >> 16) & 0xFFu, (tint >> 8) & 0xFFu, tint & 0xFFu});
            const int kind = under(x, y) ? 1 : most <= outskirts::kDarkMost ? 2 : 0;
            for (int k = 0; k < 3; ++k) sum[kind][k] += double((tint >> (16 - 8 * k)) & 0xFFu);
            ++cells[kind];
        }
    const auto meanOf = [&](int kind) {
        if (!(kind ? cells[1] : cells[0] + cells[2])) kind = 1 - kind;
        const bool paint = !kind && cells[2] > cells[0];  // most of it: the ground's own look
        const size_t count = cells[kind] + (paint ? cells[2] : 0);
        if (!count) return 0xFFFFFFFFu;
        uint32_t out = 0xFF000000u;
        for (int k = 0; k < 3; ++k)
            out |= uint32_t((sum[kind][k] + (paint ? sum[2][k] : 0.0)) / double(count) + 0.5) << (16 - 8 * k);
        return out;
    };
    c.mean = meanOf(0), c.meanUnder = meanOf(1), c.waterLevel = waterLevel;

    const size_t row = size_t(w + 1), n = row * size_t(h + 1);
    c.game.assign(n, 0xFF000000u), c.land.assign(n, 0xFF000000u), c.tint.assign(n, 0u);
    c.at.assign(n, std::numeric_limits<float>::quiet_NaN());
    // the cells round a corner, its own first: which of their corners it is
    static const int kRound[4][3] = {{0, 0, 0}, {-1, 0, 1}, {0, -1, 2}, {-1, -1, 3}};
    std::vector<uint32_t> queue;
    std::vector<uint8_t> dark(n, 0);  // a corner of a hole's: nothing lit there
    for (int j = 0; j <= h; ++j)
        for (int i = 0; i <= w; ++i) {
            const size_t at = size_t(j) * row + size_t(i);
            float into[3];
            if (const gnd::Surface* own = top(i, j)) {
                normalOf(g, i, j, 0, 0.0f, into);
                c.game[at] = terrain::lit(own->color, sun, into);
            }
            const uint8_t kind = i < w && j < h && cellAt(i, j) < filler.size() ? filler[cellAt(i, j)] : uint8_t(0);
            dark[at] = kind == outskirts::kHole ? 1 : 0;
            for (const auto& r : kRound) {
                if (!land(i + r[0], j + r[1])) continue;
                normalOf(g, i + r[0], j + r[1], r[2], 0.0f, into, &filler);
                c.tint[at] = top(i + r[0], j + r[1])->color | 0xFF000000u;
                c.land[at] = dark[at] ? c.game[at] : terrain::lit(c.tint[at], sun, into);
                c.at[at] = g.cells[cellAt(i + r[0], j + r[1])].h[r[2]];
                queue.push_back(uint32_t(at));
                break;
            }
            if (!c.tint[at]) continue;
            bool pits = true;  // no land there but a pit's: the filler by it begins in its black
            for (const auto& r : kRound) pits = pits && (!land(i + r[0], j + r[1]) || pit(i + r[0], j + r[1]));
            if (pits) c.tint[at] = c.land[at] = 0xFF000000u;
        }
    // past those a cell a step, 8 ways: the nearest one's
    std::vector<uint32_t> from(n, 0xFFFFFFFFu), steps(n, 0);
    for (const uint32_t at : queue) from[at] = at;
    for (size_t k = 0; k < queue.size(); ++k) {
        const uint32_t at = queue[k];
        const int i = int(at % uint32_t(row)), j = int(at / uint32_t(row));
        for (int y = std::max(j - 1, 0); y <= std::min(j + 1, h); ++y)
            for (int x = std::max(i - 1, 0); x <= std::min(i + 1, w); ++x) {
                const uint32_t to = uint32_t(y) * uint32_t(row) + uint32_t(x);
                if (from[to] != 0xFFFFFFFFu) continue;
                from[to] = from[at], steps[to] = steps[at] + 1;
                queue.push_back(to);
            }
    }
    for (size_t at = 0; at < n; ++at) {
        if (c.tint[at] && steps[at] == 0) continue;
        const int i = int(at % row), j = int(at / row);
        c.tint[at] = from[at] == 0xFFFFFFFFu ? c.mean : easedTint(c.tint[from[at]], c.mean, float(steps[at]));
        float into[3] = {0.0f, 1.0f, 0.0f};
        for (const auto& r : kRound) {  // what is drawn there all the same: the filler's, the black border's
            if (!top(i + r[0], j + r[1])) continue;
            normalOf(g, i + r[0], j + r[1], r[2], 0.0f, into);
            break;
        }
        if (!dark[at]) c.land[at] = terrain::lit(c.tint[at], sun, into);
    }
    return c;
}

size_t mendWhiteEdge(gnd::Ground& g, std::vector<WhiteCell>* was) {
    const int w = g.width, h = g.height;
    if (w < 3 || h < 3 || g.cells.size() != size_t(w) * size_t(h)) return 0;
    const auto topAt = [&](int x, int y) -> int32_t& { return g.cells[size_t(y) * size_t(w) + size_t(x)].top; };
    struct Tint {
        bool ground = false;
        int c[3] = {}, least = 0, most = 0;
    };
    const auto tintOf = [&](int32_t top) {
        Tint t;
        if (top < 0 || size_t(top) >= g.surfaces.size()) return t;
        const uint32_t color = g.surfaces[size_t(top)].color;
        t.ground = true;
        for (int k = 0; k < 3; ++k) t.c[k] = int(color >> (16 - 8 * k) & 255u);
        t.least = std::min({t.c[0], t.c[1], t.c[2]}), t.most = std::max({t.c[0], t.c[1], t.c[2]});
        return t;
    };
    // the paint goes on inside by a step of the brush (32) at the most: a dark line of the makers' there is none
    constexpr int kWhite = 250, kPainted = 235, kNotBlack = 64, kStep = 40;
    size_t changed = 0;
    for (int side = 0; side < 4; ++side) {  // south, north, west, east
        const bool rows = side < 2;
        const int length = rows ? w : h;
        const int edge = side == 1 ? h - 1 : side == 3 ? w - 1 : 0, in = edge == 0 ? 1 : -1, behind = edge + in;
        const auto at = [&](int i, int line) -> int32_t& { return rows ? topAt(i, line) : topAt(line, i); };
        const auto left = [&](int i) {  // left white by the brush
            const Tint own = tintOf(at(i, edge)), next = tintOf(at(i, behind)), on = tintOf(at(i, behind + in));
            if (!own.ground || own.least < kWhite || !next.ground || next.most > kPainted || next.most < kNotBlack)
                return false;
            for (int k = 0; k < 3; ++k)
                if (!on.ground || std::abs(on.c[k] - next.c[k]) > kStep) return false;
            return true;
        };
        for (int i = 0; i < length;) {
            int end = i;
            while (end < length && left(end)) ++end;
            if (end - i >= kWhiteRow)
                for (int k = i; k < end; ++k) {
                    gnd::Surface s = g.surfaces[size_t(at(k, edge))];
                    const int x = rows ? k : edge, y = rows ? edge : k;
                    if (was) was->push_back({uint32_t(y) * uint32_t(w) + uint32_t(x), s.color});
                    s.color = g.surfaces[size_t(at(k, behind))].color;
                    at(k, edge) = int32_t(g.surfaces.size());
                    g.surfaces.push_back(s), ++changed;
                }
            i = std::max(end, i + 1);
        }
    }
    return changed;
}

void gameWhite(Corners& corners, const gnd::Ground& g, const terrain::Sun& sun, const std::vector<WhiteCell>& was) {
    if (g.width <= 0) return;
    for (const WhiteCell& white : was) {
        const int x = int(white.cell % uint32_t(g.width)), y = int(white.cell / uint32_t(g.width));
        const size_t at = size_t(y) * size_t(g.width + 1) + size_t(x);
        if (y >= g.height || at >= corners.game.size()) continue;
        float into[3];
        normalOf(g, x, y, 0, 0.0f, into);
        corners.game[at] = terrain::lit(white.color, sun, into);
    }
}

}  // namespace uagfx::groundcolours
