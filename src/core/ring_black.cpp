#include "core/ring_black.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <tuple>
#include <utility>

#include "core/outskirts.hpp"

namespace uagfx::ringblack {

namespace {

constexpr float kPitUnder = 10.0f;   // a pit's floor so far under a cell is no floor of its (outskirts' least pit)
constexpr int kBlack = 8;            // the light of a surface's colour the makers' black has at most (outskirts')
constexpr int kDim = 64;             // the dark of a gorge's depth at most: black, or a dim one by a map's edge
constexpr int kFade = 16;            // cells its fade into the light is followed over: what touches it and what comes
constexpr int kFadeStep = 64;        // after that, each lighter than the last by so much at most (more: another edge)
constexpr int kFadeMost = 240;       // up to this light
constexpr float kCave = 2.0f / 3.0f;  // more than so much of the cells round it in more light than that: no fade
constexpr int kDark = 128;           // lighter is lit ground; a cell of ours darker holds the black beside it
constexpr int kFill = 24;            // passes the black its makers had shallow takes its share from that round it,
constexpr float kFillBack = 0.97f;   // a bit of the way back to its black from cell to cell
constexpr int kSmooth = 2;           // passes the shares are smoothed over a cell's eight
constexpr int kShades = 16;          // the shares' steps: a surface each
// a pit's cell raised by so small a share of its depth on its own map is a pit's still, by so much of it none any
// more; that depth where none of its walls is by it (outskirts' great plains)
constexpr float kRisen = 0.4f, kRisenAll = 0.8f, kPlainDeep = 60.0f;
constexpr int kAmid = 3;             // cells round a raised one looked at: by so small a share of light ones it stays
constexpr float kAmidLight = 0.35f, kAmidAll = 0.6f;  // black (a narrow strip amid the pit's), by so large a one not
// an end of a neighbour's map, in columns in from it: its first row, those it is told by, the land behind it (the
// mean of so many columns each side too), the rows lit whole and from where none is any more
constexpr int kEndFirst = 6, kEndTold = 5, kBehind = 10, kBehindTo = 15, kBehindLeast = 3, kBeside = 2;
constexpr int kEndWhole = 8, kEndPast = 12;
constexpr float kDip = 24.0f, kDipLeast = 8.0f;       // darker than that land by so much; its columns on to so little
constexpr int kDipRun = 10;                           // so many side by side at least: a shade on the land is shorter
constexpr float kEndLow = 8.0f, kEndLowest = 24.0f;   // under that land by so much: the end's yet; a hollow's
constexpr int kOffBlack = 4;                          // cells off the black its light comes back over

struct Levels {  // a ground's cells by the middle of their corners (up is -y), NaN with no ground
    std::vector<float> at;
    int width = 0, height = 0;
};

float middleOf(const float* h) { return (h[0] + h[1] + h[2] + h[3]) * 0.25f; }

// a cell's one way: how far it lies under the highest there, kDeep at most, what is over kNearSide cells off counted
// less and less up to kFarSide; a pit's floor there as good as a side where its black goes on to this one's.
// nothing: it came to the makers' nothing, another pit or the end of a ground that ends in the nothing, within kReach
struct Side {
    float high = 0.0f;
    bool nothing = false;
};
Side sideOf(const Levels& g, const std::vector<uint8_t>& kinds, size_t cell, ptrdiff_t stride, int steps,
            bool closed) {
    const float own = g.at[cell];
    Side side;
    ptrdiff_t to = ptrdiff_t(cell);
    bool lit = false;
    for (int s = 1; s < std::min(steps + 1, kFarSide); ++s) {
        to += stride;
        const float share = s <= kNearSide ? 1.0f : float(kFarSide - s) / float(kFarSide - kNearSide);
        const uint8_t kind = kinds[size_t(to)];
        if (kind == kPit || kind == kNothing) {  // a pit no deeper than here, dark all the way: its black goes on
            const bool on = kind == kPit && !lit && g.at[size_t(to)] - own < kPitUnder;
            if (on) side.high = std::max(side.high, kDeep * share);
            side.nothing = !on && s <= kReach;
            return side;
        }
        lit = lit || kind == kLit;
        if (std::isnan(g.at[size_t(to)])) return side;
        side.high = std::max(side.high, (own - g.at[size_t(to)]) * share);
        if (side.high >= kDeep) {
            side.high = kDeep;
            return side;
        }
    }
    side.nothing = closed && steps < kReach;
    return side;
}

// how deep a cell lies between two sides over against each other, the best of its four ways, kDeep at most: a gorge
// that runs into the nothing as deep as its other side is high, with the nothing both ways by what is before it
float gorgeAt(const Levels& g, const std::vector<uint8_t>& kinds, int x, int y, bool closed) {
    static constexpr int kWays[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
    const size_t cell = size_t(y) * size_t(g.width) + size_t(x);
    const int left = x, right = g.width - 1 - x, down = y, up = g.height - 1 - y;
    float best = 0.0f;
    for (const auto& way : kWays) {
        Side side[2];
        for (int d = 0; d < 2; ++d) {
            const int sx = d ? -way[0] : way[0], sy = d ? -way[1] : way[1];
            const int alongX = sx > 0 ? right : sx < 0 ? left : kFarSide;
            const int alongY = sy > 0 ? up : sy < 0 ? down : kFarSide;
            side[d] = sideOf(g, kinds, cell, ptrdiff_t(sy) * g.width + sx, std::min(alongX, alongY), closed);
            if (!side[d].nothing && side[d].high <= best) break;  // no deeper than what is known
        }
        const float deep = side[0].nothing == side[1].nothing ? std::min(side[0].high, side[1].high)
                                                               : side[side[0].nothing ? 1 : 0].high;
        best = std::max(best, deep);
        if (best >= kDeep) break;
    }
    return best;
}

// how far a cell lies under the highest ground up to kReach cells from it, any of the eight ways
float underOf(const Levels& g, int x, int y) {
    const float own = g.at[size_t(y) * size_t(g.width) + size_t(x)];
    float under = 0.0f;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            for (int s = 1; s <= kReach && (dx || dy); ++s) {
                const int nx = x + dx * s, ny = y + dy * s;
                if (nx < 0 || ny < 0 || nx >= g.width || ny >= g.height) break;
                const float at = g.at[size_t(ny) * size_t(g.width) + size_t(nx)];
                if (std::isnan(at)) break;
                under = std::max(under, own - at);
            }
    return under;
}

float eased(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
float darkOf(float deep) { return eased(deep / kDeep); }

// a cell's eight that lie in a grid w x h
template <class F>
void eachBeside(size_t cell, int w, int h, F&& f) {
    const int x = int(cell % size_t(w)), y = int(cell / size_t(w));
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if ((dx || dy) && x + dx >= 0 && y + dy >= 0 && x + dx < w && y + dy < h)
                f(size_t(y + dy) * size_t(w) + size_t(x + dx), dx && dy);
}

int lightOf(uint32_t colour) { return int(std::max({(colour >> 16) & 255u, (colour >> 8) & 255u, colour & 255u})); }

uint32_t lighter(uint32_t colour, float share) {  // its channels' way to the full light but for `share` of it
    uint32_t out = colour & 0xFF000000u;
    for (int s = 0; s < 24; s += 8) {
        const float v = 255.0f - float((colour >> s) & 255u);
        out |= uint32_t(std::lround(255.0f - v * share)) << s;
    }
    return out;
}

uint32_t darker(uint32_t colour, float share) {  // so much of its channels
    uint32_t out = colour & 0xFF000000u;
    for (int s = 0; s < 24; s += 8) out |= uint32_t(std::lround(float((colour >> s) & 255u) * share)) << s;
    return out;
}

// each surface's light: the brightest of its colour's channels, -1 with none of its own or the makers' filler on it
std::vector<int16_t> lightsOf(const gnd::Ground& g) {
    std::vector<uint8_t> filler(g.textures.size(), 0);
    for (size_t t = 0; t < filler.size(); ++t) filler[t] = outskirts::fillerTexture(g.textures[t]) ? 1 : 0;
    std::vector<int16_t> out(g.surfaces.size(), -1);
    for (size_t s = 0; s < out.size(); ++s) {
        const gnd::Surface& of = g.surfaces[s];
        if (of.texture < 0 || size_t(of.texture) >= filler.size() || filler[size_t(of.texture)]) continue;
        out[s] = int16_t(lightOf(of.color));
    }
    return out;
}

// the whole of one ring's: what lighten asks of its cells again and again
struct Ring {
    nearring::Merged& m;
    const std::vector<Piece>& pieces;
    const std::vector<float>& surface;
    const int w, h;
    const size_t n;
    Levels now;
    std::vector<int16_t> light;     // a cell's: of its surface's colour, -1 with no ground or the makers' filler
    std::vector<Levels> was;        // the pieces', filled when first asked for
    std::vector<uint8_t> pit;       // Merged::pit, less what is raised out of it
    std::vector<uint8_t> kinds;     // the cells' now
    std::vector<uint8_t> apart;     // no gorge's: the pits' cells to be given a picture (raisedOf), a cave's mouth

    Ring(nearring::Merged& merged, const std::vector<Piece>& of, const std::vector<float>& waters)
        : m(merged), pieces(of), surface(waters), w(merged.g.width), h(merged.g.height), n(merged.g.cells.size()),
          was(of.size()), pit(n, 0), apart(n, 0) {
        const std::vector<int16_t> lights = lightsOf(m.g);
        light.assign(n, -1);
        for (size_t i = 0; i < n; ++i) {
            const int32_t top = m.g.cells[i].top;
            if (top >= 0 && size_t(top) < lights.size()) light[i] = lights[size_t(top)];
            if (i < m.pit.size() && m.pit[i]) pit[i] = 1;
        }
    }
    void level() {
        now.width = w, now.height = h, now.at.resize(n);
        for (size_t i = 0; i < n; ++i)
            now.at[i] = m.g.cells[i].top < 0 ? std::nanf("") : middleOf(m.g.cells[i].h);
    }
    // the cell of a piece of its own whose makers' heights are known; its place there
    const Piece* pieceAt(size_t i, size_t& own) const {
        const int o = m.owner[i];
        if (!m.theirs[i] || o < 0 || size_t(o) >= pieces.size() || m.g.cells[i].top < 0) return nullptr;
        const Piece& p = pieces[size_t(o)];
        const size_t cells = p.width > 0 && p.height > 0 ? size_t(p.width) * size_t(p.height) : 0;
        const int x = int(i % size_t(w)) - p.x0, y = int(i / size_t(w)) - p.y0;
        if (!p.makers || p.makers->size() != cells || !p.kinds || p.kinds->size() != cells) return nullptr;
        if (x < 0 || y < 0 || x >= p.width || y >= p.height) return nullptr;
        own = size_t(y) * size_t(p.width) + size_t(x);
        return &p;
    }
    uint32_t colour(size_t i) const { return m.g.surfaces[size_t(m.g.cells[i].top)].color; }  // its top's now
    float between(size_t a, size_t b) const {  // two side by side
        return a % size_t(w) != b % size_t(w) && a / size_t(w) != b / size_t(w) ? 1.4142f : 1.0f;
    }
    bool wet(size_t i) const {
        const float water = i * 4 + 3 < surface.size() ? surface[i * 4] : std::nanf("");
        return middleOf(m.g.cells[i].h) > water;  // none: never
    }
    float gorgeNow(size_t i, const std::vector<uint8_t>& of) const {
        return gorgeAt(now, of, int(i % size_t(w)), int(i / size_t(w)), false);
    }
    const Levels& then(size_t i, const Piece& p) {
        Levels& g = was[size_t(m.owner[i])];
        if (g.at.empty()) {
            g.width = p.width, g.height = p.height;
            for (const std::array<float, 4>& c : *p.makers) g.at.push_back(middleOf(c.data()));
        }
        return g;
    }
};

struct Raised {  // a pit's cell the eases raised out of it beside lit ground
    size_t cell;
    size_t like;  // whose picture goes on into it: its own cell for one that has it already (nearring::lightMouths)
    int shade;    // the share of its black it keeps, of kShades
};

// how far from each of the `from` cells the ways go over the cells `over` lets: how far, the nearest of them; -1 none
struct Ways {
    std::vector<float> off;
    std::vector<int32_t> from;
};
template <class Over>
Ways waysOf(const Ring& r, const std::vector<std::pair<size_t, size_t>>& begins, float most, Over&& over) {
    using Way = std::tuple<float, size_t, size_t>;  // how far, the cell, the one it began by
    std::priority_queue<Way, std::vector<Way>, std::greater<Way>> open;
    Ways out{std::vector<float>(r.n, std::numeric_limits<float>::max()), std::vector<int32_t>(r.n, -1)};
    const auto reach = [&](size_t to, float off, size_t from) {
        if (off > most || !(off < out.off[to]) || !over(to)) return;
        out.off[to] = off, out.from[to] = int32_t(from), open.push({off, to, from});
    };
    for (const auto& [from, to] : begins) reach(to, r.between(from, to), from);
    while (!open.empty()) {
        const auto [off, at, from] = open.top();
        open.pop();
        if (off > out.off[at]) continue;
        const float gone = off;
        const size_t first = from;
        eachBeside(at, r.w, r.h, [&](size_t to, bool aslant) {
            reach(to, gone + (aslant ? 1.4142f : 1.0f), first);
        });
    }
    return out;
}

// the one picture of each patch of the raised (`given`, 2: one with a picture of its own) - the one of most ground
// beside it - and the nearest cell with it (Ways::from)
std::vector<int32_t> likesOf(const Ring& r, const std::vector<size_t>& cells, const std::vector<uint8_t>& given) {
    std::vector<int32_t> like(r.n, -1);
    std::vector<uint8_t> seen(r.n, 0);
    std::vector<size_t> patch;
    std::vector<std::pair<size_t, size_t>> beside, begins;
    const auto pictureOf = [&](size_t i) { return int(r.m.g.surfaces[size_t(r.m.g.cells[i].top)].texture); };
    for (const size_t start : cells) {
        if (given[start] != 1 || seen[start]) continue;
        std::map<int, size_t> by;
        patch.assign(1, start), beside.clear(), seen[start] = 1;
        for (size_t k = 0; k < patch.size(); ++k) {
            const size_t at = patch[k];
            eachBeside(at, r.w, r.h, [&](size_t to, bool) {
                if (given[to] == 1) {
                    if (!seen[to]) seen[to] = 1, patch.push_back(to);
                } else if (given[to] == 2 || (r.light[to] > kBlack && !r.pit[to])) {
                    beside.push_back({to, at}), ++by[pictureOf(to)];
                }
            });
        }
        int most = -1;
        size_t count = 0;
        for (const auto& [picture, times] : by)
            if (times > count) most = picture, count = times;
        for (const auto& way : beside)
            if (pictureOf(way.first) == most) begins.push_back(way);
    }
    const Ways ways = waysOf(r, begins, std::numeric_limits<float>::max(), [&](size_t to) { return given[to] == 1; });
    for (const size_t i : cells) like[i] = given[i] == 2 ? int32_t(i) : ways.from[i];
    return like;
}

std::vector<Raised> raisedOf(Ring& r) {
    std::vector<Raised> out;
    std::vector<size_t> pits;
    std::vector<float> keep(r.n, 1.0f);  // the share of its black
    std::vector<uint8_t> loose(r.n, 0);  // 1 a pit's, 2 raised out of it
    const std::vector<uint8_t> open(r.n, kGround);
    bool raised = false;
    for (size_t i = 0; i < r.n; ++i) {
        size_t own = 0;
        if (!r.pit[i] || r.light[i] > kBlack || r.wet(i)) continue;
        const Piece* p = r.pieceAt(i, own);
        if (!p) continue;
        loose[i] = 1, pits.push_back(i);
        const Levels& then = r.then(i, *p);
        const float up = then.at[own] + p->lift - r.now.at[i];
        if (up < kRisen * kGorge) continue;
        const float under = underOf(then, int(own % size_t(p->width)), int(own / size_t(p->width)));
        const float rise = eased((up / (under < kGorge ? kPlainDeep : under) - kRisen) / (kRisenAll - kRisen));
        if (rise > 0.0f) keep[i] = 1.0f - rise * (1.0f - darkOf(r.gorgeNow(i, open)));  // its pit round it no side
        if (keep[i] < 1.0f - 0.5f / float(kShades)) loose[i] = 2, raised = true;
    }
    if (!raised) return out;
    // far from lit ground, through the raised alone, back into its black
    const auto lit = [&](size_t i) { return r.light[i] > kBlack && !r.pit[i]; };
    std::vector<std::pair<size_t, size_t>> begins;
    for (const size_t i : pits)
        if (loose[i] == 2)
            eachBeside(i, r.w, r.h, [&](size_t by, bool) {
                if (lit(by)) begins.push_back({by, i});
            });
    const Ways ways = waysOf(r, begins, float(kFarLit), [&](size_t to) { return loose[to] == 2; });
    std::vector<float> shown(r.n, 0.0f);
    for (const size_t i : pits)
        if (ways.from[i] >= 0) shown[i] = 1.0f - keep[i];
    for (const size_t i : pits) {
        keep[i] = 1.0f;
        if (shown[i] <= 0.0f) continue;
        const int x = int(i % size_t(r.w)), y = int(i / size_t(r.w));
        float light = 0.0f, all = 0.0f;  // of the ground round it; a narrow strip amid the black stays as that
        for (int ny = std::max(y - kAmid, 0); ny <= std::min(y + kAmid, r.h - 1); ++ny)
            for (int nx = std::max(x - kAmid, 0); nx <= std::min(x + kAmid, r.w - 1); ++nx) {
                const size_t by = size_t(ny) * size_t(r.w) + size_t(nx);
                if (r.m.g.cells[by].top >= 0) light += loose[by] ? shown[by] : lit(by) ? 1.0f : 0.0f, all += 1.0f;
            }
        const float amid = eased((light / all - kAmidLight) / (kAmidAll - kAmidLight));
        const float back = eased((ways.off[i] - float(kNearLit)) / float(kFarLit - kNearLit));
        keep[i] = 1.0f - shown[i] * amid * (1.0f - back);
    }
    std::vector<float> last = keep;
    for (int pass = 0; pass < kSmooth; ++pass) {
        for (const size_t i : pits) {
            float sum = last[i];
            int count = 1;
            eachBeside(i, r.w, r.h, [&](size_t by, bool) {
                if (loose[by]) sum += last[by], ++count;
            });
            keep[i] = sum / float(count);
        }
        for (const size_t i : pits) last[i] = keep[i];
    }
    std::vector<uint8_t> given(r.n, 0);
    std::vector<size_t> cells;
    for (const size_t i : pits)
        if (int(std::lround(keep[i] * float(kShades))) < kShades)
            given[i] = i < r.m.mouth.size() && r.m.mouth[i] ? 2 : 1, cells.push_back(i);
    const std::vector<int32_t> like = likesOf(r, cells, given);
    for (const size_t i : cells) {
        if (like[i] < 0) continue;
        const int shade = int(std::lround(keep[i] * float(kShades)));
        out.push_back({i, size_t(like[i]), shade}), r.apart[i] = 1;
        if (shade * 2 <= kShades) r.pit[i] = 0;
    }
    return out;
}

gnd::Surface mirrored(gnd::Surface s, bool across, bool along) {
    for (float* c : {s.u, s.v}) {
        if (across) std::swap(c[0], c[1]), std::swap(c[2], c[3]);
        if (along) std::swap(c[0], c[2]), std::swap(c[1], c[3]);
    }
    return s;
}

// their picture that ground's, on over them as in a mirror set along its edge, and its light, once that ground has
// its own (lightGorges); a mouth's own black picture lit
void paint(Ring& r, const std::vector<Raised>& raised) {
    std::vector<gnd::Surface>& surfaces = r.m.g.surfaces;
    const auto surfaceOf = [&](int x, int y) -> const gnd::Surface* {
        const size_t i = size_t(y) * size_t(r.w) + size_t(x);
        if (x < 0 || y < 0 || x >= r.w || y >= r.h || r.light[i] < 0) return nullptr;
        return &surfaces[size_t(r.m.g.cells[i].top)];
    };
    std::vector<int32_t> tops;
    for (const Raised& at : raised) {
        const int lx = int(at.like % size_t(r.w)), ly = int(at.like / size_t(r.w));
        const int dx = int(at.cell % size_t(r.w)) - lx, dy = int(at.cell / size_t(r.w)) - ly;
        const gnd::Surface its = surfaces[size_t(r.m.g.cells[at.like].top)];
        // as far on the other side of that ground's edge as this is on this one
        const gnd::Surface* there = surfaceOf(lx - dx + (dx > 0) - (dx < 0), ly - dy + (dy > 0) - (dy < 0));
        gnd::Surface s = mirrored(there && there->texture == its.texture ? *there : its, dx != 0, dy != 0);
        s.lightmap = surfaces[size_t(r.m.g.cells[at.cell].top)].lightmap;
        s.color = darker(r.light[at.like] > kBlack ? its.color : 0xFFFFFFFFu,
                         float(kShades - at.shade) / float(kShades));
        tops.push_back(int32_t(surfaces.size())), surfaces.push_back(s);
    }
    for (size_t k = 0; k < raised.size(); ++k) {
        const size_t cell = raised[k].cell;
        r.m.g.cells[cell].top = tops[k];
        if (r.pit[cell]) continue;
        r.m.pit[cell] = 0;
        if (cell < r.m.mouth.size()) r.m.mouth[cell] = 0;
    }
}

// the patches of the black that end in the full light at once, not by a fade: a cave's mouth in a cliff (the mines by
// einbech, ein_fild04's tunnel the rails run into), a hole in the ground - no dark of a depth, as they were painted
void leaveCaves(Ring& r, std::vector<uint8_t>& dark) {
    std::vector<size_t> seen(r.n, r.n), patch;  // the first cell of the last patch a cell was told to, or it lies by
    const auto black = [&](size_t i) { return dark[i] && r.light[i] <= kBlack; };  // a dim one is a map's edge's
    for (size_t start = 0; start < r.n; ++start) {
        if (seen[start] != r.n || !black(start)) continue;
        size_t round = 0, lit = 0;
        patch.assign(1, start), seen[start] = start;
        for (size_t k = 0; k < patch.size(); ++k) {
            const size_t at = patch[k];
            eachBeside(at, r.w, r.h, [&](size_t to, bool) {
                if (seen[to] == start || r.m.owner[to] != r.m.owner[at]) return;
                seen[to] = start;
                if (black(to)) patch.push_back(to);
                else ++round, lit += r.light[to] > kFadeMost;
            });
        }
        if (float(lit) <= kCave * float(round)) continue;
        for (const size_t at : patch) dark[at] = 0, r.apart[at] = 1;
    }
}

// the black of the neighbours' gorges and its fade
size_t lightGorges(Ring& r) {
    std::vector<uint8_t> dark(r.n, 0);
    std::vector<size_t> cells, last, next;
    size_t own = 0;
    const auto theirs = [&](size_t i) { return !r.pit[i] && !r.apart[i] && r.pieceAt(i, own) && !r.wet(i); };
    for (size_t i = 0; i < r.n; ++i) dark[i] = r.light[i] >= 0 && r.light[i] <= kDim && theirs(i);
    leaveCaves(r, dark);
    for (size_t i = 0; i < r.n; ++i)
        if (dark[i]) cells.push_back(i);
    if (cells.empty()) return 0;
    r.kinds.assign(r.n, kGround);
    for (size_t i = 0; i < r.n; ++i)
        if (r.pit[i] || r.light[i] > kDark) r.kinds[i] = r.pit[i] ? kPit : kLit;
    last = cells;
    for (int step = 0; step < kFade && !last.empty(); ++step) {
        next.clear();
        for (const size_t at : last) {
            const int most = step ? std::min(kFadeMost, r.light[at] + kFadeStep) : kFadeMost;
            eachBeside(at, r.w, r.h, [&](size_t to, bool) {
                if (dark[to] || r.light[to] < r.light[at] || r.light[to] > most || !theirs(to)) return;
                dark[to] = 1, next.push_back(to), cells.push_back(to);
            });
        }
        last.swap(next);
    }
    // the share of its black each keeps: by its own depth now against that on its map; one too shallow there to tell
    // goes with those round it, but for what it is as deep as it was
    std::vector<float> keep(r.n, 1.0f);
    struct Shallow {
        size_t cell;
        float held;
    };
    std::vector<Shallow> shallow;
    bool any = false;
    for (const size_t i : cells) {
        const Piece* p = r.pieceAt(i, own);
        const int x = int(own % size_t(p->width)), y = int(own / size_t(p->width));
        const float was = gorgeAt(r.then(i, *p), *p->kinds, x, y, true), sure = std::min(was / kGorge, 1.0f);
        const float its = was > 0.0f ? std::min(darkOf(r.gorgeNow(i, r.kinds)) / darkOf(was), 1.0f) : 1.0f;
        if (sure < 1.0f) shallow.push_back({i, sure * its});
        else keep[i] = its;
        any = any || keep[i] < 1.0f;
    }
    if (!any) return 0;
    const auto shared = [&](const std::vector<float>& of, size_t i, float& sum, int& count) {
        eachBeside(i, r.w, r.h, [&](size_t by, bool) {
            if (dark[by]) sum += of[by], ++count;
            else if (!r.m.theirs[by] && r.light[by] >= 0 && r.light[by] < kDark) sum += 1.0f, ++count;
        });
    };
    for (int pass = 0; pass < kFill; ++pass) {  // there and back over them
        for (size_t k = 0; k < shallow.size(); ++k) {
            const Shallow& at = shallow[pass % 2 ? shallow.size() - 1 - k : k];
            float sum = 0.0f;
            int count = 0;
            shared(keep, at.cell, sum, count);
            if (count) keep[at.cell] = 1.0f - (1.0f - at.held) * (1.0f - sum / float(count)) * kFillBack;
        }
    }
    std::vector<float> before = keep;
    for (int pass = 0; pass < kSmooth; ++pass) {
        for (const size_t i : cells) {
            float sum = before[i];
            int count = 1;
            shared(before, i, sum, count);
            keep[i] = sum / float(count);
        }
        for (const size_t i : cells) before[i] = keep[i];
    }
    nearring::Recoloured made;
    size_t given = 0;
    for (const size_t i : cells) {
        const int shade = int(std::lround(keep[i] * float(kShades)));
        if (shade >= kShades) continue;
        nearring::recolour(r.m.g, i, lighter(r.colour(i), float(shade) / float(kShades)), made), ++given;
    }
    return given;
}

struct Land {  // of a column in from an end: its cells' colours and makers' heights
    float colour[3] = {0.0f, 0.0f, 0.0f};
    float level = 0.0f;
    int cells = 0;
    void add(uint32_t of, float height) {
        for (int s = 0; s < 3; ++s) colour[s] += float((of >> (8 * s)) & 255u);
        level += height, ++cells;
    }
    void add(const Land& of) {
        for (int s = 0; s < 3; ++s) colour[s] += of.colour[s];
        level += of.level, cells += of.cells;
    }
    float channel(int s) const { return colour[s] / float(cells); }
    float light() const { return std::max({channel(0), channel(1), channel(2)}); }
    float height() const { return level / float(cells); }
};

// how far a cell has its light back from the black beside it, or from dark ground of ours: 0 .. 1
float offBlack(const Ring& r, size_t i) {
    const int x = int(i % size_t(r.w)), y = int(i / size_t(r.w));
    int off = kOffBlack + 1;
    for (int ny = std::max(y - kOffBlack, 0); ny <= std::min(y + kOffBlack, r.h - 1); ++ny)
        for (int nx = std::max(x - kOffBlack, 0); nx <= std::min(x + kOffBlack, r.w - 1); ++nx) {
            const size_t by = size_t(ny) * size_t(r.w) + size_t(nx);
            if (r.light[by] >= 0 && lightOf(r.colour(by)) <= (r.m.theirs[by] ? kBlack : kDark - 1))
                off = std::min(off, std::max(std::abs(nx - x), std::abs(ny - y)));
        }
    return eased(float(off - 1) / float(kOffBlack));
}

// one side of a piece's map: the colours its dim end is to have, the lighter by channel of those `want` has already
void lightEnd(const Ring& r, size_t piece, int side, std::map<size_t, uint32_t>& want) {
    const Piece& p = r.pieces[piece];
    const bool rows = side < 2;  // the south's and the north's; the west's and the east's
    const int along = rows ? p.width : p.height, deep = rows ? p.height : p.width;
    if (std::min(along, deep) < 2 * kBehindTo + kEndFirst) return;
    const auto ownAt = [&](int a, int d) {
        const size_t in = size_t(side % 2 ? deep - 1 - d : d);
        return rows ? in * size_t(p.width) + size_t(a) : size_t(a) * size_t(p.width) + in;
    };
    // the merged cell with that ground of its; none: another's there, none of the ground's, a pit's
    const auto cellAt = [&](size_t own) {
        const int x = int(own % size_t(p.width)) + p.x0, y = int(own / size_t(p.width)) + p.y0;
        if (x < 0 || y < 0 || x >= r.w || y >= r.h) return r.n;
        const size_t i = size_t(y) * size_t(r.w) + size_t(x);
        size_t at = 0;
        const bool its = r.m.owner[i] == int(piece) && r.pieceAt(i, at) && r.light[i] >= 0;
        return its && !r.pit[i] ? i : r.n;
    };
    const auto heightAt = [&](size_t own) { return middleOf((*p.makers)[own].data()); };
    std::vector<int> first(size_t(along), -1);
    std::vector<Land> land(first.size()), behind(first.size());
    for (int a = 0; a < along; ++a) {
        int& row = first[size_t(a)];
        for (int d = 0; d < kEndFirst && row < 0; ++d) {
            const uint8_t kind = (*p.kinds)[ownAt(a, d)];
            if (kind == kGround || kind == kLit) row = d;
        }
        Land of;
        for (int d = row + kBehind; row >= 0 && d < row + kBehindTo; ++d) {
            const size_t own = ownAt(a, d), i = cellAt(own);
            if (i < r.n && lightOf(r.colour(i)) == r.light[i]) of.add(r.colour(i), heightAt(own));  // no lit black
        }
        if (of.cells >= kBehindLeast) land[size_t(a)] = of;
    }
    std::vector<float> dip(first.size(), 0.0f);  // how much darker than the land behind it a column's end is
    for (int a = 0; a < along; ++a) {
        if (first[size_t(a)] < 0) continue;
        Land& of = behind[size_t(a)];  // a corner's: the land in from both its ends
        const int by = std::clamp(a, kBehind + kBeside, along - 1 - kBehind - kBeside);
        for (int b = by - kBeside; b <= by + kBeside; ++b) of.add(land[size_t(b)]);
        if (!of.cells) continue;
        float light = 0.0f, level = 0.0f;
        int told = 0;
        for (int d = first[size_t(a)]; d < first[size_t(a)] + kEndWhole && told < kEndTold; ++d) {
            const size_t own = ownAt(a, d), i = cellAt(own);
            if (i == r.n) continue;
            light += float(lightOf(r.colour(i))), level += heightAt(own), ++told;
        }
        if (told && level / float(told) - of.height() <= kEndLowest)
            dip[size_t(a)] = of.light() - light / float(told);
    }
    for (int from = 0, to = 0; from < along; from = to + 1) {
        int dark = 0;
        for (to = from; to < along && dip[size_t(to)] >= kDipLeast; ++to) dark += dip[size_t(to)] >= kDip ? 1 : 0;
        if (dark < kDipRun) continue;
        for (int a = from; a < to; ++a)
            for (int d = 0; d < kEndPast; ++d) {
                const size_t own = ownAt(a, first[size_t(a)] + d), i = cellAt(own);
                if (i == r.n || r.wet(i)) continue;
                const Land& of = behind[size_t(a)];
                const float low = (heightAt(own) - of.height() - kEndLow) / (kEndLowest - kEndLow);
                const float share = (1.0f - eased(float(d - kEndWhole) / float(kEndPast - kEndWhole))) *
                                    (1.0f - eased(low)) * offBlack(r, i);
                uint32_t& has = want.emplace(i, r.colour(i)).first->second;
                uint32_t lit = has & 0xFF000000u;
                for (int s = 0; s < 3; ++s) {
                    const float its = float((r.colour(i) >> (8 * s)) & 255u);
                    const auto v = uint32_t(std::lround(its + (of.channel(s) - its) * share));
                    lit |= std::max(v, (has >> (8 * s)) & 255u) << (8 * s);
                }
                has = lit;
            }
    }
}

// the dim laid along the neighbours' ends on level ground
size_t lightEnds(Ring& r) {
    std::map<size_t, uint32_t> want;
    for (size_t k = 0; k < r.pieces.size(); ++k) {
        const Piece& p = r.pieces[k];
        const size_t cells = p.width > 0 && p.height > 0 ? size_t(p.width) * size_t(p.height) : 0;
        if (!cells || !p.makers || p.makers->size() != cells || !p.kinds || p.kinds->size() != cells) continue;
        for (int side = 0; side < 4; ++side) lightEnd(r, k, side, want);
    }
    nearring::Recoloured made;
    size_t given = 0;
    for (const auto& [i, colour] : want)
        if (colour != r.colour(i)) nearring::recolour(r.m.g, i, colour, made), ++given;
    return given;
}

}  // namespace

std::vector<uint8_t> kindsOf(const gnd::Ground& g, const std::vector<uint8_t>& pits) {
    const std::vector<int16_t> lights = lightsOf(g);
    std::vector<uint8_t> out(g.cells.size(), kNothing);
    for (size_t i = 0; i < out.size(); ++i) {
        const int32_t top = g.cells[i].top;
        const int light = top >= 0 && size_t(top) < lights.size() ? lights[size_t(top)] : -1;
        if (i < pits.size() && pits[i]) out[i] = kPit;
        else if (light >= 0) out[i] = light > kDark ? kLit : kGround;
    }
    return out;
}

Told lighten(nearring::Merged& m, const std::vector<Piece>& pieces, const std::vector<float>& surface) {
    Told told;
    const size_t n = m.g.width > 0 && m.g.height > 0 ? size_t(m.g.width) * size_t(m.g.height) : 0;
    if (!n || m.g.cells.size() != n || m.owner.size() != n || m.theirs.size() != n || pieces.empty()) return told;
    Ring ring(m, pieces, surface);
    ring.level();
    const std::vector<Raised> raised = raisedOf(ring);
    told.raised = raised.size(), told.lightened = lightGorges(ring), told.ends = lightEnds(ring);
    paint(ring, raised);
    return told;
}

}  // namespace uagfx::ringblack
