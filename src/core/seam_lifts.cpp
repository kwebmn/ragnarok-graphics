#include "core/seam_lifts.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

#include "core/near_ring.hpp"

namespace uagfx::seamlift {

namespace {

constexpr float kNoHeight = std::numeric_limits<float>::quiet_NaN();
// what an ask weighs: a seam's pair (with ours, in the ring, between two next maps), a wet one so many times that, all
// the warps between two maps together (with ours; the others' times their seam's), a map's lean to where it was
constexpr double kOurs = 2.0, kRing = 1.0, kNext = 0.5;
constexpr double kWater = 24.0;
constexpr double kOurPortals = 120.0, kPortals = 60.0;
constexpr double kPrior = 4.0;
constexpr size_t kQuantiles = 48;  // a seam's pairs stood for by so many of their steps at the most

float meanOf(const gnd::Cell& c) { return (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f; }

bool whole(const gnd::Ground& g) {
    return g.width > 0 && g.height > 0 && g.cells.size() >= size_t(g.width) * size_t(g.height);
}

// the ground's height round a game cell: the middle one of its 3 x 3 ground cells' corners (NaN: no ground there)
float heightBy(const gnd::Ground& g, int x, int y) {
    std::vector<float> v;
    for (int j = y / 2 - 1; j <= y / 2 + 1; ++j)
        for (int i = x / 2 - 1; i <= x / 2 + 1; ++i) {
            if (i < 0 || j < 0 || i >= g.width || j >= g.height) continue;
            const gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
            if (c.top >= 0) v.insert(v.end(), c.h, c.h + 4);
        }
    if (v.empty()) return kNoHeight;
    std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
    return v[v.size() / 2];
}

double weightOf(const std::vector<Body>& bodies, int p, int q) {
    if (p == kSea) return kRing;
    if (p < 0) return kOurs;
    return bodies[size_t(p)].next && bodies[size_t(q)].next ? kNext : kRing;
}

// what one ask is: q lifted by `step` more than p
struct Ask {
    int p = -1, q = 0;
    double step = 0.0, weight = 0.0, soft = kSoft;
};

// The lifts asked for. A map or several with one water are one unknown, each its own `off_` from the group's; ours and
// the held ones known
class Lifts {
public:
    Lifts(float ourLevel, const std::vector<Body>& bodies, const std::vector<Seam>& seams,
          const std::vector<Portal>& portals)
        : ourLevel_(ourLevel), bodies_(bodies), seams_(seams), lift_(bodies.size()), off_(bodies.size(), 0.0),
          group_(bodies.size()), held_(bodies.size()) {
        for (size_t k = 0; k < bodies.size(); ++k)
            lift_[k] = double(bodies[k].lift), group_[k] = int(k), held_[k] = bodies[k].held || bodies[k].hung;
        std::map<std::pair<int, int>, size_t> count;
        for (const Portal& t : portals)
            if (asks(t.p, t.q)) ++count[{t.p, t.q}];
        for (const Portal& t : portals)
            if (asks(t.p, t.q))
                asks_.push_back({t.p, t.q, double(t.step),
                                 (t.p < 0 ? kOurPortals : kPortals * weightOf(bodies, t.p, t.q)) /
                                     double(count[{t.p, t.q}]),
                                 kSoft});
        for (const Seam& s : seams) {
            if (!asks(s.p, s.q)) continue;
            const double weight = weightOf(bodies, s.p, s.q);
            std::vector<float> steps = s.steps;
            std::sort(steps.begin(), steps.end());
            const size_t of = std::min(steps.size(), kQuantiles);
            for (size_t k = 0; k < of; ++k)
                asks_.push_back({s.p, s.q, double(steps[(2 * k + 1) * steps.size() / (2 * of)]),
                                 weight * double(steps.size()) / double(of), kSoft});
            if (s.wet) asks_.push_back({s.p, s.q, water(s), weight * kWater * double(s.wet), kSoftWet});
        }
    }
    void run() {
        settle();
        while (join()) settle();
    }
    double liftOf(int p) const { return p < 0 ? 0.0 : lift_[size_t(p)]; }

private:
    bool heldAt(int p) const { return p < 0 || held_[size_t(group_[size_t(p)])]; }
    // one asks nothing of a map that hangs, nor two held ones of each other
    bool asks(int p, int q) const {
        if ((p >= 0 && bodies_[size_t(p)].hung) || bodies_[size_t(q)].hung) return false;
        return !(heldAt(p) && heldAt(q));
    }
    double levelOf(int p) const { return double(p < 0 ? ourLevel_ : bodies_[size_t(p)].level); }
    double water(const Seam& s) const { return (s.p == kSea ? double(s.level) : levelOf(s.p)) - levelOf(s.q); }

    // the least sum: by turns the weights the soft ends give at the lifts as they are, and the lifts by them (iterated
    // least squares - the sum bowl-shaped, one lowest place)
    void settle() {
        const size_t count = bodies_.size();
        std::vector<int> at(count, -1), members;
        std::vector<double> start;
        for (size_t k = 0; k < count; ++k)
            if (group_[k] == int(k) && !held_[k])
                at[k] = int(members.size()), members.push_back(0), start.push_back(0.0);
        const size_t n = members.size();
        if (!n) return;
        const auto unknown = [&](int p) { return p < 0 ? -1 : at[size_t(group_[size_t(p)])]; };
        for (size_t k = 0; k < count; ++k)
            if (const int u = unknown(int(k)); u >= 0)
                start[size_t(u)] += double(bodies_[k].lift) - off_[k], ++members[size_t(u)];
        std::vector<double> x(n);
        for (size_t k = 0; k < count; ++k)
            if (at[k] >= 0) x[size_t(at[k])] = lift_[k], start[size_t(at[k])] /= double(members[size_t(at[k])]);
        for (int round = 0; round < 200; ++round) {
            std::vector<double> a(n * n, 0.0), b(n, 0.0);
            for (size_t k = 0; k < n; ++k) {
                const double w = kPrior * double(members[k]);
                a[k * n + k] = w, b[k] = w * (start[k] - x[k]);
            }
            for (const Ask& t : asks_) {
                const int p = unknown(t.p), q = unknown(t.q);
                if (p == q) continue;  // of one group, or both known
                const double lp = p < 0 ? liftOf(t.p) : x[size_t(p)] + off_[size_t(t.p)];
                const double lq = q < 0 ? liftOf(t.q) : x[size_t(q)] + off_[size_t(t.q)];
                const double r = t.step - (lq - lp);
                const double w = t.weight * std::min(1.0, t.soft / std::max(std::fabs(r), 1e-9));
                if (q >= 0) a[size_t(q) * n + size_t(q)] += w, b[size_t(q)] += w * r;
                if (p >= 0) a[size_t(p) * n + size_t(p)] += w, b[size_t(p)] -= w * r;
                if (p >= 0 && q >= 0) a[size_t(p) * n + size_t(q)] -= w, a[size_t(q) * n + size_t(p)] -= w;
            }
            double most = 0.0;
            solve(a, b);
            for (size_t k = 0; k < n; ++k) x[k] += b[k], most = std::max(most, std::fabs(b[k]));
            if (most < 0.02) break;
        }
        for (size_t k = 0; k < count; ++k)
            if (const int u = unknown(int(k)); u >= 0) lift_[k] = x[size_t(u)] + off_[k];
    }
    // a x = b, the answer in b (Gauss; a symmetric, each row's own the largest by the lean)
    static void solve(std::vector<double>& a, std::vector<double>& b) {
        const size_t n = b.size();
        for (size_t c = 0; c < n; ++c)
            for (size_t r = c + 1; r < n; ++r) {
                const double f = a[r * n + c] / a[c * n + c];
                if (f == 0.0) continue;
                for (size_t k = c; k < n; ++k) a[r * n + k] -= f * a[c * n + k];
                b[r] -= f * b[c];
            }
        for (size_t c = n; c-- > 0;) {
            for (size_t k = c + 1; k < n; ++k) b[c] -= a[c * n + k] * b[k];
            b[c] /= a[c * n + c];
        }
    }
    // the two waters nearest to one level over a seam made one: a group at the other's, or held where the other is
    bool join() {
        const Seam* best = nullptr;
        double least = kOneWater;
        for (const Seam& s : seams_) {
            if (!s.wet || !asks(s.p, s.q) || (s.p >= 0 && group_[size_t(s.p)] == group_[size_t(s.q)])) continue;
            const double apart = std::fabs(water(s) - (liftOf(s.q) - liftOf(s.p)));
            if (apart < least) least = apart, best = &s;
        }
        if (!best) return false;
        const int p = best->p, q = best->q;
        const double by = water(*best) - (liftOf(q) - liftOf(p));  // q's to p's
        if (heldAt(p)) {
            move(group_[size_t(q)], by);
            held_[size_t(group_[size_t(q)])] = 1;
        } else if (heldAt(q)) {
            move(group_[size_t(p)], -by);
            held_[size_t(group_[size_t(p)])] = 1;
        } else {
            const int from = group_[size_t(q)], to = group_[size_t(p)];
            move(from, by);
            for (int& g : group_)
                if (g == from) g = to;
            for (size_t k = 0; k < group_.size(); ++k)
                if (group_[k] == to) off_[k] = lift_[k] - lift_[size_t(to)];
        }
        return true;
    }
    void move(int group, double by) {
        for (size_t k = 0; k < group_.size(); ++k)
            if (group_[k] == group) lift_[k] += by;
    }

    float ourLevel_;
    const std::vector<Body>& bodies_;
    const std::vector<Seam>& seams_;
    std::vector<Ask> asks_;
    std::vector<double> lift_, off_;
    std::vector<int> group_;  // the first of those it is one water with; itself
    std::vector<uint8_t> held_;  // a group's, by its first
};

}  // namespace

std::vector<Seam> seamsOf(const gnd::Ground& ours, bool oursHung, float ourLevel, const std::vector<Body>& bodies,
                          const SeaAt& seaAt) {
    if (!whole(ours) || bodies.empty()) return {};
    // the grid of them all, each cell the first one's laid with ground there (ours its whole rectangle)
    const int w = ours.width, h = ours.height;
    std::vector<int> px(bodies.size()), py(bodies.size());
    int minX = 0, minY = 0, maxX = w, maxY = h;
    for (size_t p = 0; p < bodies.size(); ++p) {
        const Body& b = bodies[p];
        if (b.hung || !whole(*b.g)) continue;
        nearring::firstCellOf(ours, {b.g, b.dx, b.dz, 0.0f}, px[p], py[p]);
        minX = std::min(minX, px[p]), minY = std::min(minY, py[p]);
        maxX = std::max(maxX, px[p] + b.g->width), maxY = std::max(maxY, py[p] + b.g->height);
    }
    const int W = maxX - minX, H = maxY - minY;
    constexpr int16_t kNobody = -2;
    std::vector<int16_t> owner(size_t(W) * size_t(H), kNobody);
    const auto index = [&](int x, int y) { return size_t(y) * size_t(W) + size_t(x); };
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) owner[index(i - minX, j - minY)] = -1;
    const auto groundAt = [&](int o, int x, int y) -> const gnd::Cell* {  // o's own there, null none
        const gnd::Ground& g = o < 0 ? ours : *bodies[size_t(o)].g;
        const int i = x + minX - (o < 0 ? 0 : px[size_t(o)]), j = y + minY - (o < 0 ? 0 : py[size_t(o)]);
        const size_t k = size_t(j) * size_t(g.width) + size_t(i);
        const std::vector<uint8_t>* left = o < 0 ? nullptr : bodies[size_t(o)].left;
        return g.cells[k].top < 0 || (left && k < left->size() && (*left)[k]) ? nullptr : &g.cells[k];
    };
    for (size_t p = 0; p < bodies.size(); ++p) {
        const gnd::Ground& g = *bodies[p].g;
        if (bodies[p].hung || !whole(g)) continue;
        for (int j = 0; j < g.height; ++j)
            for (int i = 0; i < g.width; ++i) {
                const int x = px[p] + i - minX, y = py[p] + j - minY;
                if (owner[index(x, y)] == kNobody && groundAt(int(p), x, y)) owner[index(x, y)] = int16_t(p);
            }
    }
    // a side's height from (x, y) back along (sx, sy) while its owner's: 0 no ground, 1 dry, 2 under water
    const auto sideOf = [&](int x, int y, int sx, int sy, int o, float& height) {
        const float level = o < 0 ? ourLevel : bodies[size_t(o)].level;
        int taken = 0, wet = 0;
        height = 0.0f;
        for (int k = 0; k < kReach && taken < kDeep; ++k, x += sx, y += sy) {
            if (x < 0 || y < 0 || x >= W || y >= H || owner[index(x, y)] != o) break;
            const gnd::Cell* c = groundAt(o, x, y);
            if (!c) continue;
            const float bed = meanOf(*c);
            const bool under = std::isfinite(level) && bed > level;  // up is -y
            height += under ? level : bed, wet += under, ++taken;
        }
        if (!taken) return 0;
        height /= float(taken);
        return wet * 2 > taken ? 2 : 1;
    };
    std::map<std::pair<int, int>, Seam> seams;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int a = owner[index(x, y)];
            if (a == kNobody || (a < 0 && oursHung)) continue;
            for (int d = 0; d < 2; ++d) {
                const int sx = d == 0 ? 1 : 0, sy = 1 - sx;
                int nx = x + sx, ny = y + sy;
                for (int gap = 0; gap < kGap && nx < W && ny < H && owner[index(nx, ny)] == kNobody; ++gap)
                    nx += sx, ny += sy;
                if (nx >= W || ny >= H) continue;
                const int b = owner[index(nx, ny)];
                if (b == kNobody || b == a || (b < 0 && oursHung)) continue;
                float ha = 0.0f, hb = 0.0f;
                const int sa = sideOf(x, y, -sx, -sy, a, ha);
                const int sb = sa ? sideOf(nx, ny, sx, sy, b, hb) : 0;
                if (!sa || !sb) continue;
                Seam& s = seams[{std::min(a, b), std::max(a, b)}];
                s.p = std::min(a, b), s.q = std::max(a, b);
                if (sa == 2 && sb == 2) ++s.wet;
                else s.steps.push_back(a < b ? ha - hb : hb - ha);
            }
        }
    // and the next maps' waters by the sea past them all
    std::vector<std::vector<float>> met(bodies.size());
    for (int y = 0; y < H && seaAt; ++y)
        for (int x = 0; x < W; ++x) {
            const int o = owner[index(x, y)];
            if (o < 0 || !bodies[size_t(o)].next || !std::isfinite(bodies[size_t(o)].level)) continue;
            for (int d = 0; d < 4; ++d) {
                const int sx = d == 0 ? 1 : d == 1 ? -1 : 0, sy = d == 2 ? 1 : d == 3 ? -1 : 0;
                const auto taken = [&](int i, int j) {
                    return i >= 0 && j >= 0 && i < W && j < H && owner[index(i, j)] != kNobody;
                };
                float sea = kNoHeight, height = 0.0f;
                for (int k = 1; k <= kGap + 1 && !std::isfinite(sea) && !taken(x + k * sx, y + k * sy); ++k)
                    sea = seaAt(x + k * sx + minX, y + k * sy + minY);
                if (std::isfinite(sea) && sideOf(x, y, -sx, -sy, o, height) == 2) met[size_t(o)].push_back(sea);
            }
        }
    for (size_t q = 0; q < met.size(); ++q) {
        std::vector<float>& levels = met[q];
        if (levels.empty()) continue;
        std::nth_element(levels.begin(), levels.begin() + std::ptrdiff_t(levels.size() / 2), levels.end());
        Seam& s = seams[{kSea, int(q)}];
        s.p = kSea, s.q = int(q), s.wet = levels.size(), s.level = levels[levels.size() / 2];
    }
    std::vector<Seam> out;
    for (auto& [key, s] : seams)
        if (s.steps.size() + s.wet >= kLeast) out.push_back(std::move(s));
    return out;
}

