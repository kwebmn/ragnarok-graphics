#include "core/ring_light.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <unordered_map>
#include <utility>

namespace uagfx::ringlight {
namespace {

// a cell's light: the brightness, the coloured light's three, the brightness where ours' painted shadows are taken out
constexpr int kChannels = 5, kPlain = 4;
struct Light {
    uint8_t v[kChannels][64];
};

enum Kind : uint8_t { kNothing, kOurs, kTheirs, kBorrowed };  // no top; the game's; a neighbour's; lit by another's

constexpr uint32_t kOursBy = 8;

constexpr int kSideX[4] = {-1, 1, 0, 0}, kSideY[4] = {0, 0, -1, 1};  // a cell's sides: west, east, south, north
constexpr int kEndA[4] = {0, 1, 0, 2}, kEndB[4] = {2, 3, 1, 3};      // the corners each runs between

// a lightmap's texel by its row along a side of its cell and how far in from it: 0 the outer (the next cell's first)
int texelOf(int side, int row, int in) {
    if (side == 0) return row * 8 + in;
    if (side == 1) return row * 8 + 7 - in;
    return side == 2 ? in * 8 + row : (7 - in) * 8 + row;
}

float placeOf(int texel) { return (float(texel) - 0.5f) / 6.0f; }  // along the cell, 0-1 (terrain::lightmapUv)

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

uint8_t level(float v) { return uint8_t(std::clamp(v + 0.5f, 0.0f, 255.0f)); }

// a side of a cell the light is given along: what its drawn texels there are to have (rows 1-6)
struct Edge {
    int x = 0, y = 0, side = 0;
    float want[6][kChannels] = {};
};

using Over = std::function<bool(int x, int y)>;  // the cells taken

// the light at the grid's points round the edges, carried over the cells: `want` what it is eased to, `change` that
// less what is there - an edge's own at its ends, elsewhere the ends' within the reach weighed by their nearness
struct Field {
    std::vector<int32_t> slot;   // a point's place in the lists below, -1 out of the reach
    std::vector<int32_t> point;
    std::vector<float> distance;      // to the nearest edge's end over the cells (1 along, 1.414 across)
    std::vector<float> want, change;  // kChannels a point
};

class Ring {
public:
    Ring(nearring::Merged& m, int lit, const Land& land)
        : m_(m), g_(m.g), land_(land), w_(m.g.width), h_(m.g.height), lit_(lit) {
        const size_t n = w_ > 0 && h_ > 0 ? size_t(w_) * size_t(h_) : 0;
        if (!n || g_.cells.size() < n || m.owner.size() < n) return;
        kind_.assign(n, kNothing);
        for (size_t i = 0; i < n; ++i) {
            const int32_t top = g_.cells[i].top;
            if (top < 0 || size_t(top) >= g_.surfaces.size() ||
                g_.surfaces[size_t(top)].lightmap >= g_.lightmaps.size())
                continue;
            const bool lent = i < m.lent.size() && m.lent[i];
            if (!lent && m.owner[i] == -2) continue;
            kind_[i] = lent ? kBorrowed : m.owner[i] == -1 ? kOurs : kTheirs;
            any_ = any_ || kind_[i] != kOurs;
            pieces_ = std::max(pieces_, int(m.owner[i]) + 1);
        }
        work_.assign(any_ ? n : 0, -1);
    }

    Eased run(int reach) {
        if (!any_ || reach <= 0) return {};
        const Over ring = [this](int x, int y) { return kindAt(x, y) >= kTheirs; };
        betweenNeighbours(reach);
        lend();
        ease(edgesTo(ring, kNothing), reach, ring);  // the ring's outer edge to the land's light past it
        ease(edgesTo(ring, kOurs), reach, ring);
        rims();
        Eased e = write();
        e.ours = oursRims();
        return e;
    }

private:
    size_t cell(int x, int y) const { return size_t(y) * size_t(w_) + size_t(x); }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w_ && y < h_; }
    Kind kindAt(int x, int y) const { return inside(x, y) ? Kind(kind_[cell(x, y)]) : kNothing; }

