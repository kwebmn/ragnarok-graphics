#include "core/ring_stands.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace uagfx::ringstands {

namespace {

// how fast what touches a model holds it, each by its square - the firmest nearly alone: what is under it (kBroad of
// the smaller one's plan shared at least) by that share; from the side a tenth of it, kLeast always - a bridge's pieces
// end to end alike; the ground it reaches by a side: the share of its plan there, squared; the water it stands or
// floats in - a pier comes down to it over some pieces; the ground at its middle hardly - for what nothing else holds
constexpr float kTouch = 1.0f;
constexpr float kBroad = 0.25f, kBeside = 0.1f, kLeast = 0.01f, kAfloat = 0.003f, kOwn = 1e-4f;
constexpr float kStill = 0.01f;  // a change no larger: none
constexpr int kRounds = 12;      // of the solving, each with those past their limits held at them

// the ground at a place of the neighbour's (its .rsw's x, z): its makers', and how far down the ring's lies from it;
// the same of its water, where that lies over it and the ring's still does
struct Under {
    float makers = 0.0f, change = 0.0f;
    float water = 0.0f, waterChange = 0.0f;
    bool wet = false;
};

bool underAt(const nearring::Merged& m, const Place& p, float x, float z, Under& out) {
    const float fx = x / p.zoom + float(p.width) * 0.5f, fy = z / p.zoom + float(p.height) * 0.5f;
    const int cx = int(std::floor(fx)), cy = int(std::floor(fy));
    const int gx = p.x0 + cx, gy = p.y0 + cy;
    if (cx < 0 || cy < 0 || cx >= p.width || cy >= p.height) return false;
    if (gx < 0 || gy < 0 || gx >= m.g.width || gy >= m.g.height) return false;
    const size_t at = size_t(gy) * size_t(m.g.width) + size_t(gx);
    if (m.owner[at] != p.index || m.g.cells[at].top < 0) return false;
    const std::array<float, 4>& was = (*p.makers)[size_t(cy) * size_t(p.width) + size_t(cx)];
    const float u = fx - float(cx), v = fy - float(cy);
    const float w[4] = {(1.0f - u) * (1.0f - v), u * (1.0f - v), (1.0f - u) * v, u * v};
    const bool waters = p.surface && p.surface->size() >= at * 4 + 4;
    float ring = 0.0f, surface = 0.0f;
    out.makers = 0.0f;
    for (size_t k = 0; k < 4; ++k) {
        out.makers += w[k] * was[k], ring += w[k] * m.g.cells[at].h[k];
        surface += waters ? w[k] * (*p.surface)[at * 4 + k] : 0.0f;
    }
    out.change = ring - p.lift - out.makers;
    out.wet = p.water < out.makers && waters && surface < ring;  // up is -y; NaN: no water
    if (out.wet) out.water = p.water, out.waterChange = surface - p.lift - p.water;
    return true;
}

// a model as the map places it (up is -y: lo[1] its top, hi[1] its bottom), and what of it lies within kFootUp of its
// bottom
struct Box {
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    float foot[4] = {1e9f, 1e9f, -1e9f, -1e9f};  // x0, z0, x1, z1
};

Box boxOf(const rsw::Model& at, const rsm::Model& file) {
    float o[3] = {0, 0, 0}, way[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};  // rsw::placeInMap once an axis
    rsw::placeInMap(at, o);
    for (auto& w : way) {
        rsw::placeInMap(at, w);
        for (int k = 0; k < 3; ++k) w[k] -= o[k];
    }
    Box b;
    std::vector<std::array<float, 3>> corners;
    corners.reserve(file.faces.size() * 3);
    for (const rsm::Face& face : file.faces)
        for (const auto& c : face.pos) {
            std::array<float, 3> p;
            for (size_t k = 0; k < 3; ++k) {
                p[k] = o[k] + c[0] * way[0][k] + c[1] * way[1][k] + c[2] * way[2][k];
                b.lo[k] = std::min(b.lo[k], p[k]), b.hi[k] = std::max(b.hi[k], p[k]);
            }
            corners.push_back(p);
        }
    for (const std::array<float, 3>& c : corners) {
        if (c[1] < b.hi[1] - kFootUp) continue;
        b.foot[0] = std::min(b.foot[0], c[0]), b.foot[1] = std::min(b.foot[1], c[2]);
        b.foot[2] = std::max(b.foot[2], c[0]), b.foot[3] = std::max(b.foot[3], c[2]);
    }
    return b;
}

// the ground a model reaches: how much of its plan, how far down the ring's lies there - the mean, the most
struct Contact {
    float share = 0.0f, change = 0.0f, low = -1e9f;
};

// plan: x0, z0, x1, z1; the makers' ground there between top and bottom (up is -y), kOn past them at the most - the
// land alone (dry) or the beds under the water too
Contact contactOf(const nearring::Merged& m, const Place& p, const float (&plan)[4], float top, float bottom,
                  bool dry) {
    const auto samples = [&](float from, float to) {  // half a cell apart: its ends and what lies between
        return std::clamp(int((to - from) / (p.zoom * 0.5f)) + 2, 2, 48);
    };
    const int nx = samples(plan[0], plan[2]), nz = samples(plan[1], plan[3]);
    Contact out;
    int on = 0;
    for (int j = 0; j < nz; ++j)
        for (int k = 0; k < nx; ++k) {
            Under u;
            if (!underAt(m, p, plan[0] + (plan[2] - plan[0]) * float(k) / float(nx - 1),
                         plan[1] + (plan[3] - plan[1]) * float(j) / float(nz - 1), u) ||
                u.makers < top - kOn || u.makers > bottom + kOn || (dry && u.wet))
                continue;
            out.change += u.change, out.low = std::max(out.low, u.change), ++on;
        }
    if (on) out.change /= float(on), out.share = float(on) / float(nx * nz);
    return out;
}

struct Link {
    uint32_t to = 0;
    float weight = 0.0f;
};

// for each free one, what its box touches (told: those with a box)
std::vector<std::vector<Link>> linksOf(const std::vector<Box>& boxes, const std::vector<uint8_t>& told,
                                       const std::vector<uint8_t>& free) {
    std::vector<std::vector<Link>> out(boxes.size());
    std::vector<uint32_t> order;
    for (size_t k = 0; k < boxes.size(); ++k)
        if (told[k]) order.push_back(uint32_t(k));
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return boxes[a].lo[0] < boxes[b].lo[0]; });
    const auto plan = [](const Box& b) { return (b.hi[0] - b.lo[0] + kTouch) * (b.hi[2] - b.lo[2] + kTouch); };
    for (size_t a = 0; a < order.size(); ++a) {
        const Box& p = boxes[order[a]];
        for (size_t b = a + 1; b < order.size() && boxes[order[b]].lo[0] <= p.hi[0] + kTouch; ++b) {
            const Box& q = boxes[order[b]];
            if (!free[order[a]] && !free[order[b]]) continue;
            if (p.lo[1] > q.hi[1] + kTouch || q.lo[1] > p.hi[1] + kTouch) continue;
            if (p.lo[2] > q.hi[2] + kTouch || q.lo[2] > p.hi[2] + kTouch) continue;
            const float x = std::min(p.hi[0], q.hi[0]) - std::max(p.lo[0], q.lo[0]) + kTouch;
            const float z = std::min(p.hi[2], q.hi[2]) - std::max(p.lo[2], q.lo[2]) + kTouch;
            const Box &upper = p.hi[1] < q.hi[1] ? p : q, &lower = p.hi[1] < q.hi[1] ? q : p;
            const float shared = std::clamp(x * z / std::min(plan(p), plan(q)), 0.0f, 1.0f);
            // under it: its bottom lower, its top no higher
            const bool under = shared >= kBroad && lower.hi[1] > upper.hi[1] + kTouch &&
                               lower.lo[1] >= upper.lo[1] - kTouch;
            const float held = std::max(kLeast, shared * (under ? 1.0f : kBeside));
            out[order[a]].push_back({order[b], held * held}), out[order[b]].push_back({order[a], held * held});
        }
    }
    return out;
}

