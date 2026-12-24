#include "core/land_light.hpp"

#include <algorithm>
#include <cmath>

#include "core/outskirts.hpp"

namespace uagfx::landlight {
namespace {

using Value = std::array<float, 5>;

int floorDiv(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }

// the blocks: what each tells and how much it counts (0-1)
struct Grid {
    int w = 0, h = 0;
    std::vector<Value> value;
    std::vector<float> part;
    Grid(int width, int height)
        : w(width), h(height), value(size_t(width) * size_t(height), Value{}), part(value.size(), 0.0f) {}
    size_t at(int x, int y) const { return size_t(y) * size_t(w) + size_t(x); }
};

// what the blocks of any rectangle tell together, by its corners in them: a part of a block that part of it
class Sums {
public:
    using Sum = std::array<double, 6>;  // the values, each as much as it counts, and how much they do

    explicit Sums(const Grid& g) : w_(g.w), h_(g.h), to_(size_t(g.w + 1) * size_t(g.h + 1), Sum{}) {
        for (int y = 0; y < h_; ++y) {
            Sum row{};
            for (int x = 0; x < w_; ++x) {
                const size_t i = g.at(x, y);
                for (size_t k = 0; k < 5; ++k) row[k] += double(g.part[i]) * double(g.value[i][k]);
                row[5] += double(g.part[i]);
                for (size_t k = 0; k < row.size(); ++k) node(x + 1, y + 1)[k] = node(x + 1, y)[k] + row[k];
            }
        }
    }
    void add(float x, float y, float half, Sum& out) const {
        const float x0 = x - half, x1 = x + half, y0 = y - half, y1 = y + half;
        const Sum a = upTo(x1, y1), b = upTo(x0, y1), c = upTo(x1, y0), d = upTo(x0, y0);
        for (size_t k = 0; k < out.size(); ++k) out[k] += a[k] - b[k] - c[k] + d[k];
    }

private:
    Sum& node(int x, int y) { return to_[size_t(y) * size_t(w_ + 1) + size_t(x)]; }
    const Sum& node(int x, int y) const { return to_[size_t(y) * size_t(w_ + 1) + size_t(x)]; }
    Sum upTo(float x, float y) const {
        const float fx = std::clamp(x, 0.0f, float(w_)), fy = std::clamp(y, 0.0f, float(h_));
        const int x0 = std::min(int(fx), w_ - 1), y0 = std::min(int(fy), h_ - 1);
        const double tx = double(fx) - x0, ty = double(fy) - y0;
        Sum out;
        for (size_t k = 0; k < out.size(); ++k)
            out[k] = (node(x0, y0)[k] * (1.0 - tx) + node(x0 + 1, y0)[k] * tx) * (1.0 - ty) +
                     (node(x0, y0 + 1)[k] * (1.0 - tx) + node(x0 + 1, y0 + 1)[k] * tx) * ty;
        return out;
    }

    int w_, h_;
    std::vector<Sum> to_;
};

// how far each block lies from the nearest that tells, in blocks
std::vector<float> distancesOf(const Grid& g) {
    constexpr float kAcross = 1.41421356f;
    std::vector<float> d(g.part.size(), float(g.w + g.h) * 2.0f);
    for (size_t i = 0; i < d.size(); ++i)
        if (g.part[i] > 0.0f) d[i] = 0.0f;
    const auto by = [&](size_t i, int x, int y, float step) {
        if (x >= 0 && y >= 0 && x < g.w && y < g.h) d[i] = std::min(d[i], d[g.at(x, y)] + step);
    };
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            const size_t i = g.at(x, y);
            by(i, x - 1, y, 1.0f), by(i, x - 1, y - 1, kAcross), by(i, x, y - 1, 1.0f), by(i, x + 1, y - 1, kAcross);
        }
    for (int y = g.h; y-- > 0;)
        for (int x = g.w; x-- > 0;) {
            const size_t i = g.at(x, y);
            by(i, x + 1, y, 1.0f), by(i, x + 1, y + 1, kAcross), by(i, x, y + 1, 1.0f), by(i, x - 1, y + 1, kAcross);
        }
    return d;
}

// the blocks that tell nothing, or not all, from those round them: the farther off the nearest, the wider round, the
// nearer ones more
void fill(Grid& g) {
    const Sums sums(g);
    const std::vector<float> distance = distancesOf(g);
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            const size_t i = g.at(x, y);
            if (g.part[i] >= 1.0f) continue;
            Sums::Sum all{};
            for (const float wide : kRound)
                sums.add(float(x) + 0.5f, float(y) + 0.5f, std::max(wide * distance[i], 1.5f), all);
            for (size_t k = 0; k < 5; ++k)
                g.value[i][k] += (float(all[k] / all[5]) - g.value[i][k]) * (1.0f - g.part[i]);
        }
}

}  // namespace