    // a lightmap's as the card has it: ours' lit where the painted shadows are taken out (sun_shadows::sunlessRows)
    float mapped(uint32_t lightmap, int channel, int texel) const {
        const gnd::Lightmap& l = g_.lightmaps[lightmap];
        if (channel > 0 && channel < kPlain) return float(l.rgb[texel * 3 + channel - 1]);
        const int b = l.brightness[texel];
        return float(channel == kPlain && int64_t(lightmap) <= int64_t(m_.meanLight) ? std::max(b, lit_) : b);
    }
    float before(size_t c, int channel, int texel) const {
        return mapped(g_.surfaces[size_t(g_.cells[c].top)].lightmap, channel, texel);
    }
    float lightAt(size_t c, int channel, int texel) const {
        return work_[c] >= 0 ? float(lights_[size_t(work_[c])].v[channel][texel]) : before(c, channel, texel);
    }
    Light& own(size_t c) {  // the cell's light in work, its lightmap's at first
        if (work_[c] < 0) {
            Light l;
            for (int ch = 0; ch < kChannels; ++ch)
                for (int k = 0; k < 64; ++k) l.v[ch][k] = uint8_t(before(c, ch, k));
            work_[c] = int32_t(lights_.size());
            lights_.push_back(l);
        }
        return lights_[size_t(work_[c])];
    }

    // the land's past the ring at a corner of a cell of it: the ground's beside it, its beds' the mean of ours'
    float landAt(int x, int y, int corner, int channel) const {
        const bool colour = channel % kPlain != 0;
        if (!colour && land_.field && land_.field->any() && !wet(cell(x, y), corner)) {
            const landlight::Look look = land_.field->at(float(x + (corner & 1) - m_.ox),
                                                         float(y + (corner >> 1) - m_.oy));
            const float painted = look.light * 255.0f;
            return channel == kPlain ? painted + std::max(float(lit_) - painted, 0.0f) * look.ours : painted;
        }
        if (m_.meanLight < 0 || size_t(m_.meanLight) >= g_.lightmaps.size()) return colour ? 0.0f : 255.0f;
        return mapped(uint32_t(m_.meanLight), channel, 0);
    }
    bool wet(size_t c, int corner) const {  // a cell's corner under its water
        const float h = g_.cells[c].h[corner];
        if (m_.owner[c] == -1 && h > land_.level) return true;  // up is -y; NaN: none
        return land_.surface && c * 4 + 4 <= land_.surface->size() && h > (*land_.surface)[c * 4 + size_t(corner)];
    }

    // the empty cells with a way out of the grid over such: past the ring, not a hole in a map
    void findOutside() {
        if (!outside_.empty()) return;
        outside_.assign(kind_.size(), 0);
        std::vector<int32_t> todo;
        const auto take = [&](int x, int y) {
            if (!inside(x, y) || kind_[cell(x, y)] != kNothing || outside_[cell(x, y)]) return;
            outside_[cell(x, y)] = 1;
            todo.push_back(int32_t(cell(x, y)));
        };
        for (int x = 0; x < w_; ++x) take(x, 0), take(x, h_ - 1);
        for (int y = 0; y < h_; ++y) take(0, y), take(w_ - 1, y);
        while (!todo.empty()) {
            const int x = todo.back() % w_, y = todo.back() / w_;
            todo.pop_back();
            for (int side = 0; side < 4; ++side) take(x + kSideX[side], y + kSideY[side]);
        }
    }
    bool pastRing(int x, int y) const { return !inside(x, y) || outside_[cell(x, y)]; }

    // the sides of the cells `over` takes by a cell of `kind`, the light to have along them its drawn texels there; by
    // nothing: the land's past the ring
    std::vector<Edge> edgesTo(const Over& over, Kind kind) {
        findOutside();
        std::vector<Edge> out;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                if (!over(x, y)) continue;
                for (int side = 0; side < 4; ++side) {
                    const int nx = x + kSideX[side], ny = y + kSideY[side];
                    if (kindAt(nx, ny) != kind || (kind == kNothing && !pastRing(nx, ny))) continue;
                    Edge e;
                    e.x = x, e.y = y, e.side = side;
                    for (int ch = 0; ch < kChannels; ++ch) {
                        const float a = kind == kNothing ? landAt(x, y, kEndA[side], ch) : 0.0f;
                        const float b = kind == kNothing ? landAt(x, y, kEndB[side], ch) : 0.0f;
                        for (int r = 0; r < 6; ++r)
                            e.want[r][ch] = kind == kNothing ? a + (b - a) * placeOf(r + 1)
                                                             : lightAt(cell(nx, ny), ch, texelOf(side ^ 1, r + 1, 1));
                    }
                    out.push_back(e);
                }
            }
        return out;
    }

