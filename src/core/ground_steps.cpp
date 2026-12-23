#include "core/ground_steps.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

#include "core/own_models.hpp"

namespace uagfx::groundsteps {
namespace {

// A cell's sides: the two corners on it (gnd::Surface's order), the south or the west one first, and those across
enum : int { kWest, kEast, kSouth, kNorth };
struct Side {
    int dx, dy, edge[2], inner[2];
};
constexpr Side kSides[4] = {{-1, 0, {0, 2}, {1, 3}},
                            {1, 0, {1, 3}, {0, 2}},
                            {0, -1, {0, 1}, {2, 3}},
                            {0, 1, {2, 3}, {0, 1}}};
constexpr int kAcross[4] = {kEast, kWest, kNorth, kSouth};
constexpr float kAll = -1e6f;  // a height over all grounds: a face from its wall's top on

// A step with no wall: cell (x, y)'s right side or its far one; own: that cell the higher
struct Edge {
    int x = 0, y = 0;
    bool right = false, own = false;
    bool crossed = false;             // each cell higher at one end
    bool alone = false;               // so, or a hairline: not one of a row, never set back
    float high[2] = {}, low[2] = {};  // the two grounds at its ends, the south or the west one first
    float back = 0.0f;                // how far under the high ground its wall stands
    // what is wanted of it, by the looks that would go through and meet nothing: the wall, the low ground on to its
    // foot, the niche's sides at its ends
    bool wall = true, floor = true, sides[2] = {true, true};
    // the higher cell or the lower one, and which of that cell's sides it is
    int cellX(bool higher) const { return x + (right && higher != own ? 1 : 0); }
    int cellY(bool higher) const { return y + (!right && higher != own ? 1 : 0); }
    int sideOf(bool higher) const {
        return right ? (higher == own ? kEast : kWest) : (higher == own ? kNorth : kSouth);
    }
    int leftEnd() const { return right == own ? 0 : 1; }  // to one looking at the wall from the low ground
    float tallest() const { return std::max(low[0] - high[0], low[1] - high[1]); }
    float top() const { return std::min(high[0], high[1]); }
    float foot() const { return std::max(low[0], low[1]); }
};

// A wall's picture as one sees it from the low ground - [upper, lower][left, right] -: its places in the texture and
// in the lightmaps' atlas
struct Piece {
    int texture = -1;
    float uv[2][2][2] = {}, lm[2][2][2] = {};
};
Piece turned(const Piece& p) {  // left for right
    Piece out = p;
    for (int r = 0; r < 2; ++r)
        for (int c = 0; c < 2; ++c) {
            std::copy(p.uv[r][1 - c], p.uv[r][1 - c] + 2, out.uv[r][c]);
            std::copy(p.lm[r][1 - c], p.lm[r][1 - c] + 2, out.lm[r][c]);
        }
    return out;
}
void between(const float* a, const float* b, float t, float* out) {
    for (int k = 0; k < 2; ++k) out[k] = a[k] + (b[k] - a[k]) * t;
}

struct Part {
    std::vector<terrain::Vertex> vertices;
    std::vector<uint32_t> indices;
};
void quad(Part& p, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {  // a b / c d
    for (const uint32_t v : {a, b, c, b, d, c}) p.indices.push_back(v);
}

class Builder {
public:
    Builder(const gnd::Ground& g, const terrain::Atlas& atlas, const terrain::Sun& sun, const Options& o)
        : g_(g), atlas_(atlas), sun_(sun), o_(o), half_{0.5f * float(g.width), 0.5f * float(g.height)} {}

    terrain::Mesh make(Told& told) {
        find(told);
        if (edges_.empty()) return {};
        standBehind();
        for (const Edge& e : edges_) {
            ++(e.floor ? told.steps : told.filled);
            told.behind += e.floor && e.back > 0.0f ? 1u : 0u;
        }
        std::vector<uint8_t> taken(edges_.size(), 0);
        for (size_t i = 0; i < edges_.size(); ++i) {
            if (taken[i]) continue;
            // its run: the edges side by side facing one way, down from one high ground
            size_t from = i;
            for (int32_t k = nextOf(from, 0, true); k >= 0; k = nextOf(from, 0, true)) from = size_t(k);
            std::vector<size_t> run;
            for (int32_t k = int32_t(from); k >= 0; k = nextOf(size_t(k), 1, true)) {
                run.push_back(size_t(k));
                taken[size_t(k)] = 1;
            }
            dress(run, told);
        }
        return mesh();
    }

private:
    const gnd::Ground& g_;
    const terrain::Atlas& atlas_;
    const terrain::Sun& sun_;
    const Options& o_;
    const float half_[2];
    std::vector<Edge> edges_;
    std::vector<int32_t> at_;  // 2 a cell: its right and its far side's edge, -1 none
    std::vector<uint32_t> visited_;
    uint32_t visit_ = 0;
    std::map<std::pair<int, int>, std::map<int, Part>> parts_;  // by chunk (its row first), by texture

    bool in(int x, int y) const { return x >= 0 && y >= 0 && x < g_.width && y < g_.height; }
    size_t index(int x, int y) const { return size_t(y) * size_t(g_.width) + size_t(x); }
    const gnd::Cell& cell(int x, int y) const { return g_.cells[index(x, y)]; }
    const gnd::Surface* drawn(int32_t s) const {  // a surface the 3D view draws
        if (s < 0 || size_t(s) >= g_.surfaces.size()) return nullptr;
        const gnd::Surface& f = g_.surfaces[size_t(s)];
        if (f.texture < 0) return nullptr;
        const size_t t = size_t(f.texture);
        return o_.leftOut && t < o_.leftOut->size() && (*o_.leftOut)[t] ? nullptr : &f;
    }
    bool clearAt(const gnd::Surface& f, float fu, float fv) const {
        const float u = (f.u[0] * (1 - fu) + f.u[1] * fu) * (1 - fv) + (f.u[2] * (1 - fu) + f.u[3] * fu) * fv;
        const float v = (f.v[0] * (1 - fu) + f.v[1] * fu) * (1 - fv) + (f.v[2] * (1 - fu) + f.v[3] * fu) * fv;
        return o_.clear(f.texture, u, v);
    }
    // a top is there by one of its sides: its picture not see-through along it (an island's rim)
    bool thereBy(const gnd::Surface& f, int side) const {
        if (!o_.clear) return true;
        int clear = 0;
        for (const float along : {0.2f, 0.5f, 0.8f}) {
            const float by = side == kEast || side == kNorth ? 0.92f : 0.08f;
            clear += clearAt(f, side < kSouth ? by : along, side < kSouth ? along : by) ? 1 : 0;
        }
        return clear < 2;
    }

    void find(Told& told) {
        if (g_.width <= 0 || g_.height <= 0 || g_.cells.size() < size_t(g_.width) * size_t(g_.height)) return;
        for (int y = 0; y < g_.height; ++y)
            for (int x = 0; x < g_.width; ++x)
                for (const bool right : {true, false}) {
                    const int nx = x + (right ? 1 : 0), ny = y + (right ? 0 : 1), side = right ? kEast : kNorth;
                    if (!in(nx, ny)) continue;
                    const gnd::Cell &c = cell(x, y), &n = cell(nx, ny);
                    if ((right ? c.right : c.front) >= 0) continue;  // the makers' own
                    float h[2][2];
                    for (int end = 0; end < 2; ++end) {
                        h[0][end] = c.h[kSides[side].edge[end]];
                        h[1][end] = n.h[kSides[kAcross[side]].edge[end]];
                    }
                    const float step = std::max(std::fabs(h[0][0] - h[1][0]), std::fabs(h[0][1] - h[1][1]));
                    if (step <= std::min(o_.least, kLeast)) continue;
                    const gnd::Surface *a = drawn(c.top), *b = drawn(n.top);
                    if (!a || !b) continue;
                    if (!thereBy(*a, side) || !thereBy(*b, kAcross[side])) {
                        ++told.rims;
                        continue;
                    }
                    Edge e;
                    e.x = x, e.y = y, e.right = right;
                    e.own = h[0][0] + h[0][1] < h[1][0] + h[1][1];  // up along -y
                    e.crossed = (h[0][0] - h[1][0]) * (h[0][1] - h[1][1]) < 0.0f;
                    e.alone = e.crossed || step <= kLeast;
                    for (int end = 0; end < 2; ++end)
                        e.high[end] = h[e.own ? 0 : 1][end], e.low[end] = h[e.own ? 1 : 0][end];
                    if (at_.empty()) at_.assign(g_.cells.size() * 2, -1);
                    if (step > kLeast) at_[index(x, y) * 2 + (right ? 0 : 1)] = int32_t(edges_.size());
                    edges_.push_back(e);
                }
    }

    // a point of an edge's line (0 its south or west end, 1 its other), `deep` under the high ground
    void place(const Edge& e, float along, float deep, float height, float* out) const {
        const float in = e.own ? -deep : deep;
        out[0] = (float(e.x) + (e.right ? 1.0f : along) - half_[0]) * g_.zoom + (e.right ? in : 0.0f);
        out[1] = height;
        out[2] = (float(e.y) + (e.right ? along : 1.0f) - half_[1]) * g_.zoom + (e.right ? 0.0f : in);
    }
    static float heightIn(const gnd::Cell& c, const Side& s, int end, float in) {  // a cell's along one of its sides
        return c.h[s.edge[end]] + (c.h[s.inner[end]] - c.h[s.edge[end]]) * in;
    }
    // where a wall set back so far begins at an end: a hair under the high ground over it - no line of it shows there
    float topOf(const Edge& e, int end, float deep) const {
        const float h = heightIn(cell(e.cellX(true), e.cellY(true)), kSides[e.sideOf(true)], end, deep / g_.zoom);
        return std::min(deep > 0.0f ? h + 0.02f : h, e.low[end]);
    }
    // the way between: a cell's ground is two triangles, folded from its corner 1 to its corner 2 - where the fold
    // crosses the wall's line (0-1 along the edge) and the height it begins at there. A straight line from end to end
    // left a slit under the ground 7.6 high (gef_fild04 124,16) or stood out of it (glast_01 368,336: 6.3)
    float foldOf(const Edge& e, float deep, float& top) const {
        const gnd::Cell& c = cell(e.cellX(true), e.cellY(true));
        const int side = e.sideOf(true);
        const float at = side == kEast || side == kNorth ? deep / g_.zoom : 1.0f - deep / g_.zoom;
        const float h = c.h[1] + (c.h[2] - c.h[1]) * (e.right ? at : 1.0f - at);
        top = std::min(h + 0.02f, e.low[0] + (e.low[1] - e.low[0]) * at);
        return at;
    }

    // A model's face by the openings
    struct Face {
        const terrain::Vertex* v[3];
        float out[3];  // to where one sees it from, when from one side alone
        int texture;
        bool both;
    };
    std::vector<Face> faces_;
    using List = std::vector<uint32_t>;
    using Over = std::array<const List*, 3>;  // those over the high cell and the two beside it along the edge

    // What stands in the openings: how far back their walls go, and which are wanted at all
    void standBehind() {
        if (!o_.models || o_.models->batches.empty()) return;
        // the faces over the high cells and the next ones along the edges: where the looks go
        std::vector<int32_t> list(g_.cells.size(), -1);
        std::vector<List> lists(1);  // the first: past the map's edge, none
        const auto beside = [this](const Edge& e, int by) {
            const int x = e.cellX(true) + (e.right ? 0 : by), y = e.cellY(true) + (e.right ? by : 0);
            return in(x, y) ? int64_t(index(x, y)) : -1;
        };
        for (const Edge& e : edges_)
            for (int by = -1; by <= 1 && !e.alone; ++by)
                if (const int64_t c = beside(e, by); c >= 0 && list[size_t(c)] < 0)
                    list[size_t(c)] = int32_t(lists.size()), lists.emplace_back();
        gather(list, lists);
        if (faces_.empty()) return;
        const auto over = [&](const Edge& e) {
            Over out;
            for (int by = -1; by <= 1; ++by) {
                const int64_t c = beside(e, by);
                out[size_t(by + 1)] = &lists[c < 0 ? 0 : size_t(list[size_t(c)])];
            }
            return out;
        };
        for (Edge& e : edges_) {
            if (e.alone) continue;
            const Over faces = over(e);
            e.back = behind(e, faces);
            e.back = std::min({offFaces(e, faces), overLow(e), mostOf(e)});
            if (e.back < 0.02f) e.back = 0.0f;
            else choose(e, faces);
        }
    }
    void gather(const std::vector<int32_t>& list, std::vector<List>& lists) {
        const terrain::Mesh& m = *o_.models;
        const auto cellOf = [this](float world, int axis, int most) {
            return std::clamp(int(std::floor(world / g_.zoom + half_[axis])), -1, most);
        };
        for (const terrain::Batch& b : m.batches)
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                Face f;
                float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
                for (uint32_t k = 0; k < 3; ++k) {
                    f.v[k] = &m.vertices[size_t(b.firstVertex) + m.indices[i + k]];
                    for (int a = 0; a < 2; ++a)
                        lo[a] = std::min(lo[a], f.v[k]->pos[a * 2]), hi[a] = std::max(hi[a], f.v[k]->pos[a * 2]);
                }
                const int x0 = std::max(cellOf(lo[0] - kClear, 0, g_.width), 0);
                const int y0 = std::max(cellOf(lo[1] - kClear, 1, g_.height), 0);
                const int x1 = std::min(cellOf(hi[0] + kClear, 0, g_.width), g_.width - 1);
                const int y1 = std::min(cellOf(hi[1] + kClear, 1, g_.height), g_.height - 1);
                bool taken = false;
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x) {
                        const int32_t l = list[index(x, y)];
                        if (l < 0) continue;
                        if (!taken) {
                            const size_t n = i / 3;
                            const uint8_t side = o_.sides && n < o_.sides->size() ? (*o_.sides)[n] : uint8_t(0);
                            const float turn = side == own_models::kFrontMirrored ? -1.0f : 1.0f;
                            const float *p = f.v[0]->pos, *q = f.v[1]->pos, *r = f.v[2]->pos;
                            const float a[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]};
                            const float c[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
                            f.out[0] = (a[1] * c[2] - a[2] * c[1]) * turn;
                            f.out[1] = (a[2] * c[0] - a[0] * c[2]) * turn;
                            f.out[2] = (a[0] * c[1] - a[1] * c[0]) * turn;
                            f.texture = b.texture, f.both = side == own_models::kBothSides;
                            faces_.push_back(f);
                            taken = true;
                        }
                        lists[size_t(l)].push_back(uint32_t(faces_.size() - 1));
                    }
            }
    }

