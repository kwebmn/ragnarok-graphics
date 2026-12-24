#include "core/sea_surface.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace uagfx::seasurface {
namespace {

constexpr float kSame = 0.01f;              // levels no eye tells apart
constexpr int kCoarsest = 16, kSweeps = 4;  // the last grid's corners across at the most; sweeps to and fro on each
constexpr float kNone = std::numeric_limits<float>::quiet_NaN();

// a grid of corners, each coarser one's twice as wide apart: where it is held (NaN: nowhere), the film's height
struct Grid {
    int across = 0, down = 0;
    std::vector<float> held, film;
    size_t at(int x, int y) const { return size_t(y) * size_t(across) + size_t(x); }
};

Grid coarser(const Grid& g) {
    Grid c;
    c.across = g.across / 2 + 1, c.down = g.down / 2 + 1;
    const size_t n = size_t(c.across) * size_t(c.down);
    c.held.assign(n, 0.0f), c.film.assign(n, 0.0f);
    std::vector<uint8_t> count(n, 0);
    for (int y = 0; y < g.down; ++y)
        for (int x = 0; x < g.across; ++x) {
            const float v = g.held[g.at(x, y)];
            if (std::isnan(v)) continue;
            const size_t to = c.at((x + 1) / 2, (y + 1) / 2);
            c.held[to] += v, ++count[to];
        }
    for (size_t i = 0; i < n; ++i) c.held[i] = count[i] ? c.held[i] / float(count[i]) : kNone;
    return c;
}

// each corner not held the mean of those beside it (none past the grid's edge), `sweeps` times to and fro
void relax(Grid& g, int sweeps) {
    const auto one = [&g](int x, int y) {
        const size_t i = g.at(x, y);
        if (!std::isnan(g.held[i])) return;
        float sum = 0.0f;
        int n = 0;
        if (x > 0) sum += g.film[i - 1], ++n;
        if (x + 1 < g.across) sum += g.film[i + 1], ++n;
        if (y > 0) sum += g.film[i - size_t(g.across)], ++n;
        if (y + 1 < g.down) sum += g.film[i + size_t(g.across)], ++n;
        if (n) g.film[i] = sum / float(n);
    };
    for (int sweep = 0; sweep < sweeps; ++sweep) {
        for (int y = 0; y < g.down; ++y)
            for (int x = 0; x < g.across; ++x) one(x, y);
        for (int y = g.down; y-- > 0;)
            for (int x = g.across; x-- > 0;) one(x, y);
    }
}

// the film over `g` as it is held: a coarser grid's first, this one's from it
void stretch(Grid& g) {
    if (std::max(g.across, g.down) <= kCoarsest) {
        float mean = 0.0f;
        size_t held = 0;
        for (const float v : g.held)
            if (!std::isnan(v)) mean += (v - mean) / float(++held);
        for (size_t i = 0; i < g.film.size(); ++i) g.film[i] = std::isnan(g.held[i]) ? mean : g.held[i];
        relax(g, kCoarsest * kCoarsest);
        return;
    }
    Grid c = coarser(g);
    stretch(c);
    for (int y = 0; y < g.down; ++y)
        for (int x = 0; x < g.across; ++x) {
            const size_t i = g.at(x, y);
            const int cx = x / 2, cy = y / 2, dx = x & 1, dy = y & 1;
            g.film[i] = !std::isnan(g.held[i])
                            ? g.held[i]
                            : 0.25f * (c.film[c.at(cx, cy)] + c.film[c.at(cx + dx, cy)] + c.film[c.at(cx, cy + dy)] +
                                       c.film[c.at(cx + dx, cy + dy)]);
        }
    relax(g, kSweeps);
}

}  // namespace

float Surface::at(int x, int y) const {
    if (film_.empty()) return level_;
    x = std::clamp(x - x0_, 0, across_ - 1), y = std::clamp(y - y0_, 0, down_ - 1);
    const float held = held_[size_t(y) * size_t(across_) + size_t(x)];
    if (!std::isnan(held)) return held;
    const size_t i = size_t(y / kStep) * size_t(wide_) + size_t(x / kStep);
    const float tx = float(x % kStep) / float(kStep), ty = float(y % kStep) / float(kStep);
    const float a = film_[i] + (film_[i + 1] - film_[i]) * tx;
    const float b = film_[i + size_t(wide_)] + (film_[i + size_t(wide_) + 1] - film_[i + size_t(wide_)]) * tx;
    return a + (b - a) * ty;
}