// what does not stand on the ground at its middle: it goes with what holds it, between two limits
struct Free {
    float own = 0.0f, hold = 0.0f;  // the ground's or the water's change at its middle, how fast that holds it
    Contact by;                     // the ground it reaches by a side
    float least = -1e9f, most = 1e9f;
};

// the free ones a change reaches, by links through free ones
std::vector<uint32_t> reached(const std::vector<float>& change, const std::vector<uint8_t>& free,
                              const std::vector<Free>& held, const std::vector<std::vector<Link>>& links) {
    std::vector<uint32_t> out;
    std::vector<uint8_t> in(free.size(), 0);
    const auto take = [&](uint32_t i) {
        if (free[i] && !in[i]) in[i] = 1, out.push_back(i);
    };
    for (uint32_t i = 0; i < free.size(); ++i) {
        if (!free[i] || (links[i].empty() && held[i].hold == kOwn)) continue;  // that one: with its middle's ground
        bool moves = std::fabs(change[i]) > kStill || std::fabs(held[i].by.change * held[i].by.share) > kStill;
        for (const Link& l : links[i]) moves = moves || std::fabs(change[l.to]) > kStill;
        if (moves) take(i);
    }
    for (size_t at = 0; at < out.size(); ++at)
        for (const Link& l : links[out[at]]) take(l.to);
    return out;
}