    // The looks at an opening from one side of it: from the part `from`-`to` of the edge, every 1.25 units at the
    // most, and every 2.5 down it, all one way - so many units along the edge and down for each one in
    struct Looks {
        float along = 0.0f, down = 0.0f;
        float from = 0.0f, to = 1.0f;
    };
    static constexpr int kWide = 8, kRowsMost = 40;
    static int rowsOf(const Edge& e) { return std::clamp(int((e.foot() - e.top()) / 2.5f), 2, kRowsMost); }
    // how deep behind the edge's plane each meets the first face; 1e30 none
    std::vector<float> cast(const Edge& e, const Looks& l, const Over& over) const {
        const float top = e.top(), foot = e.foot();
        const int rows = rowsOf(e);
        std::vector<float> first(size_t(kWide) * size_t(rows), 1e30f);
        const float in = e.own ? -1.0f : 1.0f;
        const float dir[3] = {e.right ? in : l.along, l.down, e.right ? l.along : in};
        // the looks whose places lie in a triangle's reach (0-1) one of the two ways
        const auto least = [](float v, int n) {
            return std::max(int(std::ceil(std::max(v, 0.0f) * float(n) - 0.5f)), 0);
        };
        const auto most = [](float v, int n) { return int(std::floor(std::min(v, 1.0f) * float(n) - 0.5f)); };
        for (const List* list : over)
            for (const uint32_t at : *list) {
                const Face& f = faces_[at];
                if (!f.both && f.out[0] * dir[0] + f.out[1] * dir[1] + f.out[2] * dir[2] >= 0.0f) continue;
                float p[3][3];  // the look's place along that part (0-1) and down it (0-1), how deep it meets it
                for (size_t k = 0; k < 3; ++k) {
                    const float* w = f.v[k]->pos;
                    const float gx = w[0] / g_.zoom + half_[0], gy = w[2] / g_.zoom + half_[1];
                    p[k][2] = (e.right ? gx - float(e.x + 1) : gy - float(e.y + 1)) * in * g_.zoom;
                    p[k][0] = (e.right ? gy - float(e.y) : gx - float(e.x)) - l.along * p[k][2] / g_.zoom;
                    p[k][0] = (p[k][0] - l.from) / (l.to - l.from);
                    p[k][1] = (w[1] - l.down * p[k][2] - top) / (foot - top);
                }
                const float d =
                    (p[1][1] - p[2][1]) * (p[0][0] - p[2][0]) + (p[2][0] - p[1][0]) * (p[0][1] - p[2][1]);
                if (std::fabs(d) < 1e-9f) continue;  // seen edge-on
                const int n1 = most(std::max({p[0][0], p[1][0], p[2][0]}), kWide);
                const int j1 = most(std::max({p[0][1], p[1][1], p[2][1]}), rows);
                for (int j = least(std::min({p[0][1], p[1][1], p[2][1]}), rows); j <= j1; ++j)
                    for (int n = least(std::min({p[0][0], p[1][0], p[2][0]}), kWide); n <= n1; ++n) {
                        const float u = (float(n) + 0.5f) / float(kWide) - p[2][0];
                        const float v = (float(j) + 0.5f) / float(rows) - p[2][1];
                        const float a = ((p[1][1] - p[2][1]) * u + (p[2][0] - p[1][0]) * v) / d;
                        const float b = ((p[2][1] - p[0][1]) * u + (p[0][0] - p[2][0]) * v) / d, c = 1.0f - a - b;
                        if (a < -1e-4f || b < -1e-4f || c < -1e-4f) continue;
                        const float deep = a * p[0][2] + b * p[1][2] + c * p[2][2];
                        float& best = first[size_t(j) * size_t(kWide) + size_t(n)];
                        if (deep < -kClear || deep >= best) continue;
                        const float *q = f.v[0]->uv, *r = f.v[1]->uv, *t = f.v[2]->uv;
                        if (o_.modelClear && o_.modelClear(f.texture, a * q[0] + b * r[0] + c * t[0],
                                                           a * q[1] + b * r[1] + c * t[1]))
                            continue;
                        best = deep;
                    }
            }
        return first;
    }
    // each look that begins in the opening: visit(where along the edge, how high, how deep it meets a face)
    template <class Visit>
    void eachLook(const Edge& e, const Looks& l, const Over& over, const Visit& visit) const {
        const std::vector<float> first = cast(e, l, over);
        const float top = e.top(), foot = e.foot();
        const int rows = rowsOf(e);
        for (int j = 0; j < rows; ++j)
            for (int n = 0; n < kWide; ++n) {
                const float at = l.from + (l.to - l.from) * (float(n) + 0.5f) / float(kWide);
                const float y = top + (foot - top) * (float(j) + 0.5f) / float(rows);
                if (y > e.high[0] + (e.high[1] - e.high[0]) * at && y < e.low[0] + (e.low[1] - e.low[0]) * at)
                    visit(at, y, first[size_t(j) * size_t(kWide) + size_t(n)]);
            }
    }
    // so far back at the most: a ridge one cell wide, open on its other side too, to its middle - the faces past it
    // are that side's (cmd_fild09's fort 116,156: hidden by the wall put up behind it for the west side)
    float mostOf(const Edge& e) const {
        const bool ridge = stepDown(e.cellX(true), e.cellY(true), kAcross[e.sideOf(true)]) >= 0;
        return (ridge ? 0.5f : 1.0f) * g_.zoom - 0.05f;
    }
    // kClear behind the deepest face the looks straight in meet, were it one look's alone (the edge of veins' door
    // 236,182); 0 none
    float behind(const Edge& e, const Over& over) const {
        const float reach = mostOf(e) - kClear;
        float back = 0.0f;
        eachLook(e, Looks(), over, [&](float, float, float deep) {
            if (deep <= reach) back = std::max(back, deep + kClear);
        });
        return back;
    }
    // which of its parts the looks come to that meet no face on their way: 0 the wall, 1 the floor, 2-3 the sides
    void choose(Edge& e, const Over& over) const {
        const float back = e.back, reach = mostOf(e) - kClear;
        size_t come[4] = {}, past[4] = {};
        const auto count = [&](int part, float deep) { ++come[part], past[part] += deep > reach ? 1u : 0u; };
        for (const Looks& l :
             {Looks(), Looks{-1.0f, 0.0f}, Looks{1.0f, 0.0f}, Looks{0.0f, 0.8f}, Looks{0.0f, -0.6f}})
            eachLook(e, l, over, [&](float at, float y, float deep) {
                const float high = e.high[0] + (e.high[1] - e.high[0]) * at;
                const float low = e.low[0] + (e.low[1] - e.low[0]) * at;
                const float aside = at + l.along * back / g_.zoom, under = y + l.down * back;
                if (aside > 0.0f && aside < 1.0f && under > high) count(under < low ? 0 : 1, deep);
            });
        for (int end = 0; end < 2; ++end) {  // those that go out by an end before the wall
            const float part = back / g_.zoom;
            const Looks l{end ? 1.0f : -1.0f, 0.0f, end ? 1.0f - part : 0.0f, end ? 1.0f : part};
            eachLook(e, l, over, [&](float, float, float deep) { count(2 + end, deep); });
        }
        const auto open = [&](int part) { return float(past[part]) > kFew * float(come[part]); };
        e.wall = open(0), e.sides[0] = open(2), e.sides[1] = open(3);
        e.floor = e.wall || e.sides[0] || e.sides[1] || open(1);  // what stands there stands on it
    }
    // as far back or further, kClear off every face along the wall - one the game hides from there too: past the
    // sight the driver draws those
    float offFaces(const Edge& e, const Over& over) const {
        float back = e.back;
        const int across = e.right ? 0 : 2, along = 2 - across;
        const float in = e.own ? -1.0f : 1.0f;
        const float plane = (float((e.right ? e.x : e.y) + 1) - half_[across / 2]) * g_.zoom;
        const float first = (float(e.right ? e.y : e.x) - half_[along / 2]) * g_.zoom;
        for (int n = 0; n < 8; ++n) {  // behind that one the next
            float by = -1e30f;
            for (const List* list : over)
                for (const uint32_t at : *list) {
                    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
                    for (const terrain::Vertex* v : faces_[at].v) {
                        const float p[3] = {(v->pos[across] - plane) * in, v->pos[along] - first, v->pos[1]};
                        for (int k = 0; k < 3; ++k) lo[k] = std::min(lo[k], p[k]), hi[k] = std::max(hi[k], p[k]);
                    }
                    if (lo[0] > back - 0.9f * kClear && hi[0] < back + 0.9f * kClear && hi[1] > 0.0f &&
                        lo[1] < g_.zoom && hi[2] > e.top() && lo[2] < e.foot())
                        by = std::max(by, hi[0]);
                }
            if (by < back - kClear) break;
            back = by + kClear;
        }
        return back;
    }
    // how far under the high ground that lies over the low one's height - no floor laid out over a cell falling away
    // behind its edge (veins 348,272: 4 up in the air): along its sides and along its fold
    float overLow(const Edge& e) const {
        const gnd::Cell& c = cell(e.cellX(true), e.cellY(true));
        const Side& s = kSides[e.sideOf(true)];
        float most = 1.0f;
        const auto along = [&most](float edge, float inner) {  // over the low ground (up along -y) at both its ends
            if (inner > 0.0f) most = std::min(most, edge / (edge - inner));
        };
        const float edge[2] = {e.high[0] - e.low[0], e.high[1] - e.low[1]};
        const float inner[2] = {c.h[s.inner[0]] - e.low[0], c.h[s.inner[1]] - e.low[1]};
        const int fold = s.edge[0] == 1 || s.edge[0] == 2 ? 0 : 1;  // the end it starts at
        along(edge[0], inner[0]), along(edge[1], inner[1]), along(edge[fold], inner[1 - fold]);
        return most * g_.zoom;
    }