    Field carried(const std::vector<Edge>& edges, int reach, const Over& over) const {
        Field f;
        const int pw = w_ + 1, ph = h_ + 1;
        f.slot.assign(size_t(pw) * size_t(ph), -1);
        std::vector<int> count;
        const auto placeAt = [&](int x, int y) {
            int32_t& s = f.slot[size_t(y) * size_t(pw) + size_t(x)];
            if (s < 0) {
                s = int32_t(f.point.size());
                f.point.push_back(int32_t(y * pw + x));
                f.distance.push_back(0.0f);
                f.want.resize(f.want.size() + kChannels, 0.0f);
                f.change.resize(f.change.size() + kChannels, 0.0f);
            }
            return size_t(s);
        };
        for (const Edge& e : edges)
            for (int end = 0; end < 2; ++end) {  // an end's: the mean of the three drawn texels by it
                const int corner = end ? kEndB[e.side] : kEndA[e.side];
                const size_t s = placeAt(e.x + (corner & 1), e.y + (corner >> 1));
                if (count.size() <= s) count.resize(s + 1, 0);
                ++count[s];
                for (int ch = 0; ch < kChannels; ++ch)
                    for (int r = end ? 3 : 0; r < (end ? 6 : 3); ++r) {
                        const float has = lightAt(cell(e.x, e.y), ch, texelOf(e.side, r + 1, 1));
                        f.want[s * kChannels + size_t(ch)] += e.want[r][ch] / 3.0f;
                        f.change[s * kChannels + size_t(ch)] += (e.want[r][ch] - has) / 3.0f;
                    }
            }
        const size_t given = f.point.size();
        for (size_t s = 0; s < given; ++s)
            for (size_t ch = 0; ch < size_t(kChannels); ++ch) {
                f.want[s * kChannels + ch] /= float(count[s]);
                f.change[s * kChannels + ch] /= float(count[s]);
            }
        // the way from them over the cells, the nearest point next
        using Way = std::pair<float, int32_t>;
        std::priority_queue<Way, std::vector<Way>, std::greater<Way>> open;
        for (size_t s = 0; s < given; ++s) open.push({0.0f, int32_t(s)});
        while (!open.empty()) {
            const auto [d, s] = open.top();
            open.pop();
            if (d > f.distance[size_t(s)]) continue;
            const int x = f.point[size_t(s)] % pw, y = f.point[size_t(s)] / pw;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if ((!dx && !dy) || nx < 0 || ny < 0 || nx >= pw || ny >= ph) continue;
                    const int cx = std::min(x, nx), cy = std::min(y, ny);  // across a cell, or between two
                    const bool way = dx && dy ? over(cx, cy)
                                     : dx     ? over(cx, cy) || over(cx, cy - 1)
                                              : over(cx, cy) || over(cx - 1, cy);
                    const float to = d + (dx && dy ? 1.41421356f : 1.0f);
                    if (!way || !(to < float(reach))) continue;
                    const int32_t had = f.slot[size_t(ny) * size_t(pw) + size_t(nx)];
                    if (had >= 0 && !(to < f.distance[size_t(had)])) continue;
                    const size_t at = placeAt(nx, ny);
                    f.distance[at] = to;
                    open.push({to, int32_t(at)});
                }
        }
        // theirs weighed by their nearness (core/seam_carry's), found by squares of half the reach
        const int B = std::max(reach / 2, 1), span = (reach + B - 1) / B, bw = pw / B + 1, bh = ph / B + 1;
        std::vector<std::vector<int32_t>> bucket(size_t(bw) * size_t(bh));
        for (size_t s = 0; s < given; ++s)
            bucket[size_t(f.point[s] / pw / B) * size_t(bw) + size_t(f.point[s] % pw / B)].push_back(int32_t(s));
        const float reach2 = float(reach) * float(reach);
        for (size_t s = given; s < f.point.size(); ++s) {
            const int x = f.point[s] % pw, y = f.point[s] / pw;
            float weights = 0.0f, nearest = std::numeric_limits<float>::infinity();
            size_t by = 0;
            float want[kChannels] = {}, change[kChannels] = {};
            for (int qy = std::max(y / B - span, 0); qy <= std::min(y / B + span, bh - 1); ++qy)
                for (int qx = std::max(x / B - span, 0); qx <= std::min(x / B + span, bw - 1); ++qx)
                    for (const int32_t o : bucket[size_t(qy) * size_t(bw) + size_t(qx)]) {
                        const float dx = float(f.point[size_t(o)] % pw - x), dy = float(f.point[size_t(o)] / pw - y);
                        const float q = dx * dx + dy * dy;
                        if (q < nearest) nearest = q, by = size_t(o);
                        if (!(q < reach2)) continue;
                        const float fade = 1.0f - q / reach2, weight = fade * fade / (q + 0.5f);
                        weights += weight;
                        for (int ch = 0; ch < kChannels; ++ch) {
                            want[ch] += weight * f.want[size_t(o) * kChannels + size_t(ch)];
                            change[ch] += weight * f.change[size_t(o) * kChannels + size_t(ch)];
                        }
                    }
            for (size_t ch = 0; ch < size_t(kChannels); ++ch) {
                f.want[s * kChannels + ch] = weights > 0.0f ? want[ch] / weights : f.want[by * kChannels + ch];
                f.change[s * kChannels + ch] = weights > 0.0f ? change[ch] / weights : f.change[by * kChannels + ch];
            }
        }
        return f;
    }

    // a cell's corners' places in a field, -1 none; whether it has any
    bool cornersOf(const Field& f, int x, int y, int32_t out[4]) const {
        bool any = false;
        for (int k = 0; k < 4; ++k) {
            out[k] = f.slot[size_t(y + (k >> 1)) * size_t(w_ + 1) + size_t(x + (k & 1))];
            any = any || out[k] >= 0;
        }
        return any;
    }

    // a cell's drawn texels between its corners' light
    static void between(const float corner[4][kChannels], float out[kChannels][64]) {
        for (int ty = 1; ty < 7; ++ty)
            for (int tx = 1; tx < 7; ++tx) {
                const float u = placeOf(tx), v = placeOf(ty);
                for (int ch = 0; ch < kChannels; ++ch)
                    out[ch][ty * 8 + tx] = (corner[0][ch] * (1 - u) + corner[1][ch] * u) * (1 - v) +
                                           (corner[2][ch] * (1 - u) + corner[3][ch] * u) * v;
            }
    }
    // and by an edge of it texel by texel what `rim` has there over that, none of it at the cell's other side
    template <typename Rim>
    static void along(const float corner[4][kChannels], const Edge& e, float part, const Rim& rim,
                      float out[kChannels][64]) {
        for (int r = 0; r < 6; ++r)
            for (int ch = 0; ch < kChannels; ++ch) {
                const float at = placeOf(r + 1);
                const float line = corner[kEndA[e.side]][ch] * (1 - at) + corner[kEndB[e.side]][ch] * at;
                const float over = part * (rim(e, r, ch) - line);
                for (int in = 1; in < 7; ++in) out[ch][texelOf(e.side, r + 1, in)] += over * (1 - placeOf(in));
            }
    }

    // the cells `over` takes eased to the edges' light, whole along them, none `reach` off; the edges by their cells'
    // order. Never past that light: a shadow of theirs off the seam no darker for a dark one of ours by it
    void ease(const std::vector<Edge>& edges, int reach, const Over& over) {
        if (edges.empty()) return;
        const Field f = carried(edges, reach, over);
        size_t next = 0;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const size_t from = next;
                while (next < edges.size() && edges[next].y == y && edges[next].x == x) ++next;
                int32_t at[4];
                if (!cornersOf(f, x, y, at) || !over(x, y)) continue;
                float change[4][kChannels] = {}, want[4][kChannels] = {}, mean[kChannels] = {}, most = 0.0f;
                int reached = 0;
                for (int k = 0; k < 4; ++k) {
                    if (at[k] < 0) continue;
                    ++reached;
                    const size_t s = size_t(at[k]);
                    const float share = 1.0f - smooth(f.distance[s] / float(reach));
                    for (int ch = 0; ch < kChannels; ++ch) {
                        change[k][ch] = f.change[s * kChannels + size_t(ch)] * share;
                        want[k][ch] = f.want[s * kChannels + size_t(ch)];
                        mean[ch] += want[k][ch];
                        most = std::max(most, std::fabs(change[k][ch]));
                    }
                }
                for (int k = 0; k < 4; ++k)
                    if (at[k] < 0)
                        for (int ch = 0; ch < kChannels; ++ch) want[k][ch] = mean[ch] / float(reached);
                const size_t c = cell(x, y);
                const auto change1 = [&](const Edge& e, int r, int ch) {
                    return e.want[r][ch] - lightAt(c, ch, texelOf(e.side, r + 1, 1));
                };
                for (size_t k = from; k < next; ++k)
                    for (int r = 0; r < 6; ++r)
                        for (int ch = 0; ch < kChannels; ++ch)
                            most = std::max(most, std::fabs(change1(edges[k], r, ch)));
                if (most < 0.75f) continue;  // nothing to see
                float by[kChannels][64], to[kChannels][64];
                between(change, by), between(want, to);
                for (size_t k = from; k < next; ++k) {
                    along(change, edges[k], 1.0f, change1, by);
                    along(want, edges[k], 1.0f, [](const Edge& e, int r, int ch) { return e.want[r][ch]; }, to);
                }
                Light& l = own(c);
                for (int ch = 0; ch < kChannels; ++ch)
                    for (int ty = 1; ty < 7; ++ty)
                        for (int tx = 1; tx < 7; ++tx) {
                            const int k = ty * 8 + tx;
                            const float has = float(l.v[ch][k]), room = to[ch][k] - has;
                            l.v[ch][k] = level(has + (by[ch][k] > 0.0f ? std::clamp(room, 0.0f, by[ch][k])
                                                                       : std::clamp(room, by[ch][k], 0.0f)));
                        }
            }
    }

    // two neighbours along their seam, each to the middle of the two
    void betweenNeighbours(int reach) {
        std::vector<std::vector<Edge>> edges(size_t(std::max(pieces_, 0)));
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                if (kindAt(x, y) != kTheirs) continue;
                const int p = m_.owner[cell(x, y)];
                for (int side = 0; side < 4; ++side) {
                    const int nx = x + kSideX[side], ny = y + kSideY[side];
                    if (kindAt(nx, ny) != kTheirs || m_.owner[cell(nx, ny)] == p) continue;
                    Edge e;
                    e.x = x, e.y = y, e.side = side;
                    for (int r = 0; r < 6; ++r)
                        for (int ch = 0; ch < kChannels; ++ch)
                            e.want[r][ch] = 0.5f * (lightAt(cell(x, y), ch, texelOf(side, r + 1, 1)) +
                                                    lightAt(cell(nx, ny), ch, texelOf(side ^ 1, r + 1, 1)));
                    edges[size_t(p)].push_back(e);
                }
            }
        for (size_t p = 0; p < edges.size(); ++p)
            ease(edges[p], reach,
                 [this, p](int x, int y) { return kindAt(x, y) == kTheirs && m_.owner[cell(x, y)] == int(p); });
    }

    // the healed and filled cells' light from the edges round them: a neighbour's alone within a third of kLent of it,
    // less of it farther in; the rest ours' and the land's
    void lend() {
        const Over lent = [this](int x, int y) { return kindAt(x, y) == kBorrowed; };
        const std::vector<Edge> theirs = edgesTo(lent, kTheirs), past = edgesTo(lent, kNothing);
        std::vector<Edge> rest = edgesTo(lent, kOurs);
        rest.insert(rest.end(), past.begin(), past.end());
        if (theirs.empty() && rest.empty()) return;
        std::stable_sort(rest.begin(), rest.end(),
                         [](const Edge& a, const Edge& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
        const Field one = carried(theirs, kLent, lent), two = carried(rest, kLent, lent);
        const float third = float(kLent) / 3.0f;
        const auto want = [](const Edge& e, int r, int ch) { return e.want[r][ch]; };
        size_t nextOne = 0, nextTwo = 0;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const size_t fromOne = nextOne, fromTwo = nextTwo;
                while (nextOne < theirs.size() && theirs[nextOne].y == y && theirs[nextOne].x == x) ++nextOne;
                while (nextTwo < rest.size() && rest[nextTwo].y == y && rest[nextTwo].x == x) ++nextTwo;
                if (!lent(x, y)) continue;
                int32_t a[4], b[4];
                cornersOf(one, x, y, a), cornersOf(two, x, y, b);
                float light[4][kChannels], share[4] = {};
                for (int k = 0; k < 4; ++k) {
                    const float near =
                        a[k] < 0 ? 0.0f : 1.0f - smooth((one.distance[size_t(a[k])] - third) / (2.0f * third));
                    const float other =
                        b[k] < 0 ? 0.0f : (1.0f - near) * (1.0f - smooth(two.distance[size_t(b[k])] / float(kLent)));
                    const bool any = near + other > 1e-4f;
                    if (any) share[k] = near / (near + other);
                    for (int ch = 0; ch < kChannels; ++ch) {
                        const float of = a[k] < 0 ? 0.0f : one.want[size_t(a[k]) * kChannels + size_t(ch)];
                        const float by = b[k] < 0 ? 0.0f : two.want[size_t(b[k]) * kChannels + size_t(ch)];
                        light[k][ch] = any ? share[k] * of + (1.0f - share[k]) * by : landAt(x, y, k, ch);
                    }
                }
                float out[kChannels][64];
                between(light, out);
                for (size_t k = fromOne; k < nextOne; ++k) along(light, theirs[k], 1.0f, want, out);
                for (size_t k = fromTwo; k < nextTwo; ++k) {  // as much of it as the corners there have
                    const int side = rest[k].side;
                    along(light, rest[k], 1.0f - 0.5f * (share[kEndA[side]] + share[kEndB[side]]), want, out);
                }
                Light& l = own(cell(x, y));
                for (int ch = 0; ch < kChannels; ++ch)
                    for (int ty = 1; ty < 7; ++ty)
                        for (int tx = 1; tx < 7; ++tx) l.v[ch][ty * 8 + tx] = level(out[ch][ty * 8 + tx]);
            }
    }

    // the outer texels: the next cells' first ones, as the makers have them within a map - at its edge they left them
    // black, a thin dark line along each seam; by nothing the cell's own
    void rims() {
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const Kind kind = kindAt(x, y);
                if (kind < kTheirs) continue;
                const size_t c = cell(x, y);
                bool take = work_[c] >= 0;
                for (int side = 0; side < 4 && !take; ++side) {
                    const int nx = x + kSideX[side], ny = y + kSideY[side];
                    const Kind by = kindAt(nx, ny);
                    take = by == kNothing ? pastRing(nx, ny)
                                          : by != kind || m_.owner[cell(nx, ny)] != m_.owner[c] ||
                                                work_[cell(nx, ny)] >= 0;
                }
                if (!take) continue;
                uint8_t outer[kChannels][28];
                int at[28], n = 0, most = 0;
                for (int ty = 0; ty < 8; ++ty)
                    for (int tx = 0; tx < 8; ++tx) {
                        if (tx > 0 && tx < 7 && ty > 0 && ty < 7) continue;
                        const int dx = tx == 0 ? -1 : tx == 7 ? 1 : 0, dy = ty == 0 ? -1 : ty == 7 ? 1 : 0;
                        const bool by = kindAt(x + dx, y + dy) != kNothing;
                        const size_t of = by ? cell(x + dx, y + dy) : c;
                        const int from = by ? (ty - 6 * dy) * 8 + tx - 6 * dx
                                            : std::clamp(ty, 1, 6) * 8 + std::clamp(tx, 1, 6);
                        for (int ch = 0; ch < kChannels; ++ch) {
                            outer[ch][n] = uint8_t(lightAt(of, ch, from));
                            most = std::max(most, std::abs(int(outer[ch][n]) - int(lightAt(c, ch, ty * 8 + tx))));
                        }
                        at[n++] = ty * 8 + tx;
                    }
                if (most <= 1) continue;
                Light& l = own(c);
                for (int ch = 0; ch < kChannels; ++ch)
                    for (int k = 0; k < n; ++k) l.v[ch][at[k]] = outer[ch][k];
            }
    }

    // the cells whose light is another now: a surface of their own each, a lightmap for those lit alike
    Eased write() {
        Eased e;
        std::unordered_multimap<uint64_t, std::pair<size_t, uint32_t>> made;  // by its hash: its light, its number
        for (size_t c = 0; c < work_.size(); ++c) {
            if (work_[c] < 0) continue;
            const size_t mine = size_t(work_[c]);
            const Light& l = lights_[mine];
            int off = 0, apart = 0;
            uint64_t hash = 14695981039346656037ull;
            for (int ch = 0; ch < kChannels; ++ch)
                for (int k = 0; k < 64; ++k) {
                    off = std::max(off, std::abs(int(l.v[ch][k]) - int(before(c, ch, k))));
                    hash = (hash ^ l.v[ch][k]) * 1099511628211ull;
                }
            if (off <= 1) continue;  // as it was
            uint32_t number = uint32_t(g_.lightmaps.size());
            const auto [first, last] = made.equal_range(hash);
            for (auto it = first; it != last && number == g_.lightmaps.size(); ++it)
                if (!std::memcmp(&lights_[it->second.first], &l, sizeof l)) number = it->second.second;
            if (number == g_.lightmaps.size()) {
                made.emplace(hash, std::make_pair(mine, number));
                gnd::Lightmap to;
                std::array<uint8_t, 64> plain;
                for (int k = 0; k < 64; ++k) {
                    to.brightness[k] = l.v[0][k];
                    for (int ch = 1; ch < kPlain; ++ch) to.rgb[k * 3 + ch - 1] = l.v[ch][k];
                    plain[size_t(k)] = l.v[kPlain][k];
                    apart = std::max(apart, std::abs(int(plain[size_t(k)]) - int(to.brightness[k])));
                }
                g_.lightmaps.push_back(to);
                if (lit_ >= 0 && apart > 1) e.at.push_back(number), e.sunless.push_back(plain);
                ++e.lightmaps;
            }
            gnd::Surface s = g_.surfaces[size_t(g_.cells[c].top)];
            s.lightmap = number;
            g_.cells[c].top = int32_t(g_.surfaces.size());
            g_.surfaces.push_back(s);
            ++e.cells;
            e.lent += kind_[c] == kBorrowed ? 1 : 0;
        }
        return e;
    }

    // ours' lightmaps on the sides their cells end by the ring - all of them but one in kOursBy (the light's edge half
    // a texel off in that one, unseen): the outer texels, the makers' black at their map's edge - a dark line half a
    // texel wide just inside it -, as the drawn ones beside them. The lightmaps changed
    size_t oursRims() {
        const size_t n = size_t(std::max(m_.meanLight, 0));
        std::vector<std::array<uint32_t, 4>> by(n), within(n);  // its cells with the ring's on that side, with ours'
        std::vector<uint8_t> keep(n, 0);
        const auto numberOf = [&](int32_t surface) {
            const bool any = surface >= 0 && size_t(surface) < g_.surfaces.size();
            return any ? size_t(g_.surfaces[size_t(surface)].lightmap) : n;
        };
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const gnd::Cell& c = g_.cells[cell(x, y)];
                for (const int32_t wall : {c.front, c.right})
                    if (numberOf(wall) < n) keep[numberOf(wall)] = 1;
                const size_t l = numberOf(c.top);
                if (l >= n) continue;
                if (kindAt(x, y) != kOurs) keep[l] = 1;  // a healed one's: its outer texels right already
                for (int side = 0; side < 4; ++side) {
                    const Kind next = kindAt(x + kSideX[side], y + kSideY[side]);
                    if (next == kOurs) ++within[l][size_t(side)];
                    if (next >= kTheirs) ++by[l][size_t(side)];
                }
            }
        size_t changed = 0;
        for (size_t l = 0; l < n; ++l) {
            int most = 0;
            for (size_t side = 0; side < 4; ++side) {
                if (keep[l] || !by[l][side] || by[l][side] < within[l][side] * kOursBy) continue;
                gnd::Lightmap& to = g_.lightmaps[l];
                for (int row = 0; row < 8; ++row) {
                    const int out = texelOf(int(side), row, 0), in = texelOf(int(side), row, 1);
                    most = std::max(most, std::abs(int(to.brightness[in]) - int(to.brightness[out])));
                    to.brightness[out] = to.brightness[in];
                    for (int ch = 0; ch < 3; ++ch) to.rgb[out * 3 + ch] = to.rgb[in * 3 + ch];
                }
            }
            changed += most > 1 ? 1 : 0;
        }
        return changed;
    }

    nearring::Merged& m_;
    gnd::Ground& g_;
    const Land& land_;
    int w_, h_, lit_, pieces_ = 0;
    bool any_ = false;
    std::vector<uint8_t> kind_, outside_;
    std::vector<int32_t> work_;  // a cell's place in lights_, -1 as its lightmap has it
    std::vector<Light> lights_;
};

}  // namespace

