#include "core/far_tiles.hpp"

#include <algorithm>
#include <cmath>

#include "core/outskirts.hpp"

namespace uagfx::fartiles {

int texelsOfCell(float dmin) { return dmin < kNearCells ? kNearTexels : kFarTexels; }

float uvOf(float in, int cells, int side) {
    if (cells <= 0 || side <= 1) return 0.5f;
    return (0.5f + in / float(cells) * float(side - 1)) / float(side);
}

uint32_t sample(const Texture& t, float u, float v, int level) {
    if (!t.levels || t.levels->empty() || t.width <= 0 || t.height <= 0) return 0;
    level = std::clamp(level, 0, int(t.levels->size()) - 1);
    const int w = std::max(t.width >> level, 1), h = std::max(t.height >> level, 1);
    const std::vector<uint32_t>& px = (*t.levels)[size_t(level)];
    if (px.size() < size_t(w) * size_t(h)) return 0;
    const float x = u * float(w) - 0.5f, y = v * float(h) - 0.5f;
    const float fx0 = std::floor(x), fy0 = std::floor(y);
    const float fx = x - fx0, fy = y - fy0;
    const auto wrap = [](long a, int n) { return int(((a % n) + n) % n); };
    const int x0 = wrap(long(fx0), w), x1 = wrap(long(fx0) + 1, w);
    const int y0 = wrap(long(fy0), h), y1 = wrap(long(fy0) + 1, h);
    const uint32_t a = px[size_t(y0) * size_t(w) + size_t(x0)], b = px[size_t(y0) * size_t(w) + size_t(x1)];
    const uint32_t c = px[size_t(y1) * size_t(w) + size_t(x0)], d = px[size_t(y1) * size_t(w) + size_t(x1)];
    uint32_t out = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        const float ca = float((a >> sh) & 255u), cb = float((b >> sh) & 255u);
        const float cc = float((c >> sh) & 255u), cd = float((d >> sh) & 255u);
        const float top = ca + (cb - ca) * fx, bottom = cc + (cd - cc) * fx;
        out |= uint32_t(std::clamp(int(top + (bottom - top) * fy + 0.5f), 0, 255)) << sh;
    }
    return out;
}