    int32_t stepDown(int x, int y, int side) const {  // the step with no wall down from a cell on its side; -1 none
        const int hx = x - (side == kWest ? 1 : 0), hy = y - (side == kSouth ? 1 : 0);
        if (!in(hx, hy)) return -1;
        const int32_t k = at_[index(hx, hy) * 2 + (side < kSouth ? 0 : 1)];
        return k >= 0 && edges_[size_t(k)].cellX(true) == x && edges_[size_t(k)].cellY(true) == y ? k : -1;
    }
    bool joined(int x, int y, int side) const {  // one ground with the next cell there
        const int nx = x + kSides[side].dx, ny = y + kSides[side].dy;
        if (!in(nx, ny) || !drawn(cell(nx, ny).top)) return false;
        const gnd::Cell &c = cell(x, y), &n = cell(nx, ny);
        const Side &s = kSides[side], &o = kSides[kAcross[side]];
        return std::fabs(c.h[s.edge[0]] - n.h[o.edge[0]]) <= kLeast &&
               std::fabs(c.h[s.edge[1]] - n.h[o.edge[1]]) <= kLeast;
    }
    // The next step along an edge's line past one of its ends, facing as it does (`one`: down from the same ground);
    // -1 none
    int32_t nextOf(size_t i, int end, bool one) const {
        const Edge& e = edges_[i];
        const int way = end ? 1 : -1, x = e.x + (e.right ? 0 : way), y = e.y + (e.right ? way : 0);
        if (e.alone || !in(x, y)) return -1;
        const int32_t k = at_[index(x, y) * 2 + (e.right ? 0 : 1)];
        if (k < 0 || edges_[size_t(k)].own != e.own || edges_[size_t(k)].alone) return -1;
        const int side = e.right ? (end ? kNorth : kSouth) : (end ? kEast : kWest);
        return !one || joined(e.cellX(true), e.cellY(true), side) ? k : -1;
    }

