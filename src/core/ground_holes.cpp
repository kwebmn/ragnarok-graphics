#include "core/ground_holes.hpp"

#include <algorithm>
#include <array>
#include <limits>

#include "core/as_laid.hpp"
#include "core/near_ring.hpp"
#include "core/outskirts.hpp"

namespace uagfx::groundholes {
namespace {

constexpr int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
constexpr int kRound[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
constexpr int kChannels = 4;                           // a light's: brightness, red, green, blue
constexpr int kCornerSweeps = 100, kLightSweeps = 20;  // a membrane's: over the cells' corners, over their light
using Light = std::array<std::array<float, 64>, kChannels>;

class Mending {
public:
    explicit Mending(gnd::Ground& g) : g_(g), w_(g.width), h_(g.height) {}

    size_t run(std::vector<groundcolours::GameCell>* was) {
        find();
        if (cells_.empty()) return 0;
        number_.assign(g_.cells.size(), -1);
        for (size_t k = 0; k < cells_.size(); ++k) number_[cells_[k]] = int32_t(k);
        lay();
        corners();
        pictures();
        light();
        if (was)
            for (const size_t c : cells_) was->push_back({uint32_t(c), 0xFF000000u});
        return cells_.size();
    }

private:
    size_t at(int x, int y) const { return size_t(y) * size_t(w_) + size_t(x); }
    int xOf(size_t c) const { return int(c % size_t(w_)); }
    int yOf(size_t c) const { return int(c / size_t(w_)); }
    bool pictured(size_t c) const {  // the makers' ground, not their black
        const int32_t t = g_.surfaces[size_t(g_.cells[c].top)].texture;
        return t >= 0 && size_t(t) < g_.textures.size() && !outskirts::fillerTexture(g_.textures[size_t(t)]) &&
               !outskirts::blackCell(g_, xOf(c), yOf(c));
    }

    void find() {
        std::vector<uint8_t> seen(g_.cells.size(), 0);
        std::vector<size_t> piece;
        for (size_t first = 0; first < seen.size(); ++first) {
            if (seen[first] || g_.cells[first].top >= 0) continue;
            seen[first] = 1, piece.assign(1, first);
            bool left = false;
            float least = std::numeric_limits<float>::max(), most = -least;  // the heights round it
            for (size_t k = 0; k < piece.size(); ++k) {
                const size_t c = piece[k];
                const int x = xOf(c), y = yOf(c);
                left = left || g_.cells[c].right >= 0 || g_.cells[c].front >= 0;
                for (const auto& d : kWays) {
                    const int nx = x + d[0], ny = y + d[1];
                    if (nx < 0 || ny < 0 || nx >= w_ || ny >= h_) {
                        left = true;
                        continue;
                    }
                    const gnd::Cell& its = g_.cells[at(nx, ny)];
                    if (its.top < 0) {
                        if (!seen[at(nx, ny)]) seen[at(nx, ny)] = 1, piece.push_back(at(nx, ny));
                        continue;
                    }
                    // a wall between them stands in the cell to the left, or below
                    left = left || (d[0] < 0 && its.right >= 0) || (d[1] < 0 && its.front >= 0) ||
                           !pictured(at(nx, ny));
                    for (int k4 = 0; k4 < 4; ++k4) {
                        const int cx = d[0] + (k4 & 1), cy = d[1] + (k4 >> 1);
                        if (cx < 0 || cy < 0 || cx > 1 || cy > 1) continue;  // not one of this cell's too
                        least = std::min(least, its.h[k4]), most = std::max(most, its.h[k4]);
                    }
                }
            }
            if (left || piece.size() > size_t(kMost) || most - least > kStep) continue;
            cells_.insert(cells_.end(), piece.begin(), piece.end());
        }
    }

    // each in the surface of the ground nearest to it
    void lay() {
        std::vector<size_t> left = cells_, later;
        std::vector<std::pair<size_t, int32_t>> wave;
        for (; !left.empty(); left.swap(later)) {
            wave.clear(), later.clear();
            for (const size_t c : left) {
                int32_t top = -1;
                for (const auto& d : kWays)
                    if (top < 0) top = g_.cells[at(xOf(c) + d[0], yOf(c) + d[1])].top;
                if (top < 0) later.push_back(c);
                else wave.emplace_back(c, top);
            }
            for (const auto& [c, top] : wave) {
                g_.cells[c].top = int32_t(g_.surfaces.size());
                g_.surfaces.push_back(gnd::Surface(g_.surfaces[size_t(top)]));
            }
        }
    }

    // a light's texel as the file has it
    float filed(size_t c, int channel, int texel) const {
        const size_t l = g_.surfaces[size_t(g_.cells[c].top)].lightmap;
        if (l >= g_.lightmaps.size()) return channel ? 0.0f : 255.0f;
        return channel ? float(g_.lightmaps[l].rgb[texel * 3 + channel - 1]) : float(g_.lightmaps[l].brightness[texel]);
    }

    // their corners' heights and light: those of the ground's that meet there, else between those round it
    void corners() {
        using Corner = std::array<float, 1 + kChannels>;
        const size_t row = size_t(w_) + 1;
        std::vector<int32_t> numbers(row * (size_t(h_) + 1), -1);
        std::vector<Corner> of;
        std::vector<uint8_t> told;
        std::vector<size_t> inner;  // by none of the ground's
        for (const size_t c : cells_)
            for (int k = 0; k < 4; ++k) {
                const int x = xOf(c) + (k & 1), y = yOf(c) + (k >> 1);
                int32_t& number = numbers[size_t(y) * row + size_t(x)];
                if (number >= 0) continue;
                number = int32_t(of.size());
                Corner sum{};
                int count = 0;
                for (int i = 0; i < 4; ++i) {  // the cells round it, it their corner 3 - i
                    const size_t its = at(x - 1 + (i & 1), y - 1 + (i >> 1));
                    const int corner = 3 - i;
                    if (g_.cells[its].top < 0 || number_[its] >= 0) continue;
                    sum[0] += g_.cells[its].h[corner], ++count;
                    const int texel = (corner >> 1 ? 6 : 1) * 8 + (corner & 1 ? 6 : 1);
                    for (int ch = 0; ch < kChannels; ++ch) sum[size_t(1 + ch)] += filed(its, ch, texel);
                }
                if (count)
                    for (float& v : sum) v /= float(count);
                else
                    inner.push_back(size_t(y) * row + size_t(x));
                of.push_back(sum), told.push_back(count != 0);
            }
        for (int sweep = 0; sweep < kCornerSweeps && !inner.empty(); ++sweep)
            for (const size_t p : inner) {
                Corner sum{};
                int count = 0;
                for (const size_t its : {p - 1, p + 1, p - row, p + row}) {  // all four corners of theirs
                    const size_t n = size_t(numbers[its]);
                    if (!told[n]) continue;  // not reached yet
                    for (size_t v = 0; v < sum.size(); ++v) sum[v] += of[n][v];
                    ++count;
                }
                if (!count) continue;
                for (float& v : sum) v /= float(count);
                of[size_t(numbers[p])] = sum, told[size_t(numbers[p])] = 1;
            }
        lights_.resize(cells_.size());
        for (size_t n = 0; n < cells_.size(); ++n) {
            const size_t p = size_t(yOf(cells_[n])) * row + size_t(xOf(cells_[n]));
            const Corner* its[4];
            for (size_t k = 0; k < 4; ++k) its[k] = &of[size_t(numbers[p + (k & 1) + (k >> 1) * row])];
            for (int k = 0; k < 4; ++k) g_.cells[cells_[n]].h[k] = (*its[k])[0];
            for (int t = 0; t < 64; ++t) {
                const float fx = (float(t % 8) - 0.5f) / 6.0f, fy = (float(t / 8) - 0.5f) / 6.0f;  // along the cell
                for (size_t ch = 0; ch < kChannels; ++ch) {
                    const float low = (*its[0])[1 + ch] * (1.0f - fx) + (*its[1])[1 + ch] * fx;
                    const float high = (*its[2])[1 + ch] * (1.0f - fx) + (*its[3])[1 + ch] * fx;
                    lights_[n][ch][size_t(t)] = low * (1.0f - fy) + high * fy;
                }
            }
        }
    }

    void pictures() {
        std::vector<aslaid::Ask> asks(cells_.size());
        for (size_t k = 0; k < cells_.size(); ++k) {
            asks[k].x = xOf(cells_[k]), asks[k].y = yOf(cells_[k]);
            std::copy_n(g_.cells[cells_[k]].h, 4, asks[k].h);
        }
        const aslaid::Work work(g_, 0, 0, w_, h_, [&](size_t c) {
            return g_.cells[c].top >= 0 && number_[c] < 0 && pictured(c);
        });
        const std::vector<int32_t> laid = work.over(asks);
        for (size_t k = 0; k < cells_.size(); ++k) {
            if (laid[k] < 0) continue;  // nothing of theirs says: the one beside it
            const gnd::Surface from = g_.surfaces[size_t(laid[k])];
            gnd::Surface& to = g_.surfaces[size_t(g_.cells[cells_[k]].top)];
            to.texture = from.texture;
            std::copy_n(from.u, 4, to.u), std::copy_n(from.v, 4, to.v);
        }
    }

    // a cell's light at a texel as it is drawn: its outer ones (0, 7) the next cell's there; own: with no ground there
    float drawn(size_t c, int channel, int texel, float own) const {
        int x = xOf(c), y = yOf(c), tx = texel % 8, ty = texel / 8;
        if (tx == 0 || tx == 7) x += tx ? 1 : -1, tx = tx ? 1 : 6;
        if (ty == 0 || ty == 7) y += ty ? 1 : -1, ty = ty ? 1 : 6;
        if (x < 0 || y < 0 || x >= w_ || y >= h_ || g_.cells[at(x, y)].top < 0) return own;
        const int32_t n = number_[at(x, y)];
        texel = ty * 8 + tx;
        return n >= 0 ? lights_[size_t(n)][size_t(channel)][size_t(texel)] : filed(at(x, y), channel, texel);
    }
    static bool outer(int texel) { return texel % 8 == 0 || texel % 8 == 7 || texel / 8 == 0 || texel / 8 == 7; }

    void light() {
        const auto edges = [&] {
            for (size_t n = 0; n < cells_.size(); ++n)
                for (int ch = 0; ch < kChannels; ++ch)
                    for (int t = 0; t < 64; ++t) {
                        float& v = lights_[n][size_t(ch)][size_t(t)];
                        if (outer(t)) v = drawn(cells_[n], ch, t, v);
                    }
        };
        for (int sweep = 0; sweep < kLightSweeps; ++sweep) {
            edges();
            for (Light& l : lights_)
                for (auto& v : l)
                    for (size_t t = 9; t < 55; ++t)
                        if (!outer(int(t))) v[t] = 0.25f * (v[t - 1] + v[t + 1] + v[t - 8] + v[t + 8]);
        }
        edges();
        // the ground round them: its texels past its own, black or whatever the file has over a hole, theirs
        std::vector<size_t> beside;
        std::vector<uint8_t> told(g_.cells.size(), 0);
        for (const size_t c : cells_)
            for (const auto& d : kRound) {
                const size_t its = at(xOf(c) + d[0], yOf(c) + d[1]);
                if (g_.cells[its].top < 0 || number_[its] >= 0 || told[its]) continue;
                told[its] = 1, beside.push_back(its);
            }
        std::vector<gnd::Lightmap> made;
        for (const size_t c : beside) {
            gnd::Lightmap l;
            for (int t = 0; t < 64; ++t) {
                const int nx = xOf(c) + (t % 8 == 7) - (t % 8 == 0), ny = yOf(c) + (t / 8 == 7) - (t / 8 == 0);
                const bool theirs = nx >= 0 && ny >= 0 && nx < w_ && ny < h_ && number_[at(nx, ny)] >= 0;
                for (int ch = 0; ch < kChannels; ++ch)
                    put(l, ch, t, theirs ? drawn(c, ch, t, 0.0f) : filed(c, ch, t));
            }
            made.push_back(l);
        }
        for (size_t k = 0; k < beside.size(); ++k) {  // a surface of its own: the file's may be another cell's too
            const gnd::Surface own = g_.surfaces[size_t(g_.cells[beside[k]].top)];
            g_.cells[beside[k]].top = int32_t(g_.surfaces.size());
            g_.surfaces.push_back(own);
            give(beside[k], made[k]);
        }
        for (size_t n = 0; n < cells_.size(); ++n) {
            gnd::Lightmap l;
            for (int t = 0; t < 64; ++t)
                for (int ch = 0; ch < kChannels; ++ch) put(l, ch, t, lights_[n][size_t(ch)][size_t(t)]);
            give(cells_[n], l);
        }
    }
    static void put(gnd::Lightmap& l, int channel, int texel, float v) {
        (channel ? l.rgb[texel * 3 + channel - 1] : l.brightness[texel]) = uint8_t(std::clamp(v + 0.5f, 0.0f, 255.0f));
    }
    void give(size_t c, const gnd::Lightmap& l) {
        g_.surfaces[size_t(g_.cells[c].top)].lightmap = uint32_t(g_.lightmaps.size());
        g_.lightmaps.push_back(l);
    }

    gnd::Ground& g_;
    const int w_, h_;
    std::vector<size_t> cells_;    // those mended
    std::vector<int32_t> number_;  // a cell's among them, -1 none
    std::vector<Light> lights_;    // theirs
};

}  // namespace

size_t mend(gnd::Ground& g, std::vector<groundcolours::GameCell>* was) {
    if (g.width <= 0 || g.height <= 0 || g.cells.size() != size_t(g.width) * size_t(g.height)) return 0;
    for (const gnd::Cell& c : g.cells)
        if (c.top >= 0 && size_t(c.top) >= g.surfaces.size()) return 0;  // a file not whole
    return nearring::hungGround(g) ? 0 : Mending(g).run(was);
}

}  // namespace uagfx::groundholes
