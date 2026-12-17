#include "core/seam_lifts.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace uagfx::seamlift {

std::vector<Seam> seamsOf(const gnd::Ground& ours, const std::vector<nearring::Piece>& pieces, float ourLevel,
                          const std::vector<float>& levels) {
    const int w = ours.width, h = ours.height;
    if (w <= 0 || h <= 0 || ours.cells.size() < size_t(w) * size_t(h)) return {};
    // the merged grid's owners as merge lays them: ours its whole rectangle, then each piece's cells with ground
    // where none is yet
    std::vector<int> px(pieces.size()), py(pieces.size());
    int minX = 0, minY = 0, maxX = w, maxY = h;
    for (size_t p = 0; p < pieces.size(); ++p) {
        const gnd::Ground& g = *pieces[p].g;
        nearring::firstCellOf(ours, pieces[p], px[p], py[p]);
        minX = std::min(minX, px[p]), minY = std::min(minY, py[p]);
        maxX = std::max(maxX, px[p] + g.width), maxY = std::max(maxY, py[p] + g.height);
    }
    const int W = maxX - minX, H = maxY - minY, ox = -minX, oy = -minY;
    std::vector<int16_t> owner(size_t(W) * size_t(H), int16_t(-2));
    std::vector<int32_t> local(owner.size(), -1);  // its cell in its owner's ground
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const size_t at = size_t(j + oy) * size_t(W) + size_t(i + ox);
            owner[at] = -1, local[at] = int32_t(j * w + i);
        }
    for (size_t p = 0; p < pieces.size(); ++p) {
        const gnd::Ground& g = *pieces[p].g;
        if (g.cells.size() < size_t(g.width) * size_t(g.height)) continue;
        for (int j = 0; j < g.height; ++j)
            for (int i = 0; i < g.width; ++i) {
                if (g.cells[size_t(j) * size_t(g.width) + size_t(i)].top < 0) continue;
                const size_t at = size_t(py[p] + oy + j) * size_t(W) + size_t(px[p] + ox + i);
                if (owner[at] != -2) continue;
                owner[at] = int16_t(p), local[at] = int32_t(j * g.width + i);
            }
    }
    // from (x, y) along (sx, sy) while its owner's: its first cell with ground within kReach - 0 none, 1 dry, 2 under
    // its water (up is -y: its corners' mean deeper than the level)
    const auto sideOf = [&](int x, int y, int sx, int sy, int o) {
        for (int k = 0; k < kReach; ++k, x += sx, y += sy) {
            if (x < 0 || y < 0 || x >= W || y >= H) return 0;
            const size_t at = size_t(y) * size_t(W) + size_t(x);
            if (owner[at] != o) return 0;
            if (local[at] < 0) continue;
            const gnd::Ground& g = o < 0 ? ours : *pieces[size_t(o)].g;
            const gnd::Cell& c = g.cells[size_t(local[at])];
            if (c.top < 0) continue;
            const float lift = o < 0 ? 0.0f : pieces[size_t(o)].lift;
            const float level = o < 0 ? ourLevel : (size_t(o) < levels.size() ? levels[size_t(o)] : std::nanf(""));
            const float y = (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f + lift;
            return std::isfinite(level) && y > level ? 2 : 1;
        }
        return 0;
    };
    std::map<std::pair<int, int>, Seam> seams;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int a = owner[size_t(y) * size_t(W) + size_t(x)];
            if (a < -1) continue;
            for (int d = 0; d < 2; ++d) {
                const int sx = d == 0 ? 1 : 0, sy = d == 0 ? 0 : 1;
                const int nx = x + sx, ny = y + sy;
                if (nx >= W || ny >= H) continue;
                const int b = owner[size_t(ny) * size_t(W) + size_t(nx)];
                if (b < -1 || b == a) continue;
                const int sa = sideOf(x, y, -sx, -sy, a), sb = sideOf(nx, ny, sx, sy, b);
                if (!sa || !sb) continue;
                Seam& s = seams[{std::min(a, b), std::max(a, b)}];
                s.p = std::min(a, b), s.q = std::max(a, b);
                ++s.pairs;
                if (sa == 2 && sb == 2) ++s.wet;
            }
        }
    std::vector<Seam> out;
    for (const auto& [key, s] : seams)
        if (s.pairs >= kLeast) out.push_back(s);
    return out;
}