    // A makers' wall as one sees it - cell (x, y)'s right side or its far one, own: that cell the higher -; false:
    // none there, its picture see-through (a fence) or a single line of one (a fifth of the makers' walls)
    bool pieceOf(int x, int y, bool right, bool own, Piece& out) const {
        const gnd::Surface* f = drawn(right ? cell(x, y).right : cell(x, y).front);
        if (!f) return false;
        if (o_.clear)
            for (const float fu : {0.1f, 0.5f, 0.9f})
                for (const float fv : {0.1f, 0.5f, 0.9f})
                    if (clearAt(*f, fu, fv)) return false;
        out.texture = f->texture;
        const int left = right == own ? 0 : 1;
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c) {
                const int end = c == 0 ? left : 1 - left;
                const int k = 2 * (own ? r : 1 - r) + (right ? 1 - end : end);  // terrain::placeOf's corners
                out.uv[r][c][0] = f->u[k], out.uv[r][c][1] = f->v[k];
                terrain::lightmapUv(atlas_, int(f->lightmap), float(k & 1), float(k >> 1), out.lm[r][c]);
            }
        const float across[2] = {out.uv[0][1][0] - out.uv[0][0][0], out.uv[0][1][1] - out.uv[0][0][1]};
        const float down[2] = {out.uv[1][0][0] - out.uv[0][0][0], out.uv[1][0][1] - out.uv[0][0][1]};
        return std::fabs(across[0] * down[1] - across[1] * down[0]) > 1e-3f;
    }
    // The makers' wall on a side of cell (x, y): which cell holds it, how far down it goes (0: up, or none there)
    struct Wall {
        int x = 0, y = 0;
        float down = 0.0f;
    };
    Wall wallOf(int x, int y, int side) const {
        const int nx = x + kSides[side].dx, ny = y + kSides[side].dy;
        Wall out;
        if (!in(nx, ny)) return out;
        out.x = std::min(x, nx), out.y = std::min(y, ny);
        const gnd::Cell &c = cell(x, y), &n = cell(nx, ny), &holds = cell(out.x, out.y);
        if ((side < kSouth ? holds.right : holds.front) < 0) return out;
        for (int end = 0; end < 2; ++end)
            out.down += 0.5f * (n.h[kSides[kAcross[side]].edge[end]] - c.h[kSides[side].edge[end]]);
        out.down = std::max(out.down, 0.0f);
        return out;
    }
    // The pictures of the makers' walls beside a run of steps `tallest` high, from the left as one sees them; `down`:
    // how high they are
    std::vector<Piece> beside(const std::vector<size_t>& run, float tallest, float& down) {
        if (visited_.empty()) visited_.assign(g_.cells.size(), 0);
        ++visit_;
        std::vector<std::pair<int, int>> now, next;
        const auto visit = [this](std::vector<std::pair<int, int>>& list, int x, int y) {
            if (visited_[index(x, y)] == visit_) return;
            visited_[index(x, y)] = visit_;
            list.emplace_back(x, y);
        };
        for (const size_t i : run) visit(now, edges_[i].cellX(true), edges_[i].cellY(true));
        for (int way = 0; way <= kBeside && !now.empty(); ++way) {
            float best = 1e30f;
            int bx = 0, by = 0, side = -1;
            for (const auto& [x, y] : now)
                for (int s = 0; s < 4; ++s) {
                    const Wall w = wallOf(x, y, s);
                    if (w.down <= kLeast || tallest > w.down * kStretch || tallest * kStretch < w.down) continue;
                    const float off = std::fabs(std::log(tallest / w.down));
                    Piece p;
                    if (off < best && pieceOf(w.x, w.y, s < kSouth, s == kEast || s == kNorth, p))
                        best = off, bx = x, by = y, side = s;
                }
            if (side >= 0) return lineOf(bx, by, side, down);
            next.clear();
            for (const auto& [x, y] : now)
                for (int s = 0; s < 4; ++s)
                    if (joined(x, y, s)) visit(next, x + kSides[s].dx, y + kSides[s].dy);
            now.swap(next);
        }
        return {};
    }
    // the walls in line with one, of its picture and its height, down from the same ground: from end to end
    std::vector<Piece> lineOf(int x, int y, int side, float& down) const {
        const bool right = side < kSouth, own = side == kEast || side == kNorth;
        const int dx = right ? 0 : 1, dy = right ? 1 : 0, ahead = right ? kNorth : kEast;
        down = wallOf(x, y, side).down;
        Piece one;
        const auto same = [&](int cx, int cy, Piece& p) {
            const Wall w = wallOf(cx, cy, side);
            return w.down > down * 0.8f && w.down < down * 1.25f && pieceOf(w.x, w.y, right, own, p) &&
                   (one.texture < 0 || p.texture == one.texture);
        };
        if (!same(x, y, one)) return {};
        Piece p;
        for (int k = 0; k < 32 && joined(x, y, kAcross[ahead]) && same(x - dx, y - dy, p); ++k) x -= dx, y -= dy;
        std::vector<Piece> out;
        for (int k = 0; k < 64 && same(x, y, p); ++k, x += dx, y += dy) {
            out.push_back(p);
            if (!joined(x, y, ahead)) break;
        }
        if (right != own) std::reverse(out.begin(), out.end());
        return out;
    }
    // one of an edge's two tops folded over the edge: its picture goes on down as it comes to it, in the light there
    Piece folded(const Edge& e, bool higher) const {
        Piece out;
        const gnd::Surface* f = drawn(cell(e.cellX(higher), e.cellY(higher)).top);
        const Side& s = kSides[e.sideOf(higher)];
        out.texture = f->texture;
        for (int c = 0; c < 2; ++c) {
            const int end = c == 0 ? e.leftEnd() : 1 - e.leftEnd(), lit = s.edge[end];
            for (int r = 0; r < 2; ++r) {
                const int k = r == 0 ? s.edge[end] : s.inner[end];
                out.uv[r][c][0] = f->u[k], out.uv[r][c][1] = f->v[k];
                terrain::lightmapUv(atlas_, int(f->lightmap), float(lit & 1), float(lit >> 1), out.lm[r][c]);
            }
        }
        return out;
    }

