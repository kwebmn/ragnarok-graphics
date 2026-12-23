#include "core/ring_stands.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include "core/garlands.hpp"

namespace uagfx::ringstands {

namespace {

// how fast what touches a model holds it, each by its square - the firmest nearly alone: what is under it (kBroad of
// the smaller one's plan shared at least) by that share; from the side a tenth of it, kLeast always - a bridge's pieces
// end to end alike, kJoint where one of the two leans: their joint closes; a tree's leaves and what leans by kLeaves
// alone, and once that lies the leaves go with it; the ground it reaches by a side: the share of its plan there,
// squared - one that leans as by a joint at least; the water it stands or floats in - a pier comes down to it over some
// pieces; the ground at its middle hardly - for what nothing else holds; itself upright - its end over its place no
// further than the rest asks for, a slope shared among the pieces of a walk; a boat at its limit by its side kQuiet of
// it - for what it alone carries
constexpr float kTouch = 1.0f;
constexpr float kBroad = 0.25f, kBeside = 0.1f, kLeast = 0.01f, kJoint = 0.1f, kLeaves = 1e-3f;
constexpr float kAfloat = 0.003f, kUpright = 0.01f, kOwn = 1e-4f, kQuiet = 1e-3f;
constexpr float kPart = 0.5f;    // so much of its plan within a standing one's: a part of it (a chimney on a house)
constexpr float kHalf = 0.5f;    // shared along so much of the longer one: their slopes that way alike too
constexpr float kSpan = 60.0f;   // one that goes from bank to bank by itself: a bridge at least so long, no ruin's wall
constexpr float kRidge = 2e-3f;  // the ground told by a strip of a foot tells little of its slope across that
constexpr float kLevel = 5e-3f;  // nor does what holds one in the air at a place: that much of it for its being level
constexpr float kStill = 0.01f;  // a change no larger: none
constexpr int kRounds = 12;      // of the solving, each with those past their limits held at them

// what may lean, by its shape as the map turns it: no higher than kLow of its length - a slab, rails - or a deck with
// its rails (kDeckLevel of its plan in level faces), as what is named for going on from piece to piece up a slope (a
// wall's corner is as wide as long); no wider than kThin of its length - a wall, a fence, a rope bridge - along itself
// alone. None higher than kTall of its length: a wall's tower, a lamp with its arms
constexpr float kLow = 0.35f, kThin = 0.5f, kWide = 40.0f;  // as wide as a house: no wall
constexpr float kDeckLow = 0.5f, kDeckHigh = 40.0f, kDeckLevel = 0.7f, kTall = 1.9f;
constexpr float kEnd = 0.6f;     // so far from its middle to its end and further: what touches it there goes on from it
constexpr float kInLine = 0.9f;  // the ways of two that go on from each other: the cosine
constexpr float kStiff = 0.3f;   // these fold by no more than kLean: past that held in line, by half their length
constexpr int kFolds = 4;        // of the solving, each with those that fold further
// one in the air rests along its length: so much of its foot on the ground, the places' squares off their middle there
constexpr float kRests = 0.05f, kAlong = 0.2f;  // a third: all along it alike
const std::string kGoesOn[] = {"\xBA\xAE", "\xB4\xE3", "\xBF\xEF\xC5\xB8\xB8\xAE",                   // 벽, 담, 울타리
                               "\xB3\xAD\xB0\xA3", "\xB7\xB9\xC0\xCF", "\xB0\xE8\xB4\xDC"};  // 난간, 레일, 계단

bool goesOn(const std::string& file) {
    for (size_t i = 0; i < file.size();) {  // at a letter's start alone: cp949, two bytes from 0x81 on
        for (const std::string& word : kGoesOn)
            if (file.compare(i, word.size(), word) == 0) return true;
        i += static_cast<unsigned char>(file[i]) >= 0x81 ? 2 : 1;
    }
    return false;
}

// what a model is: its file's name without its folder and number (no second byte of cp949 is a digit, '_', '-', '.')
std::string_view kindOf(std::string_view file) {
    if (const size_t folder = file.find_last_of('\\'); folder != file.npos) file.remove_prefix(folder + 1);
    file = file.substr(0, file.find_last_of('.'));
    while (!file.empty() && file.back() >= '0' && file.back() <= '9') file.remove_suffix(1);
    while (!file.empty() && (file.back() == '_' || file.back() == '-')) file.remove_suffix(1);
    return file;
}

// how far down a model goes: at its place, at the end of its length over that, at its side over that
using Fall = std::array<double, 3>;

double dot(const Fall& a, const Fall& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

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

// a model as the map places it (up is -y: lo[1] its top, hi[1] its bottom); its length on the plan, by the model's own
// axes; the ways it may lean: none, along that, across it too
struct Box {
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    float at[2] = {0.0f, 0.0f}, way[2] = {1.0f, 0.0f};  // its place; the way of its length, across it -way[1], way[0]
    float half[2] = {0.5f, 0.5f};                       // half its length, half its width
    float all[4] = {1e9f, 1e9f, -1e9f, -1e9f};          // all of it by that: from along, across to along, across
    float foot[4] = {1e9f, 1e9f, -1e9f, -1e9f};         // what of it lies within kFootUp of its bottom
    int leans = 0;
    bool leaves = false, afloat = false;  // a tree's; in the water

    Fall by(float x, float z) const {  // a place by its own measure: its ends 1 off its middle
        const float dx = x - at[0], dz = z - at[1];
        return {1.0, double((dx * way[0] + dz * way[1]) / half[0]), double((dz * way[0] - dx * way[1]) / half[1])};
    }
    Fall slope(float dx, float dz) const {  // how much it falls a unit that way
        return {0.0, double((dx * way[0] + dz * way[1]) / half[0]), double((dz * way[0] - dx * way[1]) / half[1])};
    }
    float middle(int side) const {  // of its length (0), of its width (1), by that measure
        return (all[side] + all[side + 2]) * 0.5f / half[side];
    }
    bool ends(int side, float x, float z) const {  // the place by an end of it (0), by a side of it (1)
        return std::fabs(by(x, z)[size_t(side) + 1] - double(middle(side))) >= double(kEnd);
    }
};

Box boxOf(const rsw::Model& at, const rsm::Model& file) {
    float o[3] = {0, 0, 0}, way[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};  // rsw::placeInMap once an axis
    rsw::placeInMap(at, o);
    for (auto& w : way) {
        rsw::placeInMap(at, w);
        for (int k = 0; k < 3; ++k) w[k] -= o[k];
    }
    Box b;
    b.at[0] = at.pos[0], b.at[1] = at.pos[2];
    for (const int k : {0, 2, 1}) {  // the first of its axes that lies on the plan
        const float plan = std::hypot(way[k][0], way[k][2]);
        if (plan <= std::fabs(way[k][1])) continue;
        b.way[0] = way[k][0] / plan, b.way[1] = way[k][2] / plan;
        break;
    }
    std::vector<std::array<float, 3>> corners;  // of its faces in turn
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
    const auto over = [&](float(&plan)[4], const std::array<float, 3>& p) {
        const float dx = p[0] - b.at[0], dz = p[2] - b.at[1];
        const float along = dx * b.way[0] + dz * b.way[1], across = dz * b.way[0] - dx * b.way[1];
        plan[0] = std::min(plan[0], along), plan[1] = std::min(plan[1], across);
        plan[2] = std::max(plan[2], along), plan[3] = std::max(plan[3], across);
    };
    for (const std::array<float, 3>& c : corners) over(b.all, c);
    if (b.all[3] - b.all[1] > b.all[2] - b.all[0]) {  // the other way is its length
        const float x = b.way[0], a0 = b.all[0], a1 = b.all[2];
        b.way[0] = -b.way[1], b.way[1] = x;
        b.all[0] = b.all[1], b.all[2] = b.all[3], b.all[1] = -a1, b.all[3] = -a0;
    }
    for (const std::array<float, 3>& c : corners)
        if (c[1] >= b.hi[1] - kFootUp) over(b.foot, c);
    const float length = b.all[2] - b.all[0], width = b.all[3] - b.all[1], height = b.hi[1] - b.lo[1];
    b.half[0] = std::max(length * 0.5f, 0.5f), b.half[1] = std::max(width * 0.5f, 0.5f);
    b.leaves = garlands::leafModel(at.file);
    if (b.leaves || height > kTall * length) return b;
    const bool thin = width <= kThin * length;
    bool level = height <= kLow * length || goesOn(at.file);
    if (!level && height <= std::min(kDeckLow * length, kDeckHigh)) {
        float flat = 0.0f;
        for (size_t k = 0; k + 3 <= corners.size(); k += 3) {
            const std::array<float, 3>&p = corners[k], &q = corners[k + 1], &r = corners[k + 2];
            const float u[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, v[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
            const float up = u[2] * v[0] - u[0] * v[2];
            const float side = std::hypot(u[1] * v[2] - u[2] * v[1], u[0] * v[1] - u[1] * v[0]);
            if (side < 0.3f * std::fabs(up)) flat += 0.5f * std::fabs(up);
        }
        level = flat >= kDeckLevel * length * width;
    }
    if (level) b.leans = thin ? 1 : 2;
    if (!level && thin && width < kWide) b.leans = 1;
    return b;
}

// the ground a model reaches: how much of its plan, where, how far down the ring's lies there
struct Contact {
    float share = 0.0f, change = 0.0f;       // the changes' mean
    float along = 0.0f;                      // of the places along its length: the mean of the squares off their middle
    std::vector<std::pair<Fall, float>> at;  // each place by its own measure, the change there
};

// plan: of the model's, by its length; the makers' ground there between top and bottom (up is -y), kOn past them at the
// most - the land alone (dry) or the beds under the water too
Contact contactOf(const nearring::Merged& m, const Place& p, const Box& b, const float (&plan)[4], float top,
                  float bottom, bool dry) {
    const auto samples = [&](float from, float to) {  // half a cell apart: its ends and what lies between
        return std::clamp(int((to - from) / (p.zoom * 0.5f)) + 2, 2, 48);
    };
    const int nx = samples(plan[0], plan[2]), nz = samples(plan[1], plan[3]);
    Contact out;
    for (int j = 0; j < nz; ++j)
        for (int k = 0; k < nx; ++k) {
            const float along = plan[0] + (plan[2] - plan[0]) * float(k) / float(nx - 1);
            const float across = plan[1] + (plan[3] - plan[1]) * float(j) / float(nz - 1);
            const float x = b.at[0] + along * b.way[0] - across * b.way[1];
            const float z = b.at[1] + along * b.way[1] + across * b.way[0];
            Under u;
            if (!underAt(m, p, x, z, u) || u.makers < top - kOn || u.makers > bottom + kOn || (dry && u.wet)) continue;
            out.at.push_back({b.by(x, z), u.change});
        }
    if (out.at.empty()) return out;
    const double many = double(out.at.size());
    double mean = 0.0, squares = 0.0, change = 0.0;
    for (const auto& [row, down] : out.at) mean += row[1], squares += row[1] * row[1], change += down;
    out.share = float(many) / float(nx * nz), out.change = float(change / many);
    out.along = float(squares / many - mean * mean / (many * many));
    return out;
}

// the ground one reaches by a patch, held as a joint: at an end or by a side of it, else on its middle line. So near
// that it tells nothing of the slope across: Mjolnir's bridge rolled by .7 between its bank's corner and its next deck
Contact asJoint(Contact c, const Box& b) {
    for (int side = 0; side < 2; ++side) {
        double off = -double(b.middle(side));
        for (const auto& at : c.at) off += at.first[size_t(side) + 1] / double(c.at.size());
        for (auto& at : c.at)
            if (std::fabs(off) < double(kEnd)) at.first[size_t(side) + 1] -= off;
    }
    return c;
}

// what holds one by itself, a sum of squares: `by` of its fall in balance with `to`
struct Hold {
    double by[3][3] = {}, to[3] = {};

    void add(double weight, const Fall& row, double change) {
        for (size_t a = 0; a < 3; ++a) {
            to[a] += weight * row[a] * change;
            for (size_t c = 0; c < 3; ++c) by[a][c] += weight * row[a] * row[c];
        }
    }
    void add(double weight, const Contact& c) {
        for (const auto& [row, change] : c.at) add(weight / double(c.at.size()), row, double(change));
    }
};

// no steeper than kLean, whichever way it leans
void notTooSteep(Fall& fall, const Box& b) {
    const double steep = std::hypot(fall[1] / double(b.half[0]), fall[2] / double(b.half[1]));
    if (steep > double(kLean)) fall[1] *= double(kLean) / steep, fall[2] *= double(kLean) / steep;
}

// the fall of one that stands on the ground it reaches: the nearest to its change there by the slopes it may have, no
// side of it further over its own than kAir
Fall fallBy(const Contact& c, const Box& b) {
    Hold h;
    h.add(1.0, c);
    const double a = h.by[0][1], s = h.by[0][2], y = h.to[0];  // about the middle of the places
    const double aa = h.by[1][1] - a * a + kRidge, as = h.by[1][2] - a * s, ss = h.by[2][2] - s * s + kRidge;
    const double ay = h.to[1] - a * y, sy = h.to[2] - s * y, whole = aa * ss - as * as;
    Fall out = {0.0, 0.0, 0.0};
    if (b.leans == 1) out[1] = ay / aa;
    if (b.leans == 2) out[1] = (ay * ss - sy * as) / whole, out[2] = (sy * aa - ay * as) / whole;
    notTooSteep(out, b);
    out[0] = y - out[1] * a - out[2] * s;
    double low = 0.0;
    for (const auto& [row, change] : c.at) low = std::max(low, double(change) - dot(out, row) - double(kAir));
    out[0] += low;
    return out;
}

// two whose boxes touch, and where on the plan: from and to, the middle of that
struct Touch {
    uint32_t of[2] = {0, 0};
    float from[2] = {0.0f, 0.0f}, to[2] = {0.0f, 0.0f};

    float middle(int axis) const { return (from[axis] + to[axis]) * 0.5f; }
};

// told: those with a box
std::vector<Touch> touchingOf(const std::vector<Box>& boxes, const std::vector<uint8_t>& told) {
    std::vector<Touch> out;
    std::vector<uint32_t> order;
    for (size_t k = 0; k < boxes.size(); ++k)
        if (told[k]) order.push_back(uint32_t(k));
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return boxes[a].lo[0] < boxes[b].lo[0]; });
    for (size_t a = 0; a < order.size(); ++a) {
        const Box& p = boxes[order[a]];
        for (size_t b = a + 1; b < order.size() && boxes[order[b]].lo[0] <= p.hi[0] + kTouch; ++b) {
            const Box& q = boxes[order[b]];
            if (p.lo[1] > q.hi[1] + kTouch || q.lo[1] > p.hi[1] + kTouch) continue;
            if (p.lo[2] > q.hi[2] + kTouch || q.lo[2] > p.hi[2] + kTouch) continue;
            out.push_back({{order[a], order[b]},
                           {std::max(p.lo[0], q.lo[0]), std::max(p.lo[2], q.lo[2])},
                           {std::min(p.hi[0], q.hi[0]), std::min(p.hi[2], q.hi[2])}});
        }
    }
    return out;
}

// one leans only where it goes on: another of its kind by an end of it, by a side too if it leans that way - one that
// may lean too, or by its name a wall, a fence (between two towers of its name; Hugel's inn is a house, a clock tower
// and a passage between them of one name: that stays level). What is alone stays upright - a gate, a ruin's piece of a
// wall, a trestle between two others: it would look as if it fell
void goingOn(std::vector<Box>& boxes, const std::vector<Touch>& touching, const std::vector<rsw::Model>& models) {
    std::vector<uint8_t> goes(boxes.size(), 0);
    for (const Touch& t : touching) {
        const std::string &one = models[t.of[0]].file, &other = models[t.of[1]].file;
        const int lean = (boxes[t.of[0]].leans != 0) + (boxes[t.of[1]].leans != 0);
        if (lean == 0 || kindOf(one) != kindOf(other) || (lean == 1 && !goesOn(one))) continue;
        for (const uint32_t i : t.of) {
            const float x = t.middle(0), z = t.middle(1);
            if (boxes[i].ends(0, x, z) || (boxes[i].leans == 2 && boxes[i].ends(1, x, z))) goes[i] = 1;
        }
    }
    for (size_t i = 0; i < boxes.size(); ++i)
        if (!goes[i]) boxes[i].leans = 0;
}

// two that touch, their falls alike: at the middle of what they share, or a slope of them - a square of the sum
struct Row {
    uint32_t of[2] = {0, 0};
    double weight = 0.0;
    double leaf = 0.0;  // leaves by one that leans: how fast that holds them, once it lies
    Fall by[2] = {};
    int part = -1;  // which of the two is a part of the other: kPart of its plan within that one's, its foot no deeper
};

// what those that touch hold one another by, one of the two free at least; folds: the slopes of two that go on from
// each other in line, alike - for those that fold too far
struct Rows {
    std::vector<Row> all, folds;
};

Rows rowsOf(const std::vector<Box>& boxes, const std::vector<Touch>& touching, const std::vector<uint8_t>& free) {
    Rows out;
    const auto plan = [](const Box& b) { return (b.hi[0] - b.lo[0] + kTouch) * (b.hi[2] - b.lo[2] + kTouch); };
    for (const Touch& t : touching) {
        if (!free[t.of[0]] && !free[t.of[1]]) continue;
        const Box &p = boxes[t.of[0]], &q = boxes[t.of[1]];
        const float x = t.to[0] - t.from[0] + kTouch, z = t.to[1] - t.from[1] + kTouch;
        const Box &upper = p.hi[1] < q.hi[1] ? p : q, &lower = p.hi[1] < q.hi[1] ? q : p;
        const float shared = std::clamp(x * z / std::min(plan(p), plan(q)), 0.0f, 1.0f);
        // under it: its bottom lower, its top no higher
        const bool under = shared >= kBroad && lower.hi[1] > upper.hi[1] + kTouch &&
                           lower.lo[1] >= upper.lo[1] - kTouch;
        const bool light = (p.leaves && q.leans) || (q.leaves && p.leans);
        const bool joint = (p.leans || q.leans) && !light && !p.afloat && !q.afloat;
        const float held = std::max(joint ? kJoint : kLeast, shared * (under ? 1.0f : kBeside));
        Row row;
        row.of[0] = t.of[0], row.of[1] = t.of[1], row.weight = double(held) * double(held);
        if (light) row.leaf = row.weight, row.weight = double(kLeaves) * double(kLeaves);
        row.by[0] = p.by(t.middle(0), t.middle(1)), row.by[1] = q.by(t.middle(0), t.middle(1));
        const bool first = p.hi[1] != q.hi[1] ? p.hi[1] > q.hi[1] : !free[t.of[0]];  // as deep: that which stands
        const Box &around = first ? p : q, &in = first ? q : p;
        if (!around.leaves && x * z >= kPart * plan(in)) row.part = &in == &q;
        out.all.push_back(row);
        row.part = -1, row.leaf = 0.0;
        for (int k = 0; k < 2; ++k) {
            const float along = t.to[k] - t.from[k];
            const float longer = std::max(p.hi[2 * k] - p.lo[2 * k], q.hi[2 * k] - q.lo[2 * k]);
            if ((!p.leans && !q.leans) || along <= 0.0f || along < kHalf * longer) continue;
            const Box& own = p.leans ? p : q;  // the line they share lies as an edge of it, the nearest to that axis
            const bool lengthwise = std::fabs(own.way[k]) > std::fabs(own.way[1 - k]);
            const float dx = lengthwise ? own.way[0] : -own.way[1], dz = lengthwise ? own.way[1] : own.way[0];
            Row turn = row;  // the mean of what a slope sets apart along it
            turn.weight = row.weight * double(along) * double(along) / 12.0;
            turn.by[0] = p.slope(dx, dz), turn.by[1] = q.slope(dx, dz);
            out.all.push_back(turn);
        }
        if (!p.leans || !q.leans || p.afloat || q.afloat) continue;
        if (std::fabs(p.way[0] * q.way[0] + p.way[1] * q.way[1]) < kInLine) continue;
        if (!p.ends(0, t.middle(0), t.middle(1)) || !q.ends(0, t.middle(0), t.middle(1))) continue;
        if (std::max(p.half[1], q.half[1]) > 2.0f * std::min(p.half[1], q.half[1])) continue;
        const double firm = double(kStiff * std::min(p.half[0], q.half[0]));
        row.weight = firm * firm;
        row.by[0] = p.slope(p.way[0], p.way[1]), row.by[1] = q.slope(p.way[0], p.way[1]);
        out.folds.push_back(row);
    }
    return out;
}

// what does not stand on the ground at its middle: it goes with what holds it, its place between two limits
struct Free {
    Hold hold;
    float least = -1e9f, most = 1e9f;
    bool held = false, moves = false;  // by more than the ground at its middle; that moves it by itself
};

// the free ones a change reaches, by those they touch: those that hold one another together
std::vector<std::vector<uint32_t>> reached(const std::vector<Fall>& fall, const std::vector<uint8_t>& free,
                                           const std::vector<Free>& held, const std::vector<Row>& rows) {
    std::vector<std::vector<uint32_t>> beside(free.size());
    for (const Row& r : rows)
        for (size_t s = 0; s < 2; ++s)
            if (free[r.of[s]]) beside[r.of[s]].push_back(r.of[1 - s]);
    std::vector<std::vector<uint32_t>> out;
    std::vector<uint8_t> in(free.size(), 0);
    const auto moved = [&](uint32_t i) {
        return std::fabs(fall[i][0]) + std::fabs(fall[i][1]) + std::fabs(fall[i][2]) > double(kStill);
    };
    for (uint32_t i = 0; i < free.size(); ++i) {
        if (!free[i] || (beside[i].empty() && !held[i].held)) continue;  // that one: with its middle's ground
        bool moves = !in[i] && (moved(i) || held[i].moves);
        for (const uint32_t to : beside[i]) moves = moves || (!in[i] && moved(to));
        if (!moves) continue;
        std::vector<uint32_t> all = {i};
        in[i] = 1;
        for (size_t at = 0; at < all.size(); ++at)
            for (const uint32_t to : beside[all[at]])
                if (free[to] && !in[to]) in[to] = 1, all.push_back(to);
        out.push_back(std::move(all));
    }
    return out;
}

// the free ones where all that holds them is in balance (a sum of squares the least), those that hold one another at a
// time: conjugate gradients, each one's own three together - a deck held by its pillar ten thousand times as fast as by
// the next deck does not settle by sweeps. Those past a limit at it, and again; a boat that may go no higher then holds
// next to nothing by its side - no pier is pulled down to the water by it
class Settling {
public:
    Settling(std::vector<Fall>& fall, const std::vector<uint8_t>& free, const std::vector<Free>& held,
             const std::vector<Box>& boxes, const std::vector<Row>& rows)
        : fall_(fall), held_(held), at_(fall.size()), least_(fall.size()), most_(fall.size()), own_(fall.size()),
          left_(fall.size()), step_(fall.size()), way_(fall.size()), by_(fall.size()) {
        for (Limits& l : at_) l = {kNever, kNever, kNever};
        std::vector<size_t> group(fall.size(), kNone);
        for (std::vector<uint32_t>& all : reached(fall, free, held, rows)) {
            for (const uint32_t i : all) {
                const Box& b = boxes[i];
                group[i] = groups_.size();
                for (size_t k = 0; k < size_t(b.leans) + 1; ++k) at_[i][k] = kFree;
                most_[i] = {double(held[i].most), double(kLean * b.half[0]), double(kLean * b.half[1])};
                least_[i] = {double(held[i].least), -most_[i][1], -most_[i][2]};
            }
            groups_.push_back({std::move(all), {}});
        }
        for (const Row& r : rows) {
            const size_t g = std::min(group[r.of[0]], group[r.of[1]]);  // two free ones: of the same
            if (g != kNone) groups_[g].rows.push_back(&r);
        }
    }

    void run() {
        for (const Group& g : groups_) {
            for (int round = 0; round < kRounds; ++round) {
                solve(g);
                if (!limit(g)) break;
            }
            for (const uint32_t i : g.all)
                for (size_t k = 0; k < 3; ++k) fall_[i][k] = std::clamp(fall_[i][k], least_[i][k], most_[i][k]);
        }
    }

private:
    enum : uint8_t { kFree, kMost, kLeastAt, kNever };
    static constexpr size_t kNone = size_t(-1);
    using Limits = std::array<uint8_t, 3>;
    struct Group {
        std::vector<uint32_t> all;
        std::vector<const Row*> rows;
    };

    // how fast the two hold each other for now
    double firm(const Row& r) const {
        const bool limit = at_[r.of[0]][0] == kLeastAt || at_[r.of[1]][0] == kLeastAt;
        return limit && r.weight < double(kBroad * kBroad) ? double(kQuiet) * r.weight : r.weight;
    }

    // what pulls each of them, where they are now; all: by those a boat at its limit holds as fast as the others
    void force(const Group& g, std::vector<Fall>& out, bool all) const {
        for (const uint32_t i : g.all) {
            const Hold& h = held_[i].hold;
            for (size_t k = 0; k < 3; ++k)
                out[i][k] = h.to[k] - h.by[k][0] * fall_[i][0] - h.by[k][1] * fall_[i][1] - h.by[k][2] * fall_[i][2];
        }
        for (const Row* r : g.rows) {
            const double apart = dot(r->by[0], fall_[r->of[0]]) - dot(r->by[1], fall_[r->of[1]]);
            const double off = (all ? r->weight : firm(*r)) * apart;
            for (size_t k = 0; k < 3; ++k) out[r->of[0]][k] -= off * r->by[0][k], out[r->of[1]][k] += off * r->by[1][k];
        }
    }

    // each one's own part of what holds it turned back (those at a limit left out)
    void turn(const Group& g) {
        for (const uint32_t i : g.all) own_[i] = held_[i].hold;
        for (const Row* r : g.rows)
            for (size_t s = 0; s < 2; ++s) own_[r->of[s]].add(firm(*r), r->by[s], 0.0);
        for (const uint32_t i : g.all) {
            double(&a)[3][3] = own_[i].by;
            for (size_t k = 0; k < 3; ++k) {
                if (at_[i][k] == kFree) continue;
                for (size_t c = 0; c < 3; ++c) a[k][c] = a[c][k] = 0.0;
                a[k][k] = 1.0;
            }
            const double c00 = a[1][1] * a[2][2] - a[1][2] * a[2][1], c01 = a[1][2] * a[2][0] - a[1][0] * a[2][2];
            const double c02 = a[1][0] * a[2][1] - a[1][1] * a[2][0];
            const double whole = a[0][0] * c00 + a[0][1] * c01 + a[0][2] * c02;
            const double b11 = a[0][0] * a[2][2] - a[0][2] * a[2][0], b12 = a[0][1] * a[2][0] - a[0][0] * a[2][1];
            const double b22 = a[0][0] * a[1][1] - a[0][1] * a[1][0];
            const double by = whole > 0.0 ? 1.0 / whole : 0.0;
            a[0][0] = c00 * by, a[0][1] = a[1][0] = c01 * by, a[0][2] = a[2][0] = c02 * by;
            a[1][1] = b11 * by, a[1][2] = a[2][1] = b12 * by, a[2][2] = b22 * by;
        }
    }

    // nothing moves those at a limit
    void rest(const Group& g, std::vector<Fall>& v) const {
        for (const uint32_t i : g.all)
            for (size_t k = 0; k < 3; ++k)
                if (at_[i][k] != kFree) v[i][k] = 0.0;
    }

    // each one's next step by what is left to it; how much there is of both
    double next(const Group& g) {
        double sum = 0.0;
        for (const uint32_t i : g.all) {
            const auto& a = own_[i].by;
            const Fall& r = left_[i];
            for (size_t k = 0; k < 3; ++k) step_[i][k] = a[k][0] * r[0] + a[k][1] * r[1] + a[k][2] * r[2];
            sum += dot(r, step_[i]);
        }
        return sum;
    }

    void solve(const Group& g) {
        turn(g), force(g, left_, false), rest(g, left_);
        double much = next(g);
        for (const uint32_t i : g.all) way_[i] = step_[i];  // of the others: none
        for (size_t step = 0; step < 12 * g.all.size() + 50; ++step) {
            double off = 0.0, sum = 0.0;
            for (const uint32_t i : g.all)
                for (const double v : step_[i]) off = std::max(off, std::fabs(v));
            if (off < 1e-6) break;
            for (const uint32_t i : g.all) {
                const auto& a = held_[i].hold.by;
                const Fall& w = way_[i];
                for (size_t k = 0; k < 3; ++k) by_[i][k] = a[k][0] * w[0] + a[k][1] * w[1] + a[k][2] * w[2];
            }
            for (const Row* r : g.rows) {
                const double apart = firm(*r) * (dot(r->by[0], way_[r->of[0]]) - dot(r->by[1], way_[r->of[1]]));
                for (size_t k = 0; k < 3; ++k)
                    by_[r->of[0]][k] += apart * r->by[0][k], by_[r->of[1]][k] -= apart * r->by[1][k];
            }
            rest(g, by_);
            for (const uint32_t i : g.all) sum += dot(way_[i], by_[i]);
            if (sum <= 0.0) break;
            const double go = much / sum;
            for (const uint32_t i : g.all)
                for (size_t k = 0; k < 3; ++k) fall_[i][k] += go * way_[i][k], left_[i][k] -= go * by_[i][k];
            const double then = next(g), more = then / much;
            for (const uint32_t i : g.all)
                for (size_t k = 0; k < 3; ++k) way_[i][k] = step_[i][k] + more * way_[i][k];
            much = then;
        }
    }

    // past a limit: at it; pulled back from it: free again. True: some were
    bool limit(const Group& g) {
        bool more = false;
        force(g, left_, true);
        for (const uint32_t i : g.all)
            for (size_t k = 0; k < 3; ++k) {
                uint8_t& at = at_[i][k];
                double& x = fall_[i][k];
                const double pull = left_[i][k];
                if (at == kNever) continue;
                if (at != kFree) {
                    if (at == kMost ? pull < -1e-9 : pull > 1e-9) at = kFree, more = true;
                } else if (x > most_[i][k] + 1e-3) {
                    at = kMost, x = most_[i][k], more = true;
                } else if (x < least_[i][k] - 1e-3) {
                    at = kLeastAt, x = least_[i][k], more = true;
                }
            }
        return more;
    }

    std::vector<Fall>& fall_;
    const std::vector<Free>& held_;
    std::vector<Group> groups_;
    std::vector<Limits> at_;
    std::vector<Fall> least_, most_;
    std::vector<Hold> own_;
    std::vector<Fall> left_, step_, way_, by_;
};

// leaves by one that leans, now that it lies: they go with it - with one another too - and hold nothing of it
void leavesAfter(std::vector<Fall>& fall, const std::vector<uint8_t>& free, const std::vector<Free>& held,
                 const std::vector<Box>& boxes, const std::vector<Row>& rows) {
    std::vector<uint8_t> soft(free.size(), 0);
    bool more = false;
    for (const Row& r : rows)
        for (const uint32_t i : r.of)
            if (r.leaf > 0.0 && free[i] && boxes[i].leaves) soft[i] = 1, more = true;
    if (!more) return;
    while (more) {
        more = false;
        for (const Row& r : rows)
            for (size_t s = 0; s < 2; ++s) {
                const uint32_t to = r.of[1 - s];
                if (soft[r.of[s]] && !soft[to] && free[to] && boxes[to].leaves) soft[to] = 1, more = true;
            }
    }
    std::vector<Row> theirs;
    for (const Row& r : rows) {
        if (!soft[r.of[0]] && !soft[r.of[1]]) continue;
        theirs.push_back(r);
        if (r.leaf > 0.0) theirs.back().weight = r.leaf;
    }
    Settling(fall, soft, held, boxes, theirs).run();
}

}  // namespace

std::vector<Change> changesOf(const nearring::Merged& m, const Place& p, const std::vector<rsw::Model>& models,
                              const std::vector<const rsm::Model*>& files, const std::vector<float>& given) {
    const size_t n = models.size();
    std::vector<Change> out(n);
    if (!p.makers || p.makers->size() != size_t(p.width) * size_t(p.height) || p.zoom <= 0.0f || files.size() != n)
        return out;
    std::vector<Box> boxes(n);
    std::vector<Under> middles(n);
    std::vector<Fall> fall(n, Fall{0.0, 0.0, 0.0});
    std::vector<uint8_t> told(n, 0), free(n, 0);
    std::vector<Free> held(n);
    const auto set = [&](size_t i) { return i < given.size() && std::isfinite(given[i]); };
    for (size_t i = 0; i < n; ++i) {
        if (!files[i] || files[i]->faces.empty()) continue;
        if (!set(i) && !underAt(m, p, models[i].pos[0], models[i].pos[2], middles[i])) continue;
        boxes[i] = boxOf(models[i], *files[i]), told[i] = 1;
    }
    const std::vector<Touch> touching = touchingOf(boxes, told);
    goingOn(boxes, touching, models);
    // hung there: by the ground at its middle (or the water) so fast, by what it reaches, upright
    const auto hang = [&](size_t i, float own, const Contact& c) {
        const double ground = std::pow(double(c.share), 4.0), joint = double(kJoint) * double(kJoint);
        Free& f = held[i];
        free[i] = 1, f.held = c.share > 0.0f || own != kOwn;
        f.hold.add(double(own) * double(own), {1.0, 0.0, 0.0}, fall[i][0]);
        if (c.share > 0.0f && boxes[i].leans && ground < joint) f.hold.add(joint, asJoint(c, boxes[i]));
        else if (c.share > 0.0f) f.hold.add(ground, c);
        const double level = double(kUpright) * double(kUpright) + double(kLevel) * f.hold.by[0][0];
        for (size_t k = 1; k < 3; ++k) f.hold.by[k][k] += level;
        for (const auto& s : c.at) f.moves = f.moves || std::fabs(s.second) * c.share > kStill;
    };
    for (size_t i = 0; i < n; ++i) {
        if (!told[i]) continue;
        if (set(i)) {
            fall[i][0] = double(given[i]);
            continue;
        }
        const Under& at = middles[i];
        Box& b = boxes[i];
        if (at.wet && b.lo[1] < at.water) {  // it comes out of the water
            const float over = at.water - b.hi[1];
            const Contact c = contactOf(m, p, b, b.all, b.lo[1], b.hi[1], true);
            fall[i][0] = double(at.waterChange);
            if (over > 0.0f) {  // over it: not into it, no nearer than kOn but as near as it was
                held[i].most = at.waterChange + std::max(over - kOn, 0.0f);
            } else {  // in it: its foot no higher than the water; upright, but one from bank to bank
                held[i].least = at.waterChange + over;
                bool ends[2] = {false, false};
                for (const auto& s : c.at) ends[0] |= s.first[1] < -0.5, ends[1] |= s.first[1] > 0.5;
                b.leans = ends[0] && ends[1] && b.half[1] <= kThin * b.half[0] && b.half[0] >= kSpan * 0.5f;
                b.afloat = true;
            }
            hang(i, over > 0.0f ? kOwn : kAfloat, c);
            continue;
        }
        fall[i][0] = double(at.change);
        const float over = at.makers - b.hi[1];  // its bottom over the ground at its middle
        if (over > kOn) {                        // not into the ground: no nearer to it than what stands on it
            const Contact c = contactOf(m, p, b, b.foot, b.hi[1], b.hi[1], false);
            held[i].most = at.change + over - kOn;
            if (c.share >= kRests && c.along >= kAlong)  // but down with what it rests on along its length
                held[i].most = std::max(held[i].most, c.change);
            hang(i, kOwn, c);
            continue;
        }
        const bool dug = over < -kOn;
        if (!dug && !b.leans) continue;  // it stands there
        Contact c = contactOf(m, p, b, b.foot, b.hi[1], b.hi[1], false);
        if (c.at.empty() && b.leans) c = contactOf(m, p, b, b.all, b.lo[1], b.hi[1], false);  // dug in all over
        if (c.at.empty()) continue;
        fall[i] = fallBy(c, b);
        if (dug) fall[i][0] = std::min(fall[i][0], double(at.change));  // no lower than with the ground at its middle
    }
    Rows rows = rowsOf(boxes, touching, free);
    for (const Row& r : rows.all) {
        if (r.by[0][0] == 0.0) continue;  // a slope
        for (size_t s = 0; s < 2; ++s)    // what floats holds nothing level
            for (size_t k = 1; k < 3 && !boxes[r.of[1 - s]].afloat; ++k)
                held[r.of[s]].hold.by[k][k] += double(kLevel) * r.weight;
        // a part of one that stands goes with it, into the ground too
        if (r.part < 0 || !free[r.of[r.part]] || free[r.of[1 - r.part]]) continue;
        float& most = held[r.of[r.part]].most;
        most = std::max(most, float(dot(r.by[1 - r.part], fall[r.of[1 - r.part]])));
    }
    for (int round = 0; round < kFolds; ++round) {
        Settling(fall, free, held, boxes, rows.all).run();
        const auto far = std::partition(rows.folds.begin(), rows.folds.end(), [&](const Row& r) {
            return std::fabs(dot(r.by[0], fall[r.of[0]]) - dot(r.by[1], fall[r.of[1]])) <= double(kLean);
        });
        if (far == rows.folds.end()) break;
        rows.all.insert(rows.all.end(), far, rows.folds.end());
        rows.folds.erase(far, rows.folds.end());
    }
    leavesAfter(fall, free, held, boxes, rows.all);
    for (size_t i = 0; i < n; ++i) {
        if (!told[i]) continue;
        notTooSteep(fall[i], boxes[i]);
        out[i].down = float(fall[i][0]);
        out[i].lean[0] = float(dot(fall[i], boxes[i].slope(1.0f, 0.0f)));
        out[i].lean[1] = float(dot(fall[i], boxes[i].slope(0.0f, 1.0f)));
    }
    return out;
}

}  // namespace uagfx::ringstands