namespace {

constexpr unsigned kBlackTint = 8;  // a surface's colour this dark in each channel: black (outskirts::kBlackMost)

// a black surface's colour (3.0.24-beta.155, cmd_fild06's south: 9 rows blackened, healFiller's kBlackEdge 6) the
// makers' darkened edge, never drawn for a next map - white: its picture as it is. 3.0.27-beta.44: and that of their
// border not black (Source::border; `cell` of its cells)
uint32_t tintOf(const Source& s, size_t cell, const gnd::Surface& sf) {
    if (cell < s.border.size() && s.border[cell]) return 0xFFFFFFFFu;
    const bool black = ((sf.color >> 16) & 255u) <= kBlackTint && ((sf.color >> 8) & 255u) <= kBlackTint &&
                       (sf.color & 255u) <= kBlackTint;
    return black ? 0xFFFFFFFFu : sf.color;
}

// a colour times a tint, ARGB; false: the makers' black (BACKSIDE.BMP, BLACK.BMP - their own colour round it instead)
bool tinted(uint32_t px, uint32_t tint, uint32_t& out) {
    uint32_t col = 0xFF000000u;
    int sum = 0;
    for (int k = 0; k < 3; ++k) {
        const int sh = 16 - 8 * k;
        const int mixed = (int((px >> sh) & 255u) * int((tint >> sh) & 255u) + 127) / 255;
        sum += mixed;
        col |= uint32_t(mixed) << sh;
    }
    out = col;
    return sum >= 8;
}

// a cell's surface's picture, if any: its top's (null: none)
const gnd::Surface* topOf(const Source& s, int cx, int cy, const Texture** t) {
    const gnd::Ground& g = *s.g;
    const gnd::Cell& c = g.cells[size_t(cy) * size_t(g.width) + size_t(cx)];
    if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return nullptr;
    const gnd::Surface& sf = g.surfaces[size_t(c.top)];
    if (sf.texture < 0 || size_t(sf.texture) >= s.textures.size()) return nullptr;
    *t = &s.textures[size_t(sf.texture)];
    return (*t)->levels && !(*t)->levels->empty() ? &sf : nullptr;
}

// the colour of a source's cell at (fu, fv) in it, its picture's level by `perCell` texels a cell; false: no picture
// there or the makers' black
bool cellColour(const Source& s, int cx, int cy, float fu, float fv, float perCell, uint32_t& out) {
    const Texture* t = nullptr;
    const gnd::Surface* found = topOf(s, cx, cy, &t);
    if (!found) return false;
    const gnd::Surface& sf = *found;
    const float top = sf.u[0] + (sf.u[1] - sf.u[0]) * fu, bottom = sf.u[2] + (sf.u[3] - sf.u[2]) * fu;
    const float vt = sf.v[0] + (sf.v[1] - sf.v[0]) * fu, vb = sf.v[2] + (sf.v[3] - sf.v[2]) * fu;
    const float u = top + (bottom - top) * fv, v = vt + (vb - vt) * fv;
    // the picture's texels a cell takes in, across and down: its level the one whose texels come about one to one
    const float across = std::max(std::fabs(sf.u[1] - sf.u[0]), std::fabs(sf.u[2] - sf.u[0])) * float(t->width);
    const float down = std::max(std::fabs(sf.v[2] - sf.v[0]), std::fabs(sf.v[1] - sf.v[0])) * float(t->height);
    const float ratio = std::max(across, down) / std::max(perCell, 1e-3f);
    const int level = ratio > 1.0f ? int(std::floor(std::log2(ratio))) : 0;
    return tinted(sample(*t, u, v, level), tintOf(s, size_t(cy) * size_t(s.g->width) + size_t(cx), sf), out);
}

bool usable(const Source& s) {
    return s.g && s.g->width > 0 && s.g->height > 0 &&
           s.g->cells.size() >= size_t(s.g->width) * size_t(s.g->height);
}

}  // namespace

void prepare(Source& s) {
    s.nearest.clear();
    if (!usable(s)) return;
    const int w = s.g->width, h = s.g->height, r = kReachOut;
    const int ew = w + 2 * r, eh = h + 2 * r;
    s.nearest.assign(size_t(ew) * size_t(eh), -1);
    s.border = outskirts::makersBorderOf(*s.g);
    std::vector<int32_t> wave;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const Texture* t = nullptr;
            const gnd::Surface* sf = topOf(s, x, y, &t);
            uint32_t mean = 0;  // its picture's last level: its mean - the makers' black none
            const uint32_t last = sf && !t->levels->back().empty() ? t->levels->back()[0] : 0u;
            if (!sf || !tinted(last, tintOf(s, size_t(y) * size_t(w) + size_t(x), *sf), mean)) continue;
            const int32_t e = int32_t((y + r) * ew + (x + r));
            s.nearest[size_t(e)] = int32_t(y * w + x);
            wave.push_back(e);
        }
    // out from them a step at a time, the eight round each: the nearest by the larger of the two distances
    for (int step = 1; step <= r && !wave.empty(); ++step) {
        std::vector<int32_t> next;
        for (const int32_t e : wave) {
            const int ex = e % ew, ey = e / ew;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = ex + dx, ny = ey + dy;
                    if ((!dx && !dy) || nx < 0 || ny < 0 || nx >= ew || ny >= eh) continue;
                    const size_t n = size_t(ny) * size_t(ew) + size_t(nx);
                    if (s.nearest[n] >= 0) continue;
                    s.nearest[n] = s.nearest[size_t(e)];
                    next.push_back(int32_t(n));
                }
        }
        wave = std::move(next);
    }
}