    // The game's colour of a wall at a corner (terrain::wallLight): the top's there, lit across it into the high side
    uint32_t colourAt(const Edge& e, int end) const {
        const int x = e.right || end == 1 ? e.x + 1 : e.x, y = e.right && end == 0 ? e.y : e.y + 1;
        const int32_t there = in(x, y) ? cell(x, y).top : -1, high = cell(e.cellX(true), e.cellY(true)).top;
        const int32_t s = there >= 0 && size_t(there) < g_.surfaces.size() ? there : high;
        const float into = e.own ? -1.0f : 1.0f;
        const float across[3] = {e.right ? into : 0.0f, 0.0f, e.right ? 0.0f : into};
        return terrain::lit(g_.surfaces[size_t(s)].color, sun_, across);
    }

    Part& partOf(const Edge& e, int texture) {
        return parts_[{e.y / terrain::kChunk, e.x / terrain::kChunk}][texture];
    }
    static uint32_t put(Part& part, const Edge& e, const float* pos, const float* uv, const float* lm,
                        uint32_t color) {
        terrain::Vertex v{};
        std::copy(pos, pos + 3, v.pos);
        v.plain = pos[1];
        v.normal[e.right ? 0 : 2] = e.own ? 1.0f : -1.0f;  // out over the low ground; terrain::isWall
        std::copy(uv, uv + 2, v.uv);
        std::copy(lm, lm + 2, v.lm);
        v.color = color;
        part.vertices.push_back(v);
        return uint32_t(part.vertices.size() - 1);
    }