class Maker {
public:
    // ours: its first cell (ox, oy) in the ground, width x height
    Maker(const gnd::Ground& g, int ox, int oy, int width, int height, int reach) : g_(g), ox_(ox), oy_(oy) {
        for (const std::string& name : g.textures) filler_.push_back(outskirts::fillerTexture(name) ? 1 : 0);
        for (const gnd::Lightmap& l : g.lightmaps) {
            int sum = 0;
            for (int y = 1; y < 7; ++y)
                for (int x = 1; x < 7; ++x) sum += l.brightness[y * 8 + x];
            light_.push_back(float(sum) / (36.0f * 255.0f));
        }
        x0_ = floorDiv(-reach, kBlock), y0_ = floorDiv(-reach, kBlock);
        w_ = floorDiv(width + reach - 1, kBlock) - x0_ + 1, h_ = floorDiv(height + reach - 1, kBlock) - y0_ + 1;
        cells_.resize(size_t(w_) * size_t(h_));
    }

    void add(int x, int y, bool ours) {  // a cell of the ground that may tell
        const size_t i = size_t(y) * size_t(g_.width) + size_t(x);
        const int32_t top = g_.cells[i].top;
        if (top < 0 || size_t(top) >= g_.surfaces.size()) return;
        const gnd::Surface& s = g_.surfaces[size_t(top)];
        if (s.texture >= 0 && size_t(s.texture) < filler_.size() && filler_[size_t(s.texture)]) return;
        Value v;
        v[0] = s.lightmap < light_.size() ? light_[s.lightmap] : 1.0f;
        for (int k = 0; k < 3; ++k) v[size_t(k) + 1] = float((s.color >> (16 - 8 * k)) & 0xFFu) / 255.0f;
        v[4] = ours ? 1.0f : 0.0f;
        const bool dark = std::max({v[1], v[2], v[3]}) * 255.0f <= float(outskirts::kDarkMost) + 0.5f;
        const int bx = floorDiv(x - ox_, kBlock) - x0_, by = floorDiv(y - oy_, kBlock) - y0_;
        if (bx < 0 || by < 0 || bx >= w_ || by >= h_) return;
        cells_[size_t(by) * size_t(w_) + size_t(bx)].push_back({v, dark});
        ++count_[dark ? 1 : 0];
    }

    Field run() {
        Field out;
        if (!count_[0] && !count_[1]) return out;
        const bool dark = count_[1] > count_[0];  // most of it in the makers' dark paint: its own look
        Grid grid(w_, h_);
        for (size_t i = 0; i < cells_.size(); ++i) {
            std::vector<Cell>& c = cells_[i];
            if (!dark) c.erase(std::remove_if(c.begin(), c.end(), [](const Cell& a) { return a.dark; }), c.end());
            if (c.empty()) continue;
            std::sort(c.begin(), c.end(), [](const Cell& a, const Cell& b) { return shown(a.v) < shown(b.v); });
            const size_t from = std::min(size_t(float(c.size()) * kFrom), c.size() - 1);
            const size_t to = std::max(size_t(float(c.size()) * kTo), from + 1);
            for (size_t k = from; k < to; ++k)
                for (size_t q = 0; q < 5; ++q) grid.value[i][q] += c[k].v[q] / float(to - from);
            grid.part[i] = std::min(float(c.size()) / float(kWhole), 1.0f);
        }
        fill(grid);
        out.first_[0] = x0_ * kBlock, out.first_[1] = y0_ * kBlock;
        out.width_ = w_, out.height_ = h_, out.looks_ = std::move(grid.value);
        return out;
    }

private:
    struct Cell {
        Value v;
        bool dark;
    };
    static float shown(const Value& v) { return v[0] * (0.299f * v[1] + 0.587f * v[2] + 0.114f * v[3]); }