std::vector<Portal> portalsOf(const std::string& ourMap, const gnd::Ground& ours, const std::vector<Body>& bodies,
                              const std::vector<worldplace::Link>& warps) {
    if (!whole(ours)) return {};
    std::map<std::string, int> at;
    for (size_t k = bodies.size(); k-- > 0;)
        if (whole(*bodies[k].g)) at[bodies[k].map] = int(k);
    at[ourMap] = -1;
    std::vector<Portal> out;
    for (const worldplace::Link& t : warps) {
        const auto from = at.find(t.from), to = at.find(t.to);
        if (from == at.end() || to == at.end() || from->second == to->second) continue;
        const auto groundOf = [&](int o) -> const gnd::Ground& { return o < 0 ? ours : *bodies[size_t(o)].g; };
        const float here = heightBy(groundOf(from->second), t.x, t.y);
        const float there = heightBy(groundOf(to->second), t.tx, t.ty);
        if (!std::isfinite(here) || !std::isfinite(there)) continue;
        const bool forth = from->second < to->second;
        out.push_back({std::min(from->second, to->second), std::max(from->second, to->second),
                       forth ? here - there : there - here});
    }
    return out;
}

std::vector<float> liftsOf(float ourLevel, const std::vector<Body>& bodies, const std::vector<Seam>& seams,
                           const std::vector<Portal>& portals) {
    Lifts lifts(ourLevel, bodies, seams, portals);
    lifts.run();
    std::vector<float> out(bodies.size());
    for (size_t k = 0; k < bodies.size(); ++k)
        out[k] = bodies[k].held || bodies[k].hung ? bodies[k].lift : float(lifts.liftOf(int(k)));
    for (size_t k = 0; k < bodies.size(); ++k) {
        if (!bodies[k].hung || bodies[k].held) continue;
        std::vector<float> by;  // where its warps to what does not hang lay it
        for (const Portal& t : portals) {
            const int other = t.p == int(k) ? t.q : t.q == int(k) ? t.p : int(k);
            if (other == int(k) || (other >= 0 && bodies[size_t(other)].hung)) continue;
            by.push_back((other < 0 ? 0.0f : out[size_t(other)]) + (t.q == int(k) ? t.step : -t.step));
        }
        if (by.empty()) continue;
        std::nth_element(by.begin(), by.begin() + std::ptrdiff_t(by.size() / 2), by.end());
        out[k] = by[by.size() / 2];
    }
    return out;
}

std::vector<float> lay(const std::string& ourMap, const gnd::Ground& ours, bool oursHung, float ourLevel,
                       const std::vector<Body>& bodies, const std::vector<worldplace::Link>& warps,
                       const SeaAt& seaAt) {
    if (bodies.empty()) return {};
    return liftsOf(ourLevel, bodies, seamsOf(ours, oursHung, ourLevel, bodies, seaAt),
                   portalsOf(ourMap, ours, bodies, warps));
}

}  // namespace uagfx::seamlift