    // An upright face between two posts under the high ground's edge down to the low ground: how far along the edge a
    // post stands (0-1), how far under the ground, the height where the wall begins there and that where the face
    // does (the next cell's ground closes what is over it). Its picture in `rows`, every other one upside down - no
    // seam between two -, or the upper part of one of `scale` units; aside: a niche's side, the picture goes back
    // from the end it stands at
    struct Post {
        float along, deep, top, from;
    };
    void face(const Edge& e, const Piece& p, int rows, float scale, const Post (&posts)[2], bool aside = false) {
        const auto mix = [](float a, float b, float t) { return a + (b - a) * t; };
        const uint32_t ends[2] = {colourAt(e, 0), colourAt(e, 1)};
        float low[2];
        for (int k = 0; k < 2; ++k) low[k] = mix(e.low[0], e.low[1], posts[k].along);
        Part& part = partOf(e, p.texture);
        // the corner at a height, so far (0-1) from the first post to the second, in a row of the picture
        const auto corner = [&](float t, float height, int row) {
            const float along = mix(posts[0].along, posts[1].along, t), deep = mix(posts[0].deep, posts[1].deep, t);
            const float top = mix(posts[0].top, posts[1].top, t), tall = mix(low[0], low[1], t) - top;
            const float down = tall > 1e-4f ? (height - top) / tall : 0.0f, in = down * float(rows) - float(row);
            const float v = std::clamp(rows == 1 ? (height - top) / scale : row % 2 ? 1.0f - in : in, 0.0f, 1.0f);
            float u = e.leftEnd() == 0 ? along : 1.0f - along;
            if (aside) u = u < 0.5f ? deep / g_.zoom : 1.0f - deep / g_.zoom;
            float pos[3], uv[2], lm[2], line[2][2];
            place(e, along, deep, height, pos);
            for (int q = 0; q < 2; ++q) between(p.uv[q][0], p.uv[q][1], u, line[q]);
            between(line[0], line[1], v, uv);
            for (int q = 0; q < 2; ++q) between(p.lm[q][0], p.lm[q][1], u, line[q]);
            between(line[0], line[1], v, lm);
            return put(part, e, pos, uv, lm, mixed(ends[0], ends[1], along));
        };
        for (int r = 0; r < rows; ++r) {
            float line[2][2], stops[4] = {0.0f, 1.0f, 1.0f, 1.0f};  // the row's upper edge and its lower one
            for (int q = 0; q < 2; ++q)
                for (int k = 0; k < 2; ++k) line[q][k] = mix(posts[k].top, low[k], float(r + q) / float(rows));
            int many = 1;  // where the face's own upper edge crosses them
            for (int q = 0; q < 2; ++q) {
                const float a = posts[0].from - line[q][0], b = posts[1].from - line[q][1];
                if ((a < 0) != (b < 0)) stops[many++] = a / (a - b);
            }
            if (many == 3 && stops[1] > stops[2]) std::swap(stops[1], stops[2]);
            stops[many] = 1.0f;
            for (int n = 0; n < many; ++n) {
                float over[2], under[2];
                for (int k = 0; k < 2; ++k) {
                    const float t = stops[n + k], from = mix(posts[0].from, posts[1].from, t);
                    under[k] = mix(line[1][0], line[1][1], t);  // where the wall ends in a point a hair over `line[0]`
                    over[k] = std::min(std::max(from, mix(line[0][0], line[0][1], t)), under[k]);
                }
                if (under[0] - over[0] < 1e-3f && under[1] - over[1] < 1e-3f) continue;
                const uint32_t a = corner(stops[n], over[0], r), b = corner(stops[n + 1], over[1], r);
                const uint32_t c = corner(stops[n], under[0], r), d = corner(stops[n + 1], under[1], r);
                quad(part, a, b, c, d);
            }
        }
    }
    static uint32_t mixed(uint32_t a, uint32_t b, float t) {
        if (t <= 0.0f || a == b) return a;
        if (t >= 1.0f) return b;
        uint32_t out = 0;
        for (int s = 0; s < 32; s += 8) {
            const float x = float((a >> s) & 255), y = float((b >> s) & 255);
            out |= uint32_t(std::lround(x + (y - x) * t)) << s;
        }
        return out;
    }

