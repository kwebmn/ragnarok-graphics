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

namespace {

// a place on a surface's picture: at (fu, fv) in its cell, between its corners'
void placeOn(const gnd::Surface& s, float fu, float fv, float& u, float& v) {
    const float top = s.u[0] + (s.u[1] - s.u[0]) * fu, bottom = s.u[2] + (s.u[3] - s.u[2]) * fu;
    const float vt = s.v[0] + (s.v[1] - s.v[0]) * fu, vb = s.v[2] + (s.v[3] - s.v[2]) * fu;
    u = top + (bottom - top) * fv, v = vt + (vb - vt) * fv;
}

}  // namespace

Look lookOf(const std::vector<uint32_t>& argb, int width, int height) {
    Look look;
    if (width <= 0 || height <= 0 || argb.size() < size_t(width) * size_t(height)) return look;
    look.shows.fill(0u);
    // the parts a texel lies in across: one of a large picture's, some of a small one's
    std::vector<uint32_t> parts(size_t(width), 0u);
    for (int x = 0; x < width; ++x)
        for (int i = x * kLookSide / width; i * width < (x + 1) * kLookSide; ++i) parts[size_t(x)] |= 1u << i;
    uint64_t sum[3] = {0, 0, 0}, there = 0;
    for (int y = 0; y < height; ++y) {
        const uint32_t* row = argb.data() + size_t(y) * size_t(width);
        uint32_t shows = 0;
        for (int x = 0; x < width; ++x) {
            const uint32_t px = row[x];
            if ((px >> 24) < 128u) continue;
            ++there, shows |= parts[size_t(x)];
            sum[0] += (px >> 16) & 255u, sum[1] += (px >> 8) & 255u, sum[2] += px & 255u;
        }
        for (int j = y * kLookSide / height; j * height < (y + 1) * kLookSide; ++j) look.shows[size_t(j)] |= shows;
    }
    if (there)
        for (int ch = 0; ch < 3; ++ch) look.mean[size_t(ch)] = float(double(sum[ch]) / (double(there) * 255.0));
    return look;
}