Surface over(int width, int height, int ring, const std::vector<End>& ends, float level) {
    const int across = width + 2 * ring + 1, down = height + 2 * ring + 1;
    Surface s(-ring, -ring, across, down, level);
    if (width <= 0 || height <= 0 || ring < 0) return s;
    const size_t n = size_t(across) * size_t(down);
    const auto atOf = [&](const End& e) {
        const int x = e.x + ring, y = e.y + ring;
        return x < 0 || y < 0 || x >= across || y >= down ? n : size_t(y) * size_t(across) + size_t(x);
    };
    std::vector<uint8_t> count(n, 0);
    std::vector<size_t> corners;  // those held
    bool same = true;
    constexpr uint8_t kDone = 0xFF;  // held before: a river ending at a corner of a sea's leaves it at the sea's
    // held at those of the ends `take` says too, two at one corner between them
    const auto hold = [&](const auto& take) {
        const size_t before = corners.size();
        for (const End& e : ends) {
            const size_t i = atOf(e);
            if (i >= n || count[i] == kDone || !std::isfinite(e.level) || !take(e)) continue;
            if (!count[i]) s.held_[i] = 0.0f, corners.push_back(i);
            if (count[i] + 1 < kDone) s.held_[i] += e.level, ++count[i];
        }
        for (size_t k = before; k < corners.size(); ++k) {
            float& v = s.held_[corners[k]];
            v /= float(count[corners[k]]), count[corners[k]] = kDone;
            same = same && std::fabs(v - s.held_[corners[0]]) <= kSame;
        }
        return corners.size() - before;
    };
    const auto film = [&] {
        Grid g;
        g.across = s.wide_ = (across - 1) / kStep + 2, g.down = (down - 1) / kStep + 2;  // one past the last corner's
        const size_t all = size_t(g.across) * size_t(g.down);
        g.held.assign(all, 0.0f), g.film.assign(all, 0.0f);
        std::vector<uint8_t> by(all, 0);
        for (const size_t i : corners) {
            const int x = int(i % size_t(across)), y = int(i / size_t(across));
            const size_t to = g.at((x + kStep / 2) / kStep, (y + kStep / 2) / kStep);
            g.held[to] += s.held_[i], ++by[to];
        }
        for (size_t i = 0; i < all; ++i) g.held[i] = by[i] ? g.held[i] / float(by[i]) : kNone;
        stretch(g);
        s.film_ = std::move(g.film);
    };
    s.held_.assign(n, kNone);
    s.held = hold([](const End& e) { return e.sea && !e.shore; });
    if (s.held) s.level_ = s.held_[corners[0]];
    if (!same) film();
    // the others: where one is met the surface comes to it, and so within kMeets of the rest of its shore; where no sea
    // holds it, the first met give the level of a flat one - ours alone left a step along their shore. Then down to
    // those it stands over (3.0.27-beta.59), and so on till none is left
    const auto meet = [&] {
        const auto water = [](const End& e) { return !e.sea && !e.shore; };
        for (size_t met = 1; met;) {
            const bool first = corners.empty();
            met = hold([&](const End& e) { return water(e) && std::fabs(e.level - s.at(e.x, e.y)) <= kMeets; });
            if (!met) met = hold([&](const End& e) { return water(e) && e.level > s.at(e.x, e.y); });  // up is -y
            s.mouths += met;
            if (met && first) s.level_ = s.held_[corners[0]];
            if (met && !same) film();
        }
    };
    meet();
    s.shores = hold([](const End& e) { return e.shore; });
    if (s.shores) {
        if (corners.size() == s.shores) s.level_ = s.held_[corners[0]];
        if (!same) film();
        meet();
    }
    if (same) s.held_ = {};
    return s;
}

}  // namespace uagfx::seasurface