    // What lies past one of an edge's ends: whether there is a wall between the high cell and the next one, how far
    // under the high cell it stands (0 in its plane, or the next one's), and that next cell
    struct Past {
        bool closed = false;
        float back = 0.0f;
        int32_t edge = -1;  // the step on the high cell's other side there, when that has no wall either
        const gnd::Cell* next = nullptr;
    };
    Past pastEnd(const Edge& e, int end) const {
        Past out;
        const int x = e.cellX(true), y = e.cellY(true);
        const int side = e.right ? (end ? kNorth : kSouth) : (end ? kEast : kWest);
        const int nx = x + kSides[side].dx, ny = y + kSides[side].dy;
        if (!in(nx, ny)) return out;
        const int wx = std::min(x, nx), wy = std::min(y, ny);  // the cell that holds the side between the two
        const int32_t k = at_[index(wx, wy) * 2 + (side < kSouth ? 0 : 1)];
        out.edge = stepDown(x, y, side);
        if (out.edge >= 0) out.back = edges_[size_t(out.edge)].back;
        out.closed = k >= 0 || (side < kSouth ? cell(wx, wy).right : cell(wx, wy).front) >= 0;
        if (cell(nx, ny).top >= 0) out.next = &cell(nx, ny);
        return out;
    }
    // that cell's ground along the side, so far under the high ground from an edge's plane
    float groundPast(const Edge& e, int end, const Past& past, float deep) const {
        return past.next ? heightIn(*past.next, kSides[e.sideOf(true)], 1 - end, deep / g_.zoom) : kAll;
    }

