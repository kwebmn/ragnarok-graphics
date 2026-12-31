#include "core/ring_slopes.hpp"

#include <algorithm>
#include <utility>

namespace uagfx::ringslopes {

namespace {

// how the change is held together over a cell's edges: a cell's plain 1; under a house stiff; two heights at one point
// (a cliff between two cells) - its height kept - between
constexpr float kPlain = 1.0f, kUnderHouse = 30.0f, kAtOnePoint = 4.0f;
constexpr float kJoined = 0.5f;      // corners at one point no further apart: one corner
constexpr float kTurned = 0.5f;      // a house's cell whose corners' change differs more: turned
constexpr float kOverWater = 1.0f;   // a corner stays as far from its water's level (or as near as it lay)
constexpr int kSweeps = 80;          // over the corners, to and fro (an even number)
constexpr float kOver = 1.7f;        // the over-relaxation of a sweep
constexpr int kGentle = 4;           // links from what stays on the change is plain; nearer stiffer

float rangeOf(const float* h) {
    return std::max({h[0], h[1], h[2], h[3]}) - std::min({h[0], h[1], h[2], h[3]});
}

struct Link {  // to another corner: its change is to be that one's and `by` more
    int32_t to = 0;
    float by = 0.0f, weight = 0.0f;
};

}  // namespace

Heights heightsOf(const gnd::Ground& g) {
    Heights out(g.cells.size());
    for (size_t i = 0; i < out.size(); ++i)
        for (size_t k = 0; k < 4; ++k) out[i][k] = g.cells[i].h[k];
    return out;
}

Told spread(nearring::Merged& m, const std::vector<Piece>& pieces, std::vector<float>* moved,
            const parallel::For& run) {
    Told told;
    const int w = m.g.width, h = m.g.height;
    const size_t all = m.g.cells.size();
    if (w <= 0 || h <= 0 || m.owner.size() != all) return told;
    const auto cellOf = [&](const Piece& p, size_t i) -> size_t {  // its own cell there (its cells' count: none)
        const int x = int(i % size_t(w)) - p.x0, y = int(i / size_t(w)) - p.y0;
        const size_t cells = size_t(p.width) * size_t(p.height);
        return x < 0 || y < 0 || x >= p.width || y >= p.height ? cells : size_t(y) * size_t(p.width) + size_t(x);
    };
    // the cells free to move; of them those given their makers' slope back (a gap's: flat)
    std::vector<uint8_t> loose(all, 0), house(all, 0), back(all, 0);
    const std::array<float, 4> level{};
    const auto makersOf = [&](size_t i) -> const std::array<float, 4>* {
        const int o = m.owner[i];
        if (o < 0) return &level;
        const Piece& p = pieces[size_t(o)];
        const size_t at = cellOf(p, i);
        return p.makers && at < p.makers->size() ? &(*p.makers)[at] : nullptr;
    };
    for (size_t i = 0; i < all; ++i) {
        const int o = m.owner[i];
        const float* now = m.g.cells[i].h;
        if (m.g.cells[i].top < 0 || (o < 0 && !(i < m.filled.size() && m.filled[i]))) continue;
        if ((o >= 0 && (size_t(o) >= pieces.size() || pieces[size_t(o)].held)) ||
            (i < m.healed.size() && m.healed[i]) || (i < m.pit.size() && m.pit[i]))
            continue;
        const std::array<float, 4>* was = makersOf(i);
        if (!was) continue;
        loose[i] = 1;
        if (o >= 0 && pieces[size_t(o)].houses) {
            const size_t at = cellOf(pieces[size_t(o)], i);
            house[i] = at < pieces[size_t(o)].houses->size() && (*pieces[size_t(o)].houses)[at] ? 1 : 0;
        }
        const float steep = rangeOf(now);
        if (steep >= kSteep && steep - rangeOf(was->data()) >= kMade) {
            back[i] = 1;
            ++told.steep;
        }
        if (!house[i]) continue;
        float least = now[0] - (*was)[0], most = least;
        for (size_t k = 1; k < 4; ++k)
            least = std::min(least, now[k] - (*was)[k]), most = std::max(most, now[k] - (*was)[k]);
        if (most - least > kTurned) back[i] = 1, ++told.turned;
    }
    if (!told.steep && !told.turned) return told;
    // the free ones within kReach of those: two passes of the chessboard distance
    std::vector<int> far(all, 2 * kReach);
    for (size_t i = 0; i < all; ++i)
        if (back[i]) far[i] = 0;
    const auto pass = [&](int from, int step) {
        for (int y = step > 0 ? 0 : h - 1; y >= 0 && y < h; y += step)
            for (int x = step > 0 ? 0 : w - 1; x >= 0 && x < w; x += step) {
                int& d = far[size_t(y) * size_t(w) + size_t(x)];
                if (x + from >= 0 && x + from < w) d = std::min(d, far[size_t(y) * size_t(w) + size_t(x + from)] + 1);
                if (y + from < 0 || y + from >= h) continue;
                for (int q = -1; q <= 1; ++q)
                    if (x + q >= 0 && x + q < w)
                        d = std::min(d, far[size_t(y + from) * size_t(w) + size_t(x + q)] + 1);
            }
    };
    pass(-1, 1);
    pass(1, -1);
    std::vector<uint8_t> in(all, 0);
    for (size_t i = 0; i < all; ++i) in[i] = loose[i] && far[i] <= kReach ? 1 : 0;
    // their corners, one a point and a height; one shared with a cell that stays, or in a gap's water, stays
    std::vector<int32_t> corner(all * 4, -1);
    std::vector<uint8_t> stays;
    std::vector<float> least, most;  // how far its change may go: on its side of its water
    std::vector<std::pair<int32_t, int32_t>> atOnePoint;
    for (int y = 0; y <= h; ++y)
        for (int x = 0; x <= w; ++x) {
            struct Meets {
                size_t cell;
                size_t k;
                int32_t id;
            } here[4];
            size_t n = 0;
            bool any = false;
            for (int q = 0; q < 4; ++q) {  // the four cells round the point, the corner of each there
                const int cx = x - 1 + (q & 1), cy = y - 1 + (q >> 1);
                if (cx < 0 || cy < 0 || cx >= w || cy >= h) continue;
                const size_t i = size_t(cy) * size_t(w) + size_t(cx);
                if (m.g.cells[i].top < 0) continue;
                here[n++] = {i, size_t(3 - q), -1};
                any = any || in[i];
            }
            if (!any) continue;
            const int32_t first = int32_t(stays.size());
            for (size_t a = 0; a < n; ++a) {
                const float v = m.g.cells[here[a].cell].h[here[a].k];
                for (size_t b = 0; b < a && here[a].id < 0; ++b)
                    if (std::fabs(v - m.g.cells[here[b].cell].h[here[b].k]) <= kJoined) here[a].id = here[b].id;
                if (here[a].id < 0) {
                    here[a].id = int32_t(stays.size());
                    stays.push_back(0), least.push_back(-1e9f), most.push_back(1e9f);
                }
                const size_t id = size_t(here[a].id), at = here[a].cell * 4 + here[a].k;
                if (!in[here[a].cell] || (at < m.gapWater.size() && std::isfinite(m.gapWater[at]))) {
                    stays[id] = 1;
                    if (!in[here[a].cell]) continue;
                }
                corner[at] = here[a].id;
                const int o = m.owner[here[a].cell];
                const float water = o >= 0 ? pieces[size_t(o)].level : std::nanf("");
                if (!std::isfinite(water)) continue;
                if (v > water) least[id] = std::max(least[id], std::min(0.0f, water + kOverWater - v));
                else most[id] = std::min(most[id], std::max(0.0f, water - kOverWater - v));
            }
            for (int32_t b = first + 1; b < int32_t(stays.size()); ++b)
                for (int32_t a = first; a < b; ++a) atOnePoint.push_back({a, b});
        }
    // what holds them together: a cell's four edges, two heights at one point
    const auto eachLink = [&](const auto& tell) {
        static constexpr size_t kFrom[4] = {0, 1, 3, 2}, kTo[4] = {1, 3, 2, 0};
        for (size_t i = 0; i < all; ++i) {
            if (!in[i]) continue;
            const float* now = m.g.cells[i].h;
            const std::array<float, 4>* was = back[i] ? makersOf(i) : nullptr;
            for (size_t e = 0; e < 4; ++e) {
                const int32_t a = corner[i * 4 + kFrom[e]], b = corner[i * 4 + kTo[e]];
                if (a < 0 || b < 0 || a == b) continue;
                const float by =
                    was ? ((*was)[kFrom[e]] - (*was)[kTo[e]]) - (now[kFrom[e]] - now[kTo[e]]) : 0.0f;
                tell(a, b, by, house[i] ? kUnderHouse : kPlain);
            }
        }
        for (const auto& [a, b] : atOnePoint) tell(a, b, 0.0f, kAtOnePoint);
    };
    const size_t corners = stays.size();
    std::vector<uint32_t> from(corners + 1, 0);
    eachLink([&](int32_t a, int32_t b, float, float) { ++from[size_t(a) + 1], ++from[size_t(b) + 1]; });
    for (size_t c = 0; c < corners; ++c) from[c + 1] += from[c];
    std::vector<Link> links(from[corners]);
    std::vector<uint32_t> next(from.begin(), from.end() - 1);
    std::vector<float> weight(corners, 0.0f), change(corners, 0.0f);
    eachLink([&](int32_t a, int32_t b, float by, float held) {
        links[next[size_t(a)]++] = {b, by, held};
        links[next[size_t(b)]++] = {a, -by, held};
        weight[size_t(a)] += held, weight[size_t(b)] += held;
    });
    // stiffer by what stays, the nearer the more (kGentle links from it on plain): the change begins gently there, no
    // crease - no line of another light - along a seam
    std::vector<int> off(corners, kGentle);
    std::vector<size_t> out;
    for (size_t c = 0; c < corners; ++c)
        if (stays[c]) off[c] = 0, out.push_back(c);
    for (size_t at = 0; at < out.size(); ++at) {
        const size_t c = out[at];
        for (uint32_t l = from[c]; l < from[c + 1]; ++l) {
            const size_t to = size_t(links[l].to);
            if (off[to] > off[c] + 1) off[to] = off[c] + 1, out.push_back(to);
        }
    }
    for (size_t c = 0; c < corners; ++c) {
        weight[c] = 0.0f;
        for (uint32_t l = from[c]; l < from[c + 1]; ++l) {
            const float near = 2.0f * float(kGentle) / float(off[c] + off[size_t(links[l].to)] + 1);
            links[l].weight *= std::max(1.0f, near * near);
            weight[c] += links[l].weight;
        }
    }
    // 3.0.29-beta.46: those joined by nothing but what stays never hear of each other - each such lot settled by
    // itself, by the helpers, its corners one after another in memory: the same numbers as all of them in one row,
    // sooner. One that a sweep to and one fro leave as it was stays so
    constexpr uint32_t kNone = ~uint32_t(0);
    std::vector<uint32_t> lot(corners, kNone), ends;  // a free corner's lot; where each one's corners end in `row`
    std::vector<uint32_t> row, place(corners, kNone);  // the free corners lot by lot, in their order; a corner's place
    for (size_t c = 0; c < corners; ++c) {
        if (stays[c] || weight[c] <= 0.0f || lot[c] != kNone) continue;
        const size_t begin = row.size();
        lot[c] = uint32_t(ends.size()), row.push_back(uint32_t(c));
        for (size_t at = begin; at < row.size(); ++at)
            for (uint32_t l = from[row[at]]; l < from[row[at] + 1]; ++l) {
                const size_t to = size_t(links[l].to);
                if (!stays[to] && lot[to] == kNone) lot[to] = lot[c], row.push_back(uint32_t(to));
            }
        std::sort(row.begin() + ptrdiff_t(begin), row.end());
        ends.push_back(uint32_t(row.size()));
    }
    for (size_t at = 0; at < row.size(); ++at) place[row[at]] = uint32_t(at);
    std::vector<float> its(row.size() + 1, 0.0f);  // their change; the last: what stays has none
    const auto beginOf = [&](uint32_t which) { return which ? ends[which - 1] : 0; };
    std::vector<uint32_t> turns(ends.size());  // the largest first: none of them alone at the end
    for (size_t k = 0; k < turns.size(); ++k) turns[k] = uint32_t(k);
    std::stable_sort(turns.begin(), turns.end(), [&](uint32_t a, uint32_t b) {
        return ends[a] - beginOf(a) > ends[b] - beginOf(b);
    });
    parallel::all(run, turns.size(), [&](size_t turn) {
        const size_t begin = beginOf(turns[turn]), end = ends[turns[turn]];
        std::vector<Link> near;  // its corners' links one after another, to their places
        std::vector<uint32_t> upTo;
        for (size_t at = begin; at < end; ++at) {
            for (uint32_t l = from[row[at]]; l < from[row[at] + 1]; ++l) {
                near.push_back(links[l]);
                const uint32_t to = place[size_t(links[l].to)];
                near.back().to = int32_t(to == kNone ? row.size() : to);
            }
            upTo.push_back(uint32_t(near.size()));
        }
        bool other = false;
        const auto settle = [&](size_t at) {
            const size_t c = row[at];
            float sum = 0.0f;
            for (uint32_t l = at > begin ? upTo[at - begin - 1] : 0; l < upTo[at - begin]; ++l)
                sum += (its[size_t(near[l].to)] + near[l].by) * near[l].weight;
            const float was = its[at], to = was + (sum / weight[c] - was) * kOver;
            its[at] = std::clamp(to, least[c], std::max(least[c], most[c]));
            other = other || its[at] != was;
        };
        for (int s = 0; s < kSweeps; s += 2) {
            other = false;
            for (size_t at = begin; at < end; ++at) settle(at);
            for (size_t at = end; at-- > begin;) settle(at);
            if (!other) break;
        }
    });
    for (size_t at = 0; at < row.size(); ++at) change[row[at]] = its[at];
    if (moved && moved->size() != all) moved->assign(all, 0.0f);
    for (size_t i = 0; i < all; ++i) {
        if (!in[i]) continue;
        float sum = 0.0f;
        for (size_t k = 0; k < 4; ++k) {
            const int32_t c = corner[i * 4 + k];
            if (c < 0 || change[size_t(c)] == 0.0f) continue;
            m.g.cells[i].h[k] += change[size_t(c)];
            sum += change[size_t(c)];
            ++told.corners;
        }
        if (moved) (*moved)[i] += sum / 4.0f;
    }
    return told;
}

bool houseFoot(const rsw::Model& at, const rsm::Model& file, float box[4]) {
    // by its file's box first: most of a map's models are no house
    const float tall = (file.hi[1] - file.lo[1]) * std::fabs(at.scale[1]);
    const float wide = std::max((file.hi[0] - file.lo[0]) * std::fabs(at.scale[0]),
                                (file.hi[2] - file.lo[2]) * std::fabs(at.scale[2]));
    if (file.faces.empty() || tall < kHouseTall * 0.5f || wide < kFootWide * 0.5f) return false;
    std::vector<std::array<float, 3>> stands;
    stands.reserve(file.faces.size() * 3);
    float top = 1e9f, bottom = -1e9f;
    for (const rsm::Face& f : file.faces)
        for (const auto& corner : f.pos) {
            std::array<float, 3> p = {corner[0], corner[1], corner[2]};
            rsw::placeInMap(at, p.data());
            top = std::min(top, p[1]), bottom = std::max(bottom, p[1]);
            stands.push_back(p);
        }
    if (bottom - top < kHouseTall) return false;
    box[0] = box[1] = 1e9f, box[2] = box[3] = -1e9f;
    for (const std::array<float, 3>& p : stands) {
        if (p[1] < bottom - kFootUp) continue;
        box[0] = std::min(box[0], p[0]), box[1] = std::min(box[1], p[2]);
        box[2] = std::max(box[2], p[0]), box[3] = std::max(box[3], p[2]);
    }
    return box[2] - box[0] >= kFootWide && box[3] - box[1] >= kFootWide;
}

void houseCells(const gnd::Ground& g, const float box[4], std::vector<uint8_t>& cells) {
    if (cells.empty()) cells.assign(g.cells.size(), 0);
    if (g.zoom <= 0.0f || cells.size() != g.cells.size()) return;
    const auto cell = [&](float at, int size) { return int(std::floor(at / g.zoom + float(size) * 0.5f)); };
    for (int y = std::max(0, cell(box[1], g.height)); y <= std::min(g.height - 1, cell(box[3], g.height)); ++y)
        for (int x = std::max(0, cell(box[0], g.width)); x <= std::min(g.width - 1, cell(box[2], g.width)); ++x)
            cells[size_t(y) * size_t(g.width) + size_t(x)] = 1;
}

}  // namespace uagfx::ringslopes
