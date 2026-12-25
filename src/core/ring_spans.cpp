#include "core/ring_spans.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string_view>

#include "core/ring_boxes.hpp"

namespace uagfx::ringspans {

namespace {

using ringstands::Box;
using ringstands::kOn;
using Point = std::array<float, 2>;  // on the plan: x, z

constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
constexpr float kStep = 5.0f, kReach = 60.0f;  // on past a cut end by steps, so far, for what it comes down to
constexpr float kSteepest = 0.6f;              // it comes down by no more of its length
constexpr float kLies = 1.5f;                  // a deck over the ground it comes down to
constexpr float kNarrow = 4.0f;                // half as wide: a beam, no deck
constexpr float kFlat = 0.4f;                  // so much of its plan in level faces: a deck
constexpr float kLike = 2.0f;                  // no wider than so many of the other: one goes on from the other
constexpr std::string_view kRails = "\xB7\xB9\xC0\xCF";  // 레일

float apart(const Point& a, const Point& b) {
    return std::hypot(a[0] - b[0], a[1] - b[1]);
}

// what one walks or drives over, and its level by each end of its length: its level faces there, not its railings
struct Deck {
    bool is = false;
    std::array<float, 2> level = {0.0f, 0.0f};
};

Deck deckOf(const rsw::Model& at, const rsm::Model& file, const Box& b) {
    Deck out;
    const bool upright = ringstands::goesOn(at.file) && at.file.find(kRails) == at.file.npos;  // a wall, a fence
    if (!b.leans || b.half[1] < kNarrow || upright) return out;
    float flat = 0.0f, by[2] = {0.0f, 0.0f}, sum[2] = {0.0f, 0.0f};
    for (const rsm::Face& face : file.faces) {
        float c[3][3];
        for (int k = 0; k < 3; ++k) {
            std::copy(face.pos[k], face.pos[k] + 3, c[k]);
            rsw::placeInMap(at, c[k]);
        }
        const float u[3] = {c[1][0] - c[0][0], c[1][1] - c[0][1], c[1][2] - c[0][2]};
        const float v[3] = {c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2]};
        const float up = std::fabs(u[2] * v[0] - u[0] * v[2]);
        flat += 0.5f * up;
        for (const auto& p : c) {
            const float along = float(b.by(p[0], p[2])[1]) - b.middle(0);
            if (std::fabs(along) < ringstands::kEnd) continue;
            by[along > 0.0f] += up, sum[along > 0.0f] += up * p[1];
        }
    }
    out.is = flat >= kFlat * 4.0f * b.half[0] * b.half[1];
    for (size_t e = 0; e < 2; ++e) out.level[e] = sum[e] / by[e];  // NaN with none there: it comes down to nothing
    return out;
}

// the end of its length (0 from, 1 to), in the middle of its width
Point endOf(const Box& b, int end) {
    const float along = b.all[end ? 2 : 0], across = (b.all[1] + b.all[3]) * 0.5f;
    return {b.at[0] + along * b.way[0] - across * b.way[1], b.at[1] + along * b.way[1] + across * b.way[0]};
}

struct Spans {
    const nearring::Merged& m;
    const ringstands::Place& p;
    const std::vector<rsw::Model>& models;
    const std::vector<const rsm::Model*>& files;
    const std::vector<uint8_t>& out;
    const Ours& ours;

    struct Joint {
        uint32_t to = 0;
        int end = 0, there = 0;  // by which end of its own, by which of that one's
        Point at = {0.0f, 0.0f};
    };
    struct Held {
        bool is = false, post = false;  // by a post, not by the ground
        Point at = {0.0f, 0.0f};
    };
    // from a cut end on, piece by piece, to the first of them held from below
    struct Way {
        std::vector<uint32_t> of;
        std::vector<Point> by;  // where it comes to each; past the last of them where it goes on
        Held held;              // the last of them; by nothing: `at` its far end
        float length = 0.0f;    // from the end to there
    };

    std::vector<Box> boxes;
    std::vector<Deck> decks;
    std::vector<uint8_t> told;
    std::vector<std::vector<Joint>> joints;