    const gnd::Ground& g_;
    int ox_, oy_, x0_ = 0, y0_ = 0, w_ = 0, h_ = 0;
    std::vector<uint8_t> filler_;  // a picture's
    std::vector<float> light_;     // a lightmap's
    std::vector<std::vector<Cell>> cells_;
    size_t count_[2] = {0, 0};
};

Look Field::at(float x, float y) const {
    Look out;
    if (!any()) return out;
    const float fx = std::clamp((x - float(first_[0])) / float(kBlock) - 0.5f, 0.0f, float(width_ - 1));
    const float fy = std::clamp((y - float(first_[1])) / float(kBlock) - 0.5f, 0.0f, float(height_ - 1));
    const int x0 = std::min(int(fx), std::max(width_ - 2, 0)), y0 = std::min(int(fy), std::max(height_ - 2, 0));
    const int x1 = std::min(x0 + 1, width_ - 1), y1 = std::min(y0 + 1, height_ - 1);
    const float tx = fx - float(x0), ty = fy - float(y0);
    const auto of = [&](int bx, int by, size_t k) { return looks_[size_t(by) * size_t(width_) + size_t(bx)][k]; };
    float v[5];
    for (size_t k = 0; k < 5; ++k)
        v[k] = (of(x0, y0, k) * (1.0f - tx) + of(x1, y0, k) * tx) * (1.0f - ty) +
               (of(x0, y1, k) * (1.0f - tx) + of(x1, y1, k) * tx) * ty;
    out.light = v[0];
    std::copy(v + 1, v + 4, out.tint);
    out.ours = v[4];
    return out;
}

Field fieldOf(const gnd::Ground& g, const std::vector<uint8_t>& taken, float level, int reach) {
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return {};
    Maker maker(g, 0, 0, g.width, g.height, reach);
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            const size_t i = size_t(y) * size_t(g.width) + size_t(x);
            const float* h = g.cells[i].h;
            if (i < taken.size() && taken[i]) continue;
            if (0.25f * (h[0] + h[1] + h[2] + h[3]) > level) continue;  // up is -y; NaN: no water
            maker.add(x, y, true);
        }
    return maker.run();
}

Field fieldOf(const nearring::Merged& m, const std::vector<float>& surface, const std::vector<uint8_t>& taken,
              float level, int reach) {
    const gnd::Ground& g = m.g;
    const size_t n = g.cells.size();
    if (m.ourWidth <= 0 || m.ourHeight <= 0 || m.owner.size() < n) return {};
    if (n < size_t(g.width) * size_t(g.height)) return {};
    Maker maker(g, m.ox, m.oy, m.ourWidth, m.ourHeight, reach);
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            const size_t i = size_t(y) * size_t(g.width) + size_t(x);
            if (m.owner[i] == -2 || (i < m.lent.size() && m.lent[i]) || (i < m.pit.size() && m.pit[i])) continue;
            const float* h = g.cells[i].h;
            const float mean = 0.25f * (h[0] + h[1] + h[2] + h[3]);
            if (m.owner[i] == -1) {
                const size_t own = size_t(y - m.oy) * size_t(m.ourWidth) + size_t(x - m.ox);
                if ((own < taken.size() && taken[own]) || mean > level) continue;
            } else if (i * 4 + 4 <= surface.size()) {
                const float* water = &surface[i * 4];
                if (mean > 0.25f * (water[0] + water[1] + water[2] + water[3])) continue;
            }
            maker.add(x, y, m.owner[i] == -1);
        }
    return maker.run();
}

}  // namespace uagfx::landlight
