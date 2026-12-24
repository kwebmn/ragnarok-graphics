#include "core/land_pictures.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include "core/outskirts.hpp"

namespace uagfx::landpictures {
namespace {

constexpr int kBlock = 4;         // the counts are of whole blocks of so many cells a side
constexpr int kRound = 2 * kDeep;  // how deep in a cliff's cell looks for the plain ground by it
constexpr int kBends = 16;  // cells in from the edge outskirts::bendOf leads at the most (15)

// how many cells in from the land each cell of the ring lies, kRound + 1 at the most
std::vector<uint8_t> depthsOf(const nearring::Merged& m) {
    const int w = m.g.width, h = m.g.height, most = kRound + 1;
    std::vector<uint8_t> in(size_t(w) * size_t(h), uint8_t(most));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const bool ours = x >= m.ox && y >= m.oy && x < m.ox + m.ourWidth && y < m.oy + m.ourHeight;
            if (!ours && !m.covers(x, y)) in[size_t(y) * size_t(w) + size_t(x)] = 0;
        }
    const auto at = [&](int x, int y) {
        return x < 0 || y < 0 || x >= w || y >= h ? 0 : int(in[size_t(y) * size_t(w) + size_t(x)]);
    };
    const auto step = [&](int x, int y, int by) {
        uint8_t& own = in[size_t(y) * size_t(w) + size_t(x)];
        if (!own) return;
        int least = std::min(int(own), at(x + by, y) + 1);
        for (const int dx : {-1, 0, 1}) least = std::min(least, at(x + dx, y + by) + 1);
        own = uint8_t(least);
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) step(x, y, -1);
    for (int y = h; y-- > 0;)
        for (int x = w; x-- > 0;) step(x, y, 1);
    return in;
}

}  // namespace

class Maker {
public:
    Maker(const nearring::Merged& m, const std::vector<uint8_t>& plain) : m_(m), in_(depthsOf(m)) {
        std::map<std::string, int> named;
        for (size_t t = 0; t < m.g.textures.size(); ++t) {
            const std::string& name = m.g.textures[t];
            const bool land = !outskirts::fillerTexture(name) && !outskirts::builtTexture(name);
            plain_.push_back(land && t < plain.size() && plain[t] ? 1 : 0);
            first_.push_back(named.emplace(m.g.textures[t], int(t)).first->second);
        }
        wide_ = (m.g.width + kBlock - 1) / kBlock, high_ = (m.g.height + kBlock - 1) / kBlock;
    }

    // a cell's kind: dry 0, a bed under its water 1, none 2
    uint8_t kindOf(size_t at, const std::vector<float>& surface, float level) const {
        const int32_t top = m_.g.cells[at].top;
        if (top < 0 || size_t(top) >= m_.g.surfaces.size() || m_.owner[at] == -2) return 2;
        if (at < m_.pit.size() && m_.pit[at]) return 2;
        const float* h = m_.g.cells[at].h;
        const float mean = 0.25f * (h[0] + h[1] + h[2] + h[3]);  // up is -y; a water's NaN: none
        if (m_.owner[at] == -1) return mean > level ? 1 : 0;
        if (at * 4 + 4 > surface.size()) return 0;
        const float* water = &surface[at * 4];
        return mean > 0.25f * (water[0] + water[1] + water[2] + water[3]) ? 1 : 0;
    }