    void dress(const std::vector<size_t>& run, Told& told) {
        if (edges_[run[0]].crossed) return bow(edges_[run[0]]);
        float tallest = 0.0f, down = 0.0f;
        for (const size_t i : run) tallest = std::max(tallest, edges_[i].tallest());
        const std::vector<Piece> theirs = tallest > kLeast ? beside(run, tallest, down) : std::vector<Piece>();
        const size_t many = theirs.size();
        for (const size_t i : run) told.beside += many && edges_[i].wall ? 1u : 0u;
        // the ground's own picture a cell's height a row, all of a run in as many (no crack between two of its walls)
        const int rows = many ? 1 : std::clamp(int(std::lround(tallest / g_.zoom)), 1, 16);
        const float scale = many ? std::max(down, tallest) : g_.zoom;
        for (size_t n = 0; n < run.size(); ++n) {
            const Edge& e = edges_[run[n]];
            // theirs one after another from the left, at their end back again
            const size_t k = many ? (e.leftEnd() == 0 ? n : run.size() - 1 - n) % (many * 2) : 0;
            const Piece p = !many ? folded(e, true) : k < many ? theirs[k] : turned(theirs[many * 2 - 1 - k]);
            if (e.back <= 0.0f) {
                face(e, p, rows, scale, {{0.0f, 0.0f, e.high[0], kAll}, {1.0f, 0.0f, e.high[1], kAll}});
                continue;
            }
            for (int end = 0; end < 2; ++end) onward(run[n], end, p, rows, scale);
            if (e.floor) foot(e);
            if (!e.wall) continue;
            // where the high ground ends its other side's wall closes it: the two end where they meet
            float cut[2] = {0.0f, 0.0f};
            for (int end = 0; end < 2; ++end)
                if (const Past past = pastEnd(e, end); past.edge >= 0 && edges_[size_t(past.edge)].wall)
                    cut[end] = past.back / g_.zoom;
            // its top in two lines, met where the ground over it is folded
            float tops[3] = {topOf(e, 0, e.back), 0.0f, topOf(e, 1, e.back)};
            const float fold = foldOf(e, e.back, tops[1]);
            const auto part = [&](float a, float b, float ground) {
                const auto post = [&](float at, int half) {
                    const float t = half ? (at - fold) / (1.0f - fold) : at / fold;
                    return Post{at, e.back, tops[half] + (tops[half + 1] - tops[half]) * t, ground};
                };
                if (a < std::min(b, fold)) face(e, p, rows, scale, {post(a, 0), post(std::min(b, fold), 0)});
                if (std::max(a, fold) < b) face(e, p, rows, scale, {post(std::max(a, fold), 1), post(b, 1)});
            };
            const float from = cut[0], to = 1.0f - cut[1];
            part(from, to, kAll);
            for (int end = 0; end < 2; ++end)  // past the other side's wall only under the next cell's ground
                if (cut[end] > 0.0f)
                    part(end ? to : 0.0f, end ? 1.0f : from, groundPast(e, end, pastEnd(e, end), e.back));
        }
    }
    // An opening set back, at one of its ends: the niche's side, where a look that goes out by it meets no face - out
    // to the plane, or to where the next one in line stands, whose wall meets those before it -, and under that one's
    // floor where it lies higher. Only under the lower of the two grounds that meet there. Between two with no wall
    // the side is the shallower one's
    void onward(size_t i, int end, const Piece& p, int rows, float scale) {
        const Edge& e = edges_[i];
        const int32_t k = nextOf(i, end, false);
        const Edge* next = k >= 0 ? &edges_[size_t(k)] : nullptr;
        const Past past = pastEnd(e, end);
        // from so far under the ground to so far; under: the next cell's ground there, or the next floor
        const auto across = [&](float a, float b, const auto& under) {
            const auto post = [&](float deep) { return Post{float(end), deep, topOf(e, end, deep), under(deep)}; };
            if (b > a) face(e, p, rows, scale, {post(a), post(b)}, true);
        };
        const auto ground = [&](float deep) { return past.closed ? groundPast(e, end, past, deep) : kAll; };
        const bool deeper = next && std::make_pair(next->back, size_t(k)) < std::make_pair(e.back, i);
        const bool open = !next ? e.sides[end]
                                : (!next->wall && e.sides[end]) || (!e.wall && next->sides[1 - end]);
        if (deeper && e.sides[end]) across(next->back, e.back, ground);
        if (!deeper && open) return across(0.0f, e.back, ground);
        if (next && e.sides[end] && next->low[1 - end] < e.low[end] - 1e-3f)
            across(0.0f, std::min(next->back, e.back), [&](float) { return next->low[1 - end]; });
    }
    // the low ground on to the foot of a wall set back; an outer corner's belongs to the wall that looks along x
    void foot(const Edge& e) {
        const gnd::Surface* f = drawn(cell(e.cellX(false), e.cellY(false)).top);
        const Side& s = kSides[e.sideOf(false)];
        const float intoGround[3] = {0.0f, 1.0f, 0.0f};  // the game's normal of a top (terrain::lit)
        float ends[2] = {0.0f, 1.0f};
        for (int end = 0; end < 2 && !e.right; ++end) {
            const Past past = pastEnd(e, end);
            if (past.edge >= 0 && edges_[size_t(past.edge)].floor &&
                std::fabs(groundPast(e, end, past, 0.0f) - e.low[end]) <= kLeast)
                ends[end] = end ? 1.0f - past.back / g_.zoom : past.back / g_.zoom;
        }
        if (ends[0] >= ends[1]) return;
        Part& part = partOf(e, f->texture);
        uint32_t v[2][2];
        for (int far = 0; far < 2; ++far)
            for (int k = 0; k < 2; ++k) {
                const float deep = far ? e.back : 0.0f, along = ends[k];
                float pos[3], uv[2], lm[2], line[2][2];
                place(e, along, deep, e.low[0] + (e.low[1] - e.low[0]) * along, pos);
                for (int end = 0; end < 2; ++end) {
                    const int c = s.edge[end], o = s.inner[end];
                    const float from[2] = {f->u[c], f->v[c]}, to[2] = {f->u[o], f->v[o]};
                    between(from, to, deep / g_.zoom, line[end]);
                }
                between(line[0], line[1], along, uv);
                for (int end = 0; end < 2; ++end) {
                    const int c = s.edge[end];
                    terrain::lightmapUv(atlas_, int(f->lightmap), float(c & 1), float(c >> 1), line[end]);
                }
                between(line[0], line[1], along, lm);
                v[far][k] = put(part, e, pos, uv, lm, terrain::lit(f->color, sun_, intoGround));
            }
        quad(part, v[0][0], v[0][1], v[1][0], v[1][1]);
    }
    // each cell the higher at one end: the two triangles between their edges, each from the ground higher there
    void bow(const Edge& e) {
        const float tall[2] = {e.low[0] - e.high[0], e.low[1] - e.high[1]};  // of two signs
        const float cross = tall[0] / (tall[0] - tall[1]);
        for (int end = 0; end < 2; ++end) {
            const Piece p = folded(e, tall[end] > 0.0f);
            Part& part = partOf(e, p.texture);
            const int c = end == e.leftEnd() ? 0 : 1;
            const uint32_t colour = colourAt(e, end);
            float pos[3], uv[2];
            uint32_t v[3];
            place(e, float(end), 0.0f, std::min(e.high[end], e.low[end]), pos);
            v[0] = put(part, e, pos, p.uv[0][c], p.lm[0][c], colour);
            place(e, float(end), 0.0f, std::max(e.high[end], e.low[end]), pos);
            between(p.uv[0][c], p.uv[1][c], std::min(std::fabs(tall[end]) / g_.zoom, 1.0f), uv);
            v[1] = put(part, e, pos, uv, p.lm[0][c], colour);
            place(e, cross, 0.0f, e.high[0] + (e.high[1] - e.high[0]) * cross, pos);
            between(p.uv[0][c], p.uv[0][1 - c], end ? 1.0f - cross : cross, uv);
            v[2] = put(part, e, pos, uv, p.lm[0][c], colour);
            for (const uint32_t k : v) part.indices.push_back(k);
        }
    }

    terrain::Mesh mesh() const {
        terrain::Mesh m;
        for (const auto& [at, parts] : parts_) {
            terrain::Chunk ch;
            ch.cellX = at.second * terrain::kChunk, ch.cellY = at.first * terrain::kChunk;
            ch.firstVertex = uint32_t(m.vertices.size()), ch.firstBatch = uint32_t(m.batches.size());
            for (int k = 0; k < 3; ++k) ch.lo[k] = 1e30f, ch.hi[k] = -1e30f;
            for (const auto& [texture, part] : parts) {
                terrain::Batch b;
                b.texture = texture;
                b.firstVertex = uint32_t(m.vertices.size()), b.vertexCount = uint32_t(part.vertices.size());
                b.firstIndex = uint32_t(m.indices.size()), b.indexCount = uint32_t(part.indices.size());
                for (const terrain::Vertex& v : part.vertices)
                    for (int k = 0; k < 3; ++k)
                        ch.lo[k] = std::min(ch.lo[k], v.pos[k]), ch.hi[k] = std::max(ch.hi[k], v.pos[k]);
                m.vertices.insert(m.vertices.end(), part.vertices.begin(), part.vertices.end());
                m.indices.insert(m.indices.end(), part.indices.begin(), part.indices.end());
                m.batches.push_back(b);
            }
            ch.vertexCount = uint32_t(m.vertices.size()) - ch.firstVertex;
            ch.batchCount = uint32_t(m.batches.size()) - ch.firstBatch;
            m.chunks.push_back(ch);
        }
        return m;
    }
};

}  // namespace

terrain::Mesh build(const gnd::Ground& g, const terrain::Atlas& atlas, const terrain::Sun& sun, const Options& o,
                    Told* told) {
    Told own;
    return Builder(g, atlas, sun, o).make(told ? *told : own);
}

}  // namespace uagfx::groundsteps