    std::string_view kind(size_t i) const { return ringstands::kindOf(models[i].file); }
    void tell(size_t i) {
        if (told[i] || !files[i]) return;
        told[i] = 1, boxes[i] = ringstands::boxOf(models[i], *files[i]);
        decks[i] = deckOf(models[i], *files[i], boxes[i]);
    }
    bool join();  // decks of a kind that go on from each other; whether one kept does from one left out
    const Joint* next(uint32_t i, int end) const;  // to the kept one by its other end
    Held heldAt(uint32_t i, const Point& from) const;  // what holds one from below nearest to a place of its
    float oursBy(uint32_t i, const Point& at, const Point& way) const;  // the level of our deck that goes on from it
    float below(uint32_t i, int end) const;  // what its end comes down to: our deck, the ground past it; NaN: none
    Way wayFrom(uint32_t i, int end) const;
};

bool Spans::join() {
    const size_t n = models.size();
    boxes.resize(n), decks.resize(n), told.assign(n, 0), joints.resize(n);
    std::vector<std::string_view> kinds;  // of the decks left out
    const auto ofThem = [&](size_t i) { return std::find(kinds.begin(), kinds.end(), kind(i)) != kinds.end(); };
    for (size_t i = 0; i < n; ++i) {
        if (out[i]) tell(i);
        if (decks[i].is && !ofThem(i)) kinds.push_back(kind(i));
    }
    std::vector<uint8_t> are(n, 0);
    for (size_t i = 0; i < n; ++i) {
        if (ofThem(i)) tell(i);
        are[i] = decks[i].is;
    }
    bool cut = false;
    for (const ringstands::Touch& t : ringstands::touchingOf(boxes, are)) {
        const uint32_t a = t.of[0], b = t.of[1];
        if (kind(a) != kind(b)) continue;
        const Box &q = boxes[a], &r = boxes[b];
        const Point at = {t.middle(0), t.middle(1)};
        if (std::fabs(q.way[0] * r.way[0] + q.way[1] * r.way[1]) < ringstands::kInLine) continue;
        if (!q.ends(0, at[0], at[1]) || !r.ends(0, at[0], at[1])) continue;
        if (std::max(q.half[1], r.half[1]) > kLike * std::min(q.half[1], r.half[1])) continue;
        const int e = q.by(at[0], at[1])[1] > double(q.middle(0)), f = r.by(at[0], at[1])[1] > double(r.middle(0));
        joints[a].push_back({b, e, f, at}), joints[b].push_back({a, f, e, at});
        cut = cut || out[a] != out[b];
    }
    return cut;
}

const Spans::Joint* Spans::next(uint32_t i, int end) const {
    for (const Joint& j : joints[i])
        if (j.end != end && !out[j.to]) return &j;
    return nullptr;
}

Spans::Held Spans::heldAt(uint32_t i, const Point& from) const {
    const Box& b = boxes[i];
    Held best;
    const auto by = [&](const Point& at, bool post) {
        if (!best.is || apart(at, from) < apart(best.at, from)) best = {true, post, at};
    };
    const Point one = endOf(b, 0), other = endOf(b, 1);
    const int steps = std::max(1, int(apart(one, other) / kStep));
    for (int s = 0; s <= steps; ++s) {  // its makers' own dry ground
        const float along = float(s) / float(steps);
        const Point at = {one[0] + (other[0] - one[0]) * along, one[1] + (other[1] - one[1]) * along};
        ringstands::Under u;
        if (ringstands::underAt(m, p, at[0], at[1], u, false) && !u.wet && u.makers <= b.hi[1] + kOn) by(at, false);
    }
    for (size_t k = 0; k < models.size(); ++k) {  // a post: its foot lower, its top by its bottom
        const Box& u = boxes[k];
        if (!told[k] || out[k] || u.leaves || u.hi[1] <= b.hi[1] + kOn) continue;
        if (u.lo[1] < b.lo[1] - ringstands::kTouch || u.lo[1] > b.hi[1] + kOn || !ringstands::under(b, u)) continue;
        if (kind(k) == kind(i)) continue;  // the next piece of it
        by({(u.lo[0] + u.hi[0]) * 0.5f, (u.lo[2] + u.hi[2]) * 0.5f}, true);
    }
    return best;
}

float Spans::oursBy(uint32_t i, const Point& at, const Point& way) const {
    float level = kNone, best = kReach;
    if (!ours.models || !ours.files || ours.files->size() != ours.models->size()) return level;
    for (size_t k = 0; k < ours.models->size(); ++k) {
        rsw::Model mo = (*ours.models)[k];
        const rsm::Model* f = (*ours.files)[k];
        if (!f || ringstands::kindOf(mo.file) != kind(i)) continue;
        mo.pos[0] += ours.x, mo.pos[1] += ours.y, mo.pos[2] += ours.z;
        const Box b = ringstands::boxOf(mo, *f);
        const Deck d = deckOf(mo, *f, b);
        if (!d.is) continue;
        for (int e = 0; e < 2; ++e) {
            const Point to = endOf(b, e);
            const float dx = to[0] - at[0], dz = to[1] - at[1], on = std::fabs(dx * way[0] + dz * way[1]);
            if (std::fabs(dz * way[0] - dx * way[1]) > boxes[i].half[1] || on > best) continue;
            best = on, level = d.level[size_t(e)];
        }
    }
    return level;
}

float Spans::below(uint32_t i, int end) const {
    const Point at = endOf(boxes[i], end), from = endOf(boxes[i], 1 - end);
    const float length = apart(at, from);
    const Point way = {(at[0] - from[0]) / length, (at[1] - from[1]) / length};
    if (const float level = oursBy(i, at, way); std::isfinite(level)) return level;
    for (float on = 0.0f; on <= kReach; on += kStep) {
        const float x = at[0] + way[0] * on, z = at[1] + way[1] * on;
        ringstands::Under own;
        if (ringstands::underAt(m, p, x, z, own, false)) continue;  // over the neighbour's own
        if (const float ground = ringstands::ringAt(m, p, x, z); std::isfinite(ground)) return ground - kLies;
    }
    return kNone;
}

Spans::Way Spans::wayFrom(uint32_t i, int end) const {
    Way got;
    got.by.push_back(endOf(boxes[i], end));
    for (;;) {
        got.of.push_back(i);
        got.held = heldAt(i, got.by.back());
        const Joint* on = next(i, end);
        const bool last = got.held.is || !on || got.of.size() == models.size();  // a round one has no end
        if (last && !got.held.is) got.held.at = endOf(boxes[i], 1 - end);
        got.length += apart(got.by.back(), last ? got.held.at : on->at);
        if (on) got.by.push_back(on->at);
        if (last) return got;
        i = on->to, end = on->there;
    }
}

}  // namespace