// the free ones where all that holds them is in balance (a sum of squares the least): conjugate gradients - a deck held
// by its pillar ten thousand times as fast as by the next deck does not settle by sweeps. Those past a limit at it, and
// again; a boat that may go no higher then holds nothing by its side - no pier is pulled down to the water by it
void settle(std::vector<float>& change, const std::vector<uint8_t>& free, const std::vector<Free>& held,
            const std::vector<std::vector<Link>>& links) {
    const std::vector<uint32_t> list = reached(change, free, held, links);
    const size_t n = list.size();
    std::vector<int32_t> rowOf(change.size(), -1);
    for (size_t k = 0; k < n; ++k) rowOf[list[k]] = int32_t(k);
    enum : uint8_t { kFree, kMost, kLeastAt };
    std::vector<uint8_t> at(n, kFree);
    std::vector<double> x(n), whole(n), r(n), z(n), way(n), by(n);
    for (size_t k = 0; k < n; ++k) x[k] = double(change[list[k]]);
    // what all that holds one pulls it by, from where it is; `all`: how fast they hold it
    const auto force = [&](size_t k, double& all) {
        const Free& f = held[list[k]];
        const double ground = std::pow(double(f.by.share), 4.0), middle = double(f.hold) * double(f.hold);
        double sum = ground * (double(f.by.change) - x[k]) + middle * (double(f.own) - x[k]);
        all = ground + middle;
        for (const Link& l : links[list[k]]) {
            const int32_t to = rowOf[l.to];
            if (!at[k] && to >= 0 && at[size_t(to)] == kLeastAt && l.weight < kBroad * kBroad) continue;
            sum += double(l.weight) * ((to < 0 ? double(change[l.to]) : x[size_t(to)]) - x[k]);
            all += double(l.weight);
        }
        return sum;
    };
    for (int round = 0; n && round < kRounds; ++round) {
        double rz = 0.0;
        for (size_t k = 0; k < n; ++k) {
            r[k] = force(k, whole[k]);
            if (at[k]) r[k] = 0.0;
            z[k] = way[k] = r[k] / whole[k], rz += r[k] * z[k];
        }
        for (size_t step = 0; step < 4 * n + 50; ++step) {
            double off = 0.0, sum = 0.0, next = 0.0;
            for (size_t k = 0; k < n; ++k) off = std::max(off, std::fabs(z[k]));
            if (off < 1e-8) break;
            for (size_t k = 0; k < n; ++k) {
                by[k] = at[k] ? 0.0 : whole[k] * way[k];
                if (at[k]) continue;
                for (const Link& l : links[list[k]])
                    if (const int32_t to = rowOf[l.to]; to >= 0 && !at[size_t(to)])
                        by[k] -= double(l.weight) * way[size_t(to)];
                sum += way[k] * by[k];
            }
            if (sum <= 0.0) break;
            for (size_t k = 0; k < n; ++k) {
                x[k] += rz / sum * way[k], r[k] -= rz / sum * by[k];
                z[k] = r[k] / whole[k], next += r[k] * z[k];
            }
            for (size_t k = 0; k < n; ++k) way[k] = z[k] + next / rz * way[k];
            rz = next;
        }
        bool more = false;
        for (size_t k = 0; k < n; ++k) {  // past a limit: at it; pulled back from it: free again
            const Free& f = held[list[k]];
            double all = 0.0;
            if (at[k]) {
                const double pulled = force(k, all);
                if (at[k] == kMost ? pulled < -1e-9 : pulled > 1e-9) at[k] = kFree, more = true;
            } else if (x[k] > double(f.most) + 1e-3) {
                at[k] = kMost, x[k] = double(f.most), more = true;
            } else if (x[k] < double(f.least) - 1e-3) {
                at[k] = kLeastAt, x[k] = double(f.least), more = true;
            }
        }
        if (!more) break;
    }
    for (size_t k = 0; k < n; ++k)
        change[list[k]] = std::clamp(float(x[k]), held[list[k]].least, held[list[k]].most);
}

}  // namespace