std::vector<uint32_t> bake(const std::vector<Source>& sources, int cx, int cy, int cells, int side,
                           const Fallback& fallback) {
    std::vector<uint32_t> out;
    if (cells <= 0 || side <= 1) return out;
    out.resize(size_t(side) * size_t(side), 0xFF000000u);
    const float perCell = float(side - 1) / float(cells);
    for (int j = 0; j < side; ++j)
        for (int i = 0; i < side; ++i) {
            // the edge texels exactly on the chunk's edges (the product first: the next chunk's at the same place)
            const float x = float(cx) + float(i * cells) / float(side - 1);
            const float y = float(cy) + float(j * cells) / float(side - 1);
            uint32_t col = 0;
            bool found = false;
            for (const Source& s : sources) {  // on one: its cell's (its edge its last cell's)
                if (!usable(s)) continue;
                const float lx = x - float(s.x0), ly = y - float(s.y0);
                if (lx < 0.0f || ly < 0.0f || lx > float(s.g->width) || ly > float(s.g->height)) continue;
                const int ux = std::min(int(lx), s.g->width - 1), uy = std::min(int(ly), s.g->height - 1);
                if ((found = cellColour(s, ux, uy, lx - float(ux), ly - float(uy), perCell, col))) break;
            }
            // past their edges, or over a cell of theirs with none, within kReachOut the nearest cell of theirs with
            // a picture (prepare), mirrored a cell over - its edge meets its copies' (no line of the plain colour)
            const Source* by = nullptr;
            int bx = 0, by_ = 0, best = kReachOut + 1;
            float fu = 0.0f, fv = 0.0f;
            for (const Source& s : sources) {
                if (found) break;
                if (!usable(s) || s.nearest.empty()) continue;
                const float lx = x - float(s.x0), ly = y - float(s.y0);
                const int ex = int(std::floor(lx)) + kReachOut, ey = int(std::floor(ly)) + kReachOut;
                const int ew = s.g->width + 2 * kReachOut, eh = s.g->height + 2 * kReachOut;
                if (ex < 0 || ey < 0 || ex >= ew || ey >= eh) continue;
                const int32_t n = s.nearest[size_t(ey) * size_t(ew) + size_t(ex)];
                if (n < 0) continue;
                const int ux = n % s.g->width, uy = n / s.g->width;
                const int dx = std::abs(ex - kReachOut - ux), dy = std::abs(ey - kReachOut - uy);
                if (std::max(dx, dy) >= best) continue;
                best = std::max(dx, dy), by = &s, bx = ux, by_ = uy;
                const float ox = lx - std::floor(lx), oy = ly - std::floor(ly);
                fu = dx & 1 ? 1.0f - ox : ox, fv = dy & 1 ? 1.0f - oy : oy;
            }
            if (!found && by) found = cellColour(*by, bx, by_, fu, fv, perCell, col);
            if (!found) col = fallback ? fallback(x, y) : 0xFF000000u;
            out[size_t(j) * size_t(side) + size_t(i)] = col | 0xFF000000u;
        }
    return out;
}

std::vector<std::vector<uint32_t>> levelsOf(std::vector<uint32_t> whole, int side) {
    std::vector<std::vector<uint32_t>> levels;
    if (side <= 0 || whole.size() < size_t(side) * size_t(side)) return levels;
    levels.push_back(std::move(whole));
    for (int s = side; s > 1; s /= 2) {
        const int n = std::max(s / 2, 1);
        const std::vector<uint32_t>& up = levels.back();
        std::vector<uint32_t> next(size_t(n) * size_t(n));
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                uint32_t px = 0;
                for (int sh = 0; sh < 32; sh += 8) {
                    int sum = 0;
                    for (int k = 0; k < 4; ++k) {
                        const int ux = std::min(2 * x + (k & 1), s - 1), uy = std::min(2 * y + (k >> 1), s - 1);
                        sum += int((up[size_t(uy) * size_t(s) + size_t(ux)] >> sh) & 255u);
                    }
                    px |= uint32_t((sum + 2) / 4) << sh;
                }
                next[size_t(y) * size_t(n) + size_t(x)] = px;
            }
        levels.push_back(std::move(next));
    }
    return levels;
}

}  // namespace uagfx::fartiles