std::vector<uint8_t> clearCells(const gnd::Ground& g, const std::vector<Look>& looks) {
    std::vector<uint8_t> out;
    std::vector<uint8_t> whole(looks.size(), 1);  // most pictures have no see-through part
    for (size_t t = 0; t < looks.size(); ++t)
        for (const uint32_t row : looks[t].shows) whole[t] = whole[t] && row == 0xFFFFFFFFu;
    constexpr int kPlaces = 8;  // looked at so many across a cell and down it
    for (size_t at = 0; at < g.cells.size(); ++at) {
        const int32_t top = g.cells[at].top;
        if (top < 0 || size_t(top) >= g.surfaces.size()) continue;
        const gnd::Surface& s = g.surfaces[size_t(top)];
        if (s.texture < 0 || size_t(s.texture) >= looks.size() || whole[size_t(s.texture)]) continue;
        const Look& look = looks[size_t(s.texture)];
        bool any = false;
        for (int k = 0; k < kPlaces * kPlaces && !any; ++k) {
            const float fu = (float(k % kPlaces) + 0.5f) / float(kPlaces);
            const float fv = (float(k / kPlaces) + 0.5f) / float(kPlaces);
            float u = 0.0f, v = 0.0f;
            placeOn(s, fu, fv, u, v);
            const int i = std::clamp(int((u - std::floor(u)) * float(kLookSide)), 0, kLookSide - 1);
            const int j = std::clamp(int((v - std::floor(v)) * float(kLookSide)), 0, kLookSide - 1);
            any = ((look.shows[size_t(j)] >> i) & 1u) != 0;
        }
        if (any) continue;
        if (out.empty()) out.assign(g.cells.size(), 0);
        out[at] = 1;
    }
    return out;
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
    if (((a & b & c & d) >> 24) != 255u) {  // 3.0.27-beta.58: each as much as it shows
        const float show[4] = {(1.0f - fx) * (1.0f - fy) * float(a >> 24), fx * (1.0f - fy) * float(b >> 24),
                               (1.0f - fx) * fy * float(c >> 24), fx * fy * float(d >> 24)};
        const float all = show[0] + show[1] + show[2] + show[3];
        if (all < 0.5f) return 0;
        for (int sh = 0; sh < 24; sh += 8) {
            const float mean = (show[0] * float((a >> sh) & 255u) + show[1] * float((b >> sh) & 255u) +
                                show[2] * float((c >> sh) & 255u) + show[3] * float((d >> sh) & 255u)) / all;
            out |= uint32_t(std::clamp(int(mean + 0.5f), 0, 255)) << sh;
        }
        return out | uint32_t(std::clamp(int(all + 0.5f), 0, 255)) << 24;
    }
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

// a cell's surface's picture, if any: its top's (null: none, or no ground of its own - Source::left)
const gnd::Surface* topOf(const Source& s, int cx, int cy, const Texture** t) {
    const gnd::Ground& g = *s.g;
    const size_t at = size_t(cy) * size_t(g.width) + size_t(cx);
    const gnd::Cell& c = g.cells[at];
    if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return nullptr;
    if (s.left && at < s.left->size() && (*s.left)[at]) return nullptr;
    const gnd::Surface& sf = g.surfaces[size_t(c.top)];
    if (sf.texture < 0 || size_t(sf.texture) >= s.textures.size()) return nullptr;
    *t = &s.textures[size_t(sf.texture)];
    return (*t)->levels && !(*t)->levels->empty() ? &sf : nullptr;
}

// the colour of a source's cell at (fu, fv) in it, its picture's level by `perCell` texels a cell; false: no picture
// there, the makers' black or (3.0.27-beta.58) less than half of a texel showing - in a cell all of which shows
// (`whole`) any of it is enough: a smaller level's texel by the cell's side takes in what lies beside it there
bool cellColour(const Source& s, int cx, int cy, float fu, float fv, float perCell, bool whole, uint32_t& out) {
    const Texture* t = nullptr;
    const gnd::Surface* found = topOf(s, cx, cy, &t);
    if (!found) return false;
    const gnd::Surface& sf = *found;
    float u = 0.0f, v = 0.0f;
    placeOn(sf, fu, fv, u, v);
    // the picture's texels a cell takes in, across and down: its level the one whose texels come about one to one
    const float across = std::max(std::fabs(sf.u[1] - sf.u[0]), std::fabs(sf.u[2] - sf.u[0])) * float(t->width);
    const float down = std::max(std::fabs(sf.v[2] - sf.v[0]), std::fabs(sf.v[1] - sf.v[0])) * float(t->height);
    const float ratio = std::max(across, down) / std::max(perCell, 1e-3f);
    const int level = ratio > 1.0f ? int(std::floor(std::log2(ratio))) : 0;
    const uint32_t px = sample(*t, u, v, level);
    if ((px >> 24) < (whole ? 1u : 128u)) return false;
    return tinted(px, tintOf(s, size_t(cy) * size_t(s.g->width) + size_t(cx), sf), out);
}

// 3.0.27-beta.58: whether all of a cell shows - one of a picture with a see-through part looked at in 4 x 4 places
bool wholeCell(const gnd::Surface& sf, const Texture& t) {
    if (t.levels->back().empty() || (t.levels->back()[0] >> 24) == 255u) return true;
    const float across = std::max(std::fabs(sf.u[1] - sf.u[0]), std::fabs(sf.u[2] - sf.u[0])) * float(t.width);
    const float down = std::max(std::fabs(sf.v[2] - sf.v[0]), std::fabs(sf.v[1] - sf.v[0])) * float(t.height);
    const float ratio = std::max(across, down) / 4.0f;
    const int level = ratio > 1.0f ? int(std::floor(std::log2(ratio))) : 0;
    for (int k = 0; k < 16; ++k) {
        float u = 0.0f, v = 0.0f;
        placeOn(sf, (float(k % 4) + 0.5f) / 4.0f, (float(k / 4) + 0.5f) / 4.0f, u, v);
        if ((sample(t, u, v, level) >> 24) < 128u) return false;
    }
    return true;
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
            if (!wholeCell(*sf, *t)) continue;  // 3.0.27-beta.58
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
                // prepare's nearest of a cell all of which shows: itself
                const size_t row = size_t(s.g->width + 2 * kReachOut);
                const size_t in = size_t(uy + kReachOut) * row + size_t(ux + kReachOut);
                const bool whole = in >= s.nearest.size() || s.nearest[in] == int32_t(uy * s.g->width + ux);
                if ((found = cellColour(s, ux, uy, lx - float(ux), ly - float(uy), perCell, whole, col))) break;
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
            if (!found && by) found = cellColour(*by, bx, by_, fu, fv, perCell, true, col);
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