    Field run(const std::vector<float>& surface, float level, uint32_t seed) {
        Field out;
        out.ox_ = m_.ox, out.oy_ = m_.oy, out.seed_ = seed;
        out.rects_.push_back({m_.ox, m_.oy, m_.ox + m_.ourWidth, m_.oy + m_.ourHeight});
        for (size_t k = 0; k < m_.rects.size(); ++k) {
            const nearring::Merged::Rect& r = m_.rects[k];
            if ((k < m_.hung.size() && m_.hung[k]) || r.x1 <= r.x0 || r.y1 <= r.y0) continue;
            out.rects_.push_back({r.x0, r.y0, r.x1, r.y1});
        }
        if (out.rects_.size() < 2) return out;  // no neighbour: ours' own way
        const size_t n = in_.size();
        std::vector<uint8_t> kind(n, 2);
        for (size_t at = 0; at < n; ++at)
            if (in_[at] && in_[at] <= kRound) kind[at] = kindOf(at, surface, level);
        std::vector<int16_t> best(size_t(2 * kLevels) * size_t(wide_) * size_t(high_), -1);
        bool any = false;
        for (uint8_t k = 0; k < 2; ++k) any = count(k, kind, &best[k * best.size() / 2]) || any;
        if (!any) return out;
        out.best_ = std::move(best), out.wide_ = wide_, out.high_ = high_;
        // how much of each a cell shows: its cells' mean
        std::vector<double> sum(plain_.size(), 0.0);
        std::vector<int> cells(plain_.size(), 0);
        for (const gnd::Cell& c : m_.g.cells) {
            if (c.top < 0 || size_t(c.top) >= m_.g.surfaces.size()) continue;
            const gnd::Surface& s = m_.g.surfaces[size_t(c.top)];
            const float span = 0.5f * (std::fabs(s.u[1] - s.u[0]) + std::fabs(s.v[2] - s.v[0]));
            if (s.texture < 0 || size_t(s.texture) >= sum.size() || span <= 0.0f) continue;
            sum[size_t(s.texture)] += double(span), ++cells[size_t(s.texture)];
        }
        for (size_t t = 0; t < sum.size(); ++t)
            out.spans_.push_back(cells[t] ? std::clamp(float(sum[t] / cells[t]), 0.0625f, 1.0f) : 0.25f);
        return out;
    }

private:
    // the cells of a kind counted by the plain picture each is in, or the one alike nearest to it is: the most common
    // in the windows round each block by the outer edge; whether there is any
    bool count(uint8_t k, const std::vector<uint8_t>& kind, int16_t* best) const {
        const int w = m_.g.width, h = m_.g.height;
        std::vector<int16_t> votes(kind.size(), -1);
        std::vector<int> queue;
        for (size_t at = 0; at < kind.size(); ++at) {
            if (kind[at] != k) continue;
            const int t = m_.g.surfaces[size_t(m_.g.cells[at].top)].texture;
            if (t < 0 || size_t(t) >= plain_.size() || !plain_[size_t(t)]) continue;
            votes[at] = int16_t(first_[size_t(t)]);
            queue.push_back(int(at));
        }
        if (queue.empty()) return false;
        for (size_t q = 0; q < queue.size(); ++q) {
            const int x = queue[q] % w, y = queue[q] / w;
            for (int b = std::max(y - 1, 0); b <= std::min(y + 1, h - 1); ++b)
                for (int a = std::max(x - 1, 0); a <= std::min(x + 1, w - 1); ++a) {
                    const size_t to = size_t(b) * size_t(w) + size_t(a);
                    if (votes[to] >= 0 || !in_[to] || in_[to] > kRound) continue;
                    votes[to] = votes[size_t(queue[q])];
                    queue.push_back(int(to));
                }
        }
        // by the blocks: each picture's cells in the rectangle from the first block to each
        std::vector<int> table(plain_.size(), -1), of;
        std::vector<std::vector<int>> sums;
        const size_t row = size_t(wide_ + 1);
        for (size_t at = 0; at < votes.size(); ++at) {
            if (kind[at] != k || votes[at] < 0 || in_[at] > kDeep) continue;
            int& t = table[size_t(votes[at])];
            if (t < 0) t = int(of.size()), of.push_back(votes[at]), sums.emplace_back(row * size_t(high_ + 1), 0);
            const size_t bx = at % size_t(w) / kBlock, by = at / size_t(w) / kBlock;
            ++sums[size_t(t)][(by + 1) * row + bx + 1];
        }
        for (std::vector<int>& s : sums)
            for (size_t y = 1; y <= size_t(high_); ++y)
                for (size_t x = 1, i = y * row + 1; x < row; ++x, ++i)
                    s[i] += s[i - row] + s[i - 1] - s[i - row - 1];
        const size_t blocks = size_t(wide_) * size_t(high_);
        for (int by = 0; by < high_; ++by)
            for (int bx = 0; bx < wide_; ++bx) {
                if (!byEdge(bx, by)) continue;
                const size_t at = size_t(by) * size_t(wide_) + size_t(bx);
                for (int level = kLevels; level-- > 0;) {
                    const int reach = ((outskirts::kWindow << level) + kBlock - 1) / kBlock;
                    const size_t x0 = size_t(std::max(bx - reach, 0)), x1 = size_t(std::min(bx + reach + 1, wide_));
                    const size_t y0 = size_t(std::max(by - reach, 0)), y1 = size_t(std::min(by + reach + 1, high_));
                    int most = 0;
                    int16_t t = -1;  // none so near: the wider window's
                    if (level + 1 < kLevels) t = best[size_t(level + 1) * blocks + at];
                    for (size_t s = 0; s < sums.size(); ++s) {
                        const std::vector<int>& c = sums[s];
                        const int in = c[y1 * row + x1] - c[y0 * row + x1] - c[y1 * row + x0] + c[y0 * row + x0];
                        if (in > most) most = in, t = int16_t(of[s]);
                    }
                    best[size_t(level) * blocks + at] = t;
                }
            }
        return true;
    }
    // a block a place of the land is told by: by the outer edge, or as far in as the border's bends lead (their noise
    // 0-1: no more than its way off aside), never one deep inside
    bool byEdge(int bx, int by) const {
        for (int y = by * kBlock; y < std::min((by + 1) * kBlock, m_.g.height); ++y)
            for (int x = bx * kBlock; x < std::min((bx + 1) * kBlock, m_.g.width); ++x)
                if (in_[size_t(y) * size_t(m_.g.width) + size_t(x)] <= kBends) return true;
        return false;
    }