Ends endsOf(const nearring::Merged& m, const ringstands::Place& p, const std::vector<rsw::Model>& models,
            const std::vector<const rsm::Model*>& files, const std::vector<uint8_t>& out,
            const std::vector<ringstands::Change>& changes, const Ours& ours) {
    const size_t n = models.size();
    Ends got{{}, out};
    if (!p.makers || p.makers->size() != size_t(p.width) * size_t(p.height) || p.zoom <= 0.0f || files.size() != n ||
        out.size() != n || changes.size() != n)
        return got;
    Spans s{m, p, models, files, out, ours, {}, {}, {}, {}};
    if (!s.join()) return got;
    for (size_t i = 0; i < n; ++i)
        if (!out[i]) s.tell(i);  // what may hold them up
    const auto changeAt = [&](uint32_t i, const Point& at) {  // as it is drawn now
        return std::isfinite(changes[i].down) ? changes[i].at(models[i], at[0], at[1]) : 0.0f;
    };
    for (uint32_t i = 0; i < n; ++i)
        for (int end = 0; end < 2; ++end) {
            if (out[i]) continue;
            bool cut = false, goes = false;
            for (const Spans::Joint& j : s.joints[i]) (out[j.to] ? cut : goes) |= j.end == end;
            if (!cut || goes) continue;
            const Point at = endOf(s.boxes[i], end);
            const float down = s.below(i, end) - s.decks[i].level[size_t(end)];
            if (!(down - changeAt(i, at) > kOn)) continue;  // it lies there, or lower; nothing below
            const Spans::Way way = s.wayFrom(i, end);
            const uint32_t last = way.of.back();
            const float change = changeAt(last, way.held.at);
            const bool lands = !way.held.post && down - change <= kSteepest * way.length;
            size_t least = 0;
            if (lands) {
                got.lands.push_back({int(i), at[0], at[1], down});
                got.lands.push_back({int(last), way.held.at[0], way.held.at[1], change});
            } else if (way.held.post) {  // it goes on no further than its first post
                for (size_t k = 1; k < way.by.size(); ++k)
                    if (apart(way.by[k], way.held.at) < apart(way.by[least], way.held.at)) least = k;
                for (size_t k = 0; k < least; ++k) got.out[way.of[k]] = 1;
            }
        }
    return got;
}

}  // namespace uagfx::ringspans