std::vector<float> spread(const std::vector<Seam>& seams, const std::vector<float>& moved,
                          const std::vector<uint8_t>& held, float prior) {
    const size_t pieces = moved.size();
    std::vector<float> out(pieces, 0.0f);
    std::vector<int> at(pieces, -1);  // a free piece's unknown
    int n = 0;
    for (size_t p = 0; p < pieces; ++p)
        if (!(p < held.size() && held[p])) at[p] = n++;
    if (!n) return out;
    const auto unknown = [&](int p) { return p >= 0 && size_t(p) < pieces ? at[size_t(p)] : -1; };
    // a held one's change its own, ours' and a free one's (its unknown) 0
    const auto fixedOf = [&](int p) {
        return p >= 0 && size_t(p) < pieces && at[size_t(p)] < 0 ? double(moved[size_t(p)]) : 0.0;
    };
    // the normal equations of the sum: weight x (q's change - p's change)² + prior x each change²
    std::vector<double> a(size_t(n) * size_t(n), 0.0), b(size_t(n), 0.0);
    for (int i = 0; i < n; ++i) a[size_t(i) * size_t(n) + size_t(i)] = std::max(double(prior), 1e-6);
    for (const Seam& s : seams) {
        const size_t wet = std::min(s.wet, s.pairs);
        const double wt = double(s.pairs - wet) + double(kWetWeight) * double(wet);
        const int P = unknown(s.p), Q = unknown(s.q);
        if (P < 0 && Q < 0) continue;
        if (Q >= 0) {
            a[size_t(Q) * size_t(n) + size_t(Q)] += wt;
            if (P >= 0) a[size_t(Q) * size_t(n) + size_t(P)] -= wt;
            else b[size_t(Q)] += wt * fixedOf(s.p);
        }
        if (P >= 0) {
            a[size_t(P) * size_t(n) + size_t(P)] += wt;
            if (Q >= 0) a[size_t(P) * size_t(n) + size_t(Q)] -= wt;
            else b[size_t(P)] += wt * fixedOf(s.q);
        }
    }
    // Gauss with the largest pivot of each column
    for (int c = 0; c < n; ++c) {
        int best = c;
        for (int r = c + 1; r < n; ++r)
            if (std::fabs(a[size_t(r) * size_t(n) + size_t(c)]) > std::fabs(a[size_t(best) * size_t(n) + size_t(c)]))
                best = r;
        if (best != c) {
            for (int k = 0; k < n; ++k)
                std::swap(a[size_t(c) * size_t(n) + size_t(k)], a[size_t(best) * size_t(n) + size_t(k)]);
            std::swap(b[size_t(c)], b[size_t(best)]);
        }
        const double pivot = a[size_t(c) * size_t(n) + size_t(c)];
        if (std::fabs(pivot) < 1e-12) continue;
        for (int r = c + 1; r < n; ++r) {
            const double f = a[size_t(r) * size_t(n) + size_t(c)] / pivot;
            if (f == 0.0) continue;
            for (int k = c; k < n; ++k)
                a[size_t(r) * size_t(n) + size_t(k)] -= f * a[size_t(c) * size_t(n) + size_t(k)];
            b[size_t(r)] -= f * b[size_t(c)];
        }
    }
    std::vector<double> x(size_t(n), 0.0);
    for (int r = n - 1; r >= 0; --r) {
        double v = b[size_t(r)];
        for (int k = r + 1; k < n; ++k) v -= a[size_t(r) * size_t(n) + size_t(k)] * x[size_t(k)];
        const double pivot = a[size_t(r) * size_t(n) + size_t(r)];
        x[size_t(r)] = std::fabs(pivot) < 1e-12 ? 0.0 : v / pivot;
    }
    for (size_t p = 0; p < pieces; ++p)
        if (at[p] >= 0) out[p] = float(x[size_t(at[p])]);
    return out;
}

bool oneSea(float ourLevel, float level) {
    return std::isfinite(ourLevel) && std::isfinite(level) && std::fabs(level - ourLevel) < kOneSea;
}

}  // namespace uagfx::seamlift