Eased ease(nearring::Merged& m, int lit, int cells, const Land& land) { return Ring(m, lit, land).run(cells); }

size_t mendEnds(gnd::Ground& g, const std::vector<uint8_t>& filler) {
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return 0;
    const auto ground = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return false;
        const size_t c = size_t(y) * size_t(w) + size_t(x);
        return g.cells[c].top >= 0 && size_t(g.cells[c].top) < g.surfaces.size() && (c >= filler.size() || !filler[c]);
    };
    const auto mend = [](gnd::Lightmap& l, int side) {  // whether that is any change
        bool any = false;
        for (int row = 0; row < 8; ++row) {
            const int out = texelOf(side, row, 0), in = texelOf(side, row, 1);
            any = any || l.brightness[out] != l.brightness[in] || std::memcmp(l.rgb + out * 3, l.rgb + in * 3, 3);
            l.brightness[out] = l.brightness[in];
            std::memcpy(l.rgb + out * 3, l.rgb + in * 3, 3);
        }
        return any;
    };
    std::vector<uint8_t> uses(g.surfaces.size(), 0);  // of a surface, two at the most
    for (const gnd::Cell& c : g.cells)
        for (const int32_t s : {c.top, c.front, c.right})
            if (s >= 0 && size_t(s) < uses.size() && uses[size_t(s)] < 2) ++uses[size_t(s)];
    std::map<std::pair<uint32_t, int>, uint32_t> made;  // a lightmap of the file's with those sides mended: its number
    size_t cells = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!ground(x, y)) continue;
            int32_t& top = g.cells[size_t(y) * size_t(w) + size_t(x)].top;
            const uint32_t was = g.surfaces[size_t(top)].lightmap;
            if (was >= g.lightmaps.size()) continue;
            gnd::Lightmap l = g.lightmaps[was];
            int ends = 0;
            for (int side = 0; side < 4; ++side)
                if (!ground(x + kSideX[side], y + kSideY[side]) && mend(l, side)) ends |= 1 << side;
            if (!ends) continue;
            const auto [it, fresh] = made.emplace(std::make_pair(was, ends), uint32_t(g.lightmaps.size()));
            if (fresh) g.lightmaps.push_back(l);
            if (uses[size_t(top)] > 1) {  // another's too
                const gnd::Surface own = g.surfaces[size_t(top)];
                top = int32_t(g.surfaces.size());
                g.surfaces.push_back(own);
            }
            g.surfaces[size_t(top)].lightmap = it->second;
            ++cells;
        }
    return cells;
}

}  // namespace uagfx::ringlight