    const nearring::Merged& m_;
    std::vector<uint8_t> in_, plain_;  // a cell's (depthsOf); a picture's
    std::vector<int> first_;           // the first number of the same picture
    int wide_ = 0, high_ = 0;
};

int Field::nearest(int x, int y, int& ex, int& ey, float& off) const {
    int which = 0, least = INT32_MAX;
    for (size_t k = 0; k < rects_.size(); ++k) {
        const Rect& r = rects_[k];
        const int px = std::clamp(x, r.x0, r.x1 - 1), py = std::clamp(y, r.y0, r.y1 - 1);
        const int d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d < least) least = d, which = k ? 1 : 0, ex = px, ey = py;
    }
    off = std::sqrt(float(least));
    return which;
}

int Field::at(int x, int y, bool under) const {
    if (!any()) return -1;
    int px = x + ox_, py = y + oy_, ex = 0, ey = 0;
    float off = 0.0f;
    nearest(px, py, ex, ey, off);
    int aside[2];
    outskirts::bendOf(x, y, off, seed_, aside[0], aside[1]);
    px += aside[0], py += aside[1];
    if (!nearest(px, py, ex, ey, off)) return -1;
    int level = 0;
    while (level + 1 < kLevels && float(outskirts::kWindow << level) < off) ++level;
    const size_t blocks = size_t(wide_) * size_t(high_);
    const size_t block = size_t(ey / kBlock) * size_t(wide_) + size_t(ex / kBlock);
    return best_[(size_t(under ? kLevels : 0) + size_t(level)) * blocks + block];
}

float Field::offOf(int x, int y) const {
    int ex = 0, ey = 0;
    float off = 0.0f;
    if (!rects_.empty()) nearest(x + ox_, y + oy_, ex, ey, off);
    return off;
}

float Field::spanOf(int picture) const {
    return picture >= 0 && size_t(picture) < spans_.size() ? spans_[size_t(picture)] : 0.25f;
}

Field fieldOf(const nearring::Merged& m, const std::vector<float>& surface, const std::vector<uint8_t>& plain,
              float level, uint32_t seed) {
    const size_t n = m.g.cells.size();
    if (m.ourWidth <= 0 || m.ourHeight <= 0 || n < size_t(m.g.width) * size_t(m.g.height) || m.owner.size() < n)
        return {};
    return Maker(m, plain).run(surface, level, seed);
}

}  // namespace uagfx::landpictures