std::vector<float> changesOf(const nearring::Merged& m, const Place& p, const std::vector<rsw::Model>& models,
                             const std::vector<const rsm::Model*>& files, const std::vector<float>& given) {
    const size_t n = models.size();
    std::vector<float> out(n, std::nanf(""));
    if (!p.makers || p.makers->size() != size_t(p.width) * size_t(p.height) || p.zoom <= 0.0f || files.size() != n)
        return out;
    std::vector<Box> boxes(n);
    std::vector<uint8_t> told(n, 0), free(n, 0);
    std::vector<Free> held(n);
    for (size_t i = 0; i < n; ++i) {
        Under at;
        const bool set = i < given.size() && std::isfinite(given[i]);
        if (!files[i] || files[i]->faces.empty()) continue;
        if (!set && !underAt(m, p, models[i].pos[0], models[i].pos[2], at)) continue;
        const Box& b = boxes[i] = boxOf(models[i], *files[i]);
        told[i] = 1;
        if (set) {
            out[i] = given[i];
            continue;
        }
        if (at.wet && b.lo[1] < at.water) {  // it comes out of the water
            const float over = at.water - b.hi[1], plan[4] = {b.lo[0], b.lo[2], b.hi[0], b.hi[2]};
            out[i] = at.waterChange, free[i] = 1;
            held[i] = {out[i], kAfloat, contactOf(m, p, plan, b.lo[1], b.hi[1], true)};
            if (over > 0.0f)  // over it: not into it, no nearer than kOn but as near as it was
                held[i].hold = kOwn, held[i].most = out[i] + std::max(over - kOn, 0.0f);
            else  // in it: its foot no higher than the water
                held[i].least = out[i] + over;
            continue;
        }
        out[i] = at.change;
        const float over = at.makers - b.hi[1];  // its bottom over the ground at its middle
        if (std::fabs(over) <= kOn) continue;    // it stands there
        const Contact c = contactOf(m, p, b.foot, b.hi[1], b.hi[1], false);
        if (over > kOn)  // not into the ground: no nearer to it than what stands on it
            free[i] = 1, held[i] = {out[i], kOwn, c, -1e9f, out[i] + over - kOn};
        else if (c.share > 0.0f)  // dug in there: no lower than with the ground it stands on
            out[i] = std::min(out[i], std::max(c.change, c.low - kAir));
    }
    settle(out, free, held, linksOf(boxes, told, free));
    return out;
}

}  // namespace uagfx::ringstands
