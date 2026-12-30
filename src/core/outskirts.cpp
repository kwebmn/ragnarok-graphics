#include "core/outskirts.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "core/coasts.hpp"
#include "core/far_tiles.hpp"
#include "core/ground_colours.hpp"
#include "core/land_light.hpp"
#include "core/land_patches.hpp"
#include "core/land_pictures.hpp"
#include "core/sea_surface.hpp"

namespace uagfx::outskirts {
namespace {

constexpr float kHills = 14.0f, kMountains = 380.0f;  // units up
constexpr float kSkirt = 10.0f, kCurtain = 8.0f;      // units down
// 3.0.27-beta.53 (F107): the ground's rim over the land (core/land_rim) where its quads are as wide at the most - some
// 100 cells off our edges, about the 3D view's sight (to 190 cells off: 141k corners a map for 86k, by the census); and
// of 255, a light painted on the ground the eye takes for even
constexpr int kRimQuads = 2, kSameLight = 6;
// 3.0.27-beta.58 (F33; gef_fild13's north east from the air: the next maps' shores in teeth - their makers' cliffs
// have one a cell deep every four cells, and a quad's side from a high cliff to a shallow bed met the water's level
// up to its whole width off the shore): a side of 2 cells and more the water's line crosses has a corner of its own
// there (build's pointOn) - as far along as the true land lies dry, the mean over the lines beside it within
// kShoreAcross cells, the outer ones at half (a tooth every four cells: no change), no nearer to its ends than
// kShoreEnd of it. The census of the 180 rings: the line drawn 0.90 of a cell off the true one on the mean -> 0.47,
// 29 % of it over a cell off -> 14 %, for 1.5 % of the land's triangles. And no side falls more than kShoreFall a
// cell down to it: a point close by a high corner made an upright wall (moc_fild03's ring: 237 a cell)
constexpr int kShoreAcross = 2;
constexpr float kShoreEnd = 0.04f, kShoreFall = 60.0f;
// 3.0.27-beta.54 (nif_fild01, ama_fild01: from the crest at the map's edge 330 down to the sea's bed within 8 cells -
// up to 60 a cell, an upright wall): the bank past the edge kBankLeast cells wide, a high edge's wider - as many as it
// falls by kBankSlope a cell -, kBankMost at the most
constexpr float kBankLeast = 8.0f, kBankMost = 24.0f, kBankSlope = 12.0f;
constexpr float kSeaShare = 0.25f;  // 3.0.20-beta.31: the edge's corners under the water a sea's map has
// 3.0.27-beta.46: a sea's map's run of the edge's corners with as many of them half wet at the most - a river's or a
// lake's end, not the sea (10 units a corner; 77 maps: 60 runs under it, the next up from 13)
constexpr size_t kRiverMost = 8;
constexpr float kBedOwn = 4.0f;  // 3.0.27-beta.58: the cells past a wet edge its own bed's bumps go on for
constexpr size_t kPieceMost = 64;  // 3.0.27-beta.53: Plan::pieces
// 3.0.27-beta.38 (F32): land past the ring this much over our water in a hole of the sheet eased to the ring as dry
// land (none at the water's level)
constexpr float kLandOver = 8.0f;
// 3.0.27-beta.59 (F144): the cells within which land kBeachOver and more over a neighbour's water goes down to its bed
constexpr float kBeach = 3.0f, kBeachOver = 24.0f;
constexpr float kUnderWhole = 2.0f;  // 3.0.27-beta.58: and land this far under the sea past it is wholly its bed
constexpr float kRunBed = 15.0f;  // 3.0.27-beta.59: a next map's river's bed under it down to the sea, at the most
constexpr float kShelf = 6.0f;       // 3.0.27-beta.58: the cells our deep bed goes down from the ring's shallow one in
// 3.0.27-beta.59 (F128): the level the land far off lies at (Plan::levels), told at every kLevelStep-th corner: the
// mean of the dry ground there, kLevelLeast of its cells (every other one asked) at the least, else a sheet between
// those that have it, kLevelSweeps over it
constexpr int kLevelStep = 8, kLevelLeast = 4, kLevelSweeps = 240;
// 3.0.27-beta.58 (F119): the bank between the sea and a lower river or land by the ring's or a next map's edge - up
// out of it within kRingEase cells, kCrestOver units over the sea as many cells on as three of the quads there are
// wide and kCrestLeast more (a crest a wide quad's corners don't step over), then down to the bed within two of them,
// kBankLeast at the least; the sea left out from its edge to the crest's middle, in blocks of kCrestBlock cells
// (boxes, not a stair of its cells). Lower: by kLowBy units. An edge (its corners within two cells of another in one
// run) no more than kShoreMost lower gets none: the sea comes down to it, by dry ground kShoreUnder under it; asked
// kShoreRounds times at the most, each by the sea as the one before left it. And none by a hollow no sea reaches
// (ra_fild09's south, a dam 180 high along the whole edge, the sea itself 100 cells on past the hills): the land
// under the sea's level from such an edge on, every kCrestBlock-th corner of it, no corner of the sea's bed among it
// - the sheet not laid there, the land as it is (Plan::hollowBy)
constexpr float kCrestOver = 4.0f, kLowBy = 1.5f, kCrestLeast = 4.0f;
constexpr float kShoreMost = 24.0f, kShoreUnder = 0.5f;
constexpr int kCrestBlock = 4, kShoreRounds = 3;
constexpr float kBankRise = 1.5f;  // 3.0.27-beta.59 (F134): Plan::bankLack's cells up from any other edge
constexpr int kRimMost = 3, kRimLeak = 3;  // 3.0.27-beta.59 (F141): Plan::layRim's cells
constexpr float kRimLevel = 0.05f;
constexpr float kNoneLow = 1.0e9f;
constexpr float kSeaOff = 0.75f;  // 3.0.27-beta.58: how far off its surface the sea's drawn tiles may lie (units)
constexpr float kSeaSlit = 0.02f;  // 3.0.27-beta.58: and their sides beside another water off that water's corners
// 3.0.27-beta.45: the land's pictures - round a place of the edge its cells counted in windows of kWindow cells each
// way, twice as wide at each level, as wide as the land's place lies off; its place shifted by a noise of so many
// cells' waves, by half its distance off and no more than kPictureWander cells - no straight line out where two
// pictures meet
constexpr int kPictureLevels = 6;
constexpr float kPictureWander = 10.0f, kPictureWave = 14.0f;
// 3.0.27-beta.63 (F155): the capes past the edges up to so much over the sea, so many cells in from their shores; the
// bays' shores over as many cells to each side
constexpr float kCapeHigh = 9.0f, kBayBank = 5.0f;
// 3.0.27-beta.62 (F152; gef_fild06, glast_01, ein_fild08 from above: two lands' border straight to the horizon but
// for its small teeth): and far off in slow bends, by a quarter of the way off, no more than kPictureSwayMost cells
constexpr float kPictureSway = 0.25f, kPictureSwayMost = 40.0f, kPictureSwayWave = 72.0f;
// the ground's cells this far in from its edge at the most counted: a town's paving inside its meadow is none of the
// land's (prontera, geffen)
constexpr int kPictureDeep = 2 * 6;
// 3.0.27-beta.46 (cmd_fild08's north slope, Hugel's north plain: hard steps where one of the land's pictures gave way
// to another): the pictures at a corner of the land - how much of each round it, a tent kMixReach cells each way (or
// as far as the quads there are wide), asked every half a quad's cells; a share under kMixLeast left out, kMixMost
// pictures at the most
constexpr int kMixReach = 4, kMixMost = 4;
constexpr float kMixLeast = 1.0f / 32.0f;
constexpr float kMixFar = 0.15f;  // 3.0.27-beta.62 (F152): the land's own far off - so much of the way off the ground
// the next maps' own picture (Options::farTile's, farTexture) among the .gnd's texture numbers: after them all
constexpr int16_t kNextMaps = 32767;
constexpr int16_t kNoPicture = -1, kNotAsked = -2;
// a neighbour's corner so far off the side of a wide quad beside it: that quad drawn cell by cell
constexpr float kRingOff = 0.25f;
// how far off the ground (cells) a chunk's quads are 1, 2, 4, 8, 16 cells wide from (quadStepOf)
constexpr float kStepFrom[] = {0.0f, 32.0f, 96.0f, 192.0f, 288.0f};
constexpr int kSteps = int(sizeof kStepFrom / sizeof kStepFrom[0]);
static_assert(1 << (kSteps - 1) == kQuadMost);
constexpr int kBand = 6;            // 3.0.20-beta.42: the map's outer band of cells ...
constexpr float kHung = 0.9f;       // ... so much of it open: a map its makers hung in the sky (yuno, gonryun)

enum class Drawn { kWhole, kCells, kNot };  // how a quad of the land's is (Plan::drawnOf)

float hash2(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 0x8DA6B343u ^ uint32_t(y) * 0xD8163841u ^ (seed + 0x9E3779B9u) * 0xCB1AB31Fu;
    h ^= h >> 13;
    h *= 0x5BD1E995u;
    h ^= h >> 15;
    return float(h & 0xFFFFFFu) / 16777216.0f;
}

float smooth01(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float smoothBetween(float a, float b, float x) { return smooth01((x - a) / (b - a)); }

float valueNoise(float x, float y, uint32_t seed) {
    const float fx0 = std::floor(x), fy0 = std::floor(y);
    const int ix = int(fx0), iy = int(fy0);
    const float fx = smooth01(x - fx0), fy = smooth01(y - fy0);
    const float a = hash2(ix, iy, seed), b = hash2(ix + 1, iy, seed), c = hash2(ix, iy + 1, seed),
                d = hash2(ix + 1, iy + 1, seed);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

float fbm(float x, float y, uint32_t seed) {  // 0-1
    float sum = 0.0f, amp = 1.0f, total = 0.0f, f = 1.0f;
    for (int k = 0; k < 4; ++k, amp *= 0.5f, f *= 2.0f) {
        sum += amp * valueNoise(x * f, y * f, seed + uint32_t(k) * 101u);
        total += amp;
    }
    return sum / total;
}

float ridged(float x, float y, uint32_t seed) {  // 0-1, sharp ridges
    float sum = 0.0f, amp = 1.0f, total = 0.0f, f = 1.0f;
    for (int k = 0; k < 4; ++k, amp *= 0.5f, f *= 2.0f) {
        const float n = 1.0f - std::fabs(2.0f * valueNoise(x * f, y * f, seed + uint32_t(k) * 211u) - 1.0f);
        sum += amp * n * n;
        total += amp;
    }
    return sum / total;
}

// What the ground is at a corner of its edge: the corners' height there, its window's mean height, the share of the
// window's cells under the water, its most common texture
struct EdgePoint {
    float exact = 0.0f, smooth = 0.0f, wet = 0.0f;
    int texture = -1;
    // 3.0.25-beta.33 (hugel's rim): the light of the window's cells under the water as the game draws them - their
    // lightmaps' brightness by their surfaces' colour, a filler's picture black (0-1); -1 none under it
    float bed = -1.0f;
};

// 3.0.20-beta.42 (the audit of the horizon): the land's plan. Beta.30's land began at the map's rectangle - but most
// maps keep one to three rings of cells without a top round their ground, and between the ground and the land lay a
// trench of nothing. The plan: which cells are the ground's (a top), which open ones the land fills (all past the
// rectangle, within it those reached from outside through open cells - a hole the ground closes round is the map's
// own), and for every corner as far as the land goes the nearest corner of the ground and how far it is (cells) - the
// land's heights, pictures and colours go by that corner, as beta.30's went by the rectangle's edge
// a cell none of whose corners lie under the map's water (up along -y: under it greater)
bool dryCell(const gnd::Cell& c, const Options& o) {
    if (!o.water) return true;
    for (const float h : c.h)
        if (h > o.waterLevel) return false;
    return true;
}

// 3.0.27-beta.46: the pictures showing at a corner of the land, in their order, each one's share - their sum 1 (none
// known: n 0)
struct Mix {
    static constexpr int kMost = 2 * kMixMost;  // between two corners: theirs together
    int n = 0;
    int16_t of[kMost] = {};
    float share[kMost] = {};
    float shareOf(int16_t picture) const {
        for (int k = 0; k < n; ++k)
            if (of[k] == picture) return share[k];
        return 0.0f;
    }
};
// pictures counted together: `most` of the greatest, none under `least` of the whole, their sum 1
struct Tally {
    int n = 0;
    int16_t of[32] = {};
    float by[32] = {};
    void add(int16_t picture, float weight) {
        if (picture < 0 || weight <= 0.0f) return;
        int k = 0;
        while (k < n && of[k] != picture) ++k;
        if (k == n) {
            if (n == int(sizeof of / sizeof of[0])) return;
            of[n++] = picture;
        }
        by[k] += weight;
    }
    void add(const Mix& m, float weight) {
        for (int k = 0; k < m.n; ++k) add(m.of[k], m.share[k] * weight);
    }
    Mix mix(int most, float least) {
        Mix out;
        float sum = 0.0f;
        for (int k = 0; k < n; ++k) sum += by[k];
        while (n > 0) {  // the least taken out, one at a time
            int low = 0;
            for (int k = 1; k < n; ++k)
                if (by[k] < by[low] || (by[k] == by[low] && of[k] > of[low])) low = k;
            if (n <= most && by[low] >= least * sum) break;
            --n;
            of[low] = of[n], by[low] = by[n];
        }
        sum = 0.0f;
        for (int k = 0; k < n; ++k) sum += by[k];
        while (n > 0) {  // in their order
            int first = 0;
            for (int k = 1; k < n; ++k)
                if (of[k] < of[first]) first = k;
            out.of[out.n] = of[first], out.share[out.n++] = by[first] / sum;
            --n;
            of[first] = of[n], by[first] = by[n];
        }
        return out;
    }
};

// a cell of the ground the land takes: the makers' filler's, 3.0.27-beta.50: a chasm's way out their frame shut
bool landCell(const gnd::Ground& g, const Options& o, int x, int y) {
    if (fillerCell(g, o, x, y)) return true;
    if (x < 0 || y < 0 || x >= g.width || y >= g.height) return false;
    const size_t at = size_t(y) * size_t(g.width) + size_t(x);
    return at < g.cells.size() && g.cells[at].top >= 0 && shutCell(o, at);
}

bool lidded(const Options& o, size_t at) { return o.lids && at < o.lids->size() && (*o.lids)[at] != 0; }

// 3.0.27-beta.70 (F167): a place's answer worked out when first asked for and kept, asked for by several threads at
// once - each that finds none works out the very same
template <typename T>
T keptAt(const T& place) {
    T its;
    __atomic_load(&place, &its, __ATOMIC_RELAXED);
    return its;
}
template <typename T>
T keepAt(T& place, T its) {
    __atomic_store(&place, &its, __ATOMIC_RELAXED);
    return its;
}

}  // namespace

// (of this file alone, but for whoever keeps one made: planOf)
class Plan {
public:
    Plan(const gnd::Ground& g, const Options& o) : g_(g), o_(o), w_(g.width), h_(g.height) {
        r_ = ((std::max(o.ring, 0) + kChunkCells - 1) / kChunkCells) * kChunkCells + 2 * kChunkCells;
        side_ = w_ + 2 * r_ + 1;
        rows_ = h_ + 2 * r_ + 1;
        // the maps' filler round their edges (BACKSIDE.BMP, BLACK.BMP): never the outskirts' picture; 3.0.20-beta.48
        // its cells the land's own (top() takes them for open)
        backside_.resize(g.textures.size(), false);
        for (size_t t = 0; t < g.textures.size(); ++t) backside_[t] = fillerTexture(g.textures[t]);
        filler_.assign(size_t(w_) * size_t(h_), 0);
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x)
                filler_[size_t(y) * size_t(w_) + size_t(x)] =
                    landCell(g, o, x, y) || lidded(o, size_t(y) * size_t(w_) + size_t(x)) ? 1 : 0;
        // the open cells reached from outside, and the outer band's share of open ones
        out_.assign(size_t(w_) * size_t(h_), 0);
        std::vector<int> stack;
        size_t band = 0, bandOpen = 0;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const bool open = !top(x, y);
                // hung in the sky by the cells with no top at all - a ring of filler is no sky
                if (x < kBand || y < kBand || x >= w_ - kBand || y >= h_ - kBand)
                    ++band, bandOpen += topped(x, y) ? 0 : 1;
                if (open && (x == 0 || y == 0 || x == w_ - 1 || y == h_ - 1)) {
                    out_[size_t(y) * size_t(w_) + size_t(x)] = 1;
                    stack.push_back(y * w_ + x);
                }
            }
        hung_ = band > 0 && float(bandOpen) >= kHung * float(band);
        while (!stack.empty()) {
            const int at = stack.back();
            stack.pop_back();
            const int x = at % w_, y = at / w_;
            const int nx[4] = {x - 1, x + 1, x, x}, ny[4] = {y, y, y - 1, y + 1};
            for (int k = 0; k < 4; ++k) {
                if (nx[k] < 0 || ny[k] < 0 || nx[k] >= w_ || ny[k] >= h_ || top(nx[k], ny[k])) continue;
                uint8_t& seen = out_[size_t(ny[k]) * size_t(w_) + size_t(nx[k])];
                if (seen) continue;
                seen = 1;
                stack.push_back(ny[k] * w_ + nx[k]);
            }
        }
        // 3.0.20-beta.48: a filler's cell the land's wherever it lies - one the ground closes round too
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x)
                if (topped(x, y) && !top(x, y)) out_[size_t(y) * size_t(w_) + size_t(x)] = 1;
        // every corner's nearest corner of the ground: the way to it (cells), two sweeps over the corners
        // (8SSEDT); a corner of the ground itself 0, 0
        way_.assign(size_t(side_) * size_t(rows_) * 2, kFar);
        const std::vector<uint8_t> apart = pieces();
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                if (!top(x, y) || (!apart.empty() && apart[size_t(y) * size_t(w_) + size_t(x)])) continue;
                any_ = true;
                for (int k = 0; k < 4; ++k) {
                    int16_t* v = wayAt(x + (k & 1), y + (k >> 1));
                    v[0] = v[1] = 0;
                }
            }
        if (!any_) return;
        const auto take = [&](int16_t* p, int i, int j, int oi, int oj) {
            const int ni = i + oi, nj = j + oj;
            if (ni < -r_ || nj < -r_ || ni > w_ + r_ || nj > h_ + r_) return;
            const int16_t* n = wayAt(ni, nj);
            if (n[0] == kFar) return;
            const int dx = n[0] + oi, dy = n[1] + oj;
            if (p[0] == kFar || dx * dx + dy * dy < int(p[0]) * p[0] + int(p[1]) * p[1])
                p[0] = int16_t(dx), p[1] = int16_t(dy);
        };
        for (int j = -r_; j <= h_ + r_; ++j) {
            for (int i = -r_; i <= w_ + r_; ++i) {
                int16_t* p = wayAt(i, j);
                take(p, i, j, -1, 0), take(p, i, j, 0, -1), take(p, i, j, -1, -1), take(p, i, j, 1, -1);
            }
            for (int i = w_ + r_; i >= -r_; --i) take(wayAt(i, j), i, j, 1, 0);
        }
        for (int j = h_ + r_; j >= -r_; --j) {
            for (int i = w_ + r_; i >= -r_; --i) {
                int16_t* p = wayAt(i, j);
                take(p, i, j, 1, 0), take(p, i, j, 0, 1), take(p, i, j, 1, 1), take(p, i, j, -1, 1);
            }
            for (int i = -r_; i <= w_ + r_; ++i) take(wayAt(i, j), i, j, -1, 0);
        }
        heights_.assign(size_t(side_) * size_t(rows_), kUnset);
        if (o.holeSea) holes_.assign(heights_.size(), std::nanf(""));
        cellPictures_.assign(heights_.size(), kNotAsked);
        landPictures_.assign(heights_.size(), kNotAsked);
        edges_.assign(size_t(w_ + 1) * size_t(h_ + 1), EdgePoint{});
        edgeMade_.assign(edges_.size(), kNotMade);
        // a corner of the ground: its cells' own heights there (their mean where they meet at a step)
        exact_.assign(size_t(w_ + 1) * size_t(h_ + 1), 0.0f);
        for (int j = 0; j <= h_; ++j)
            for (int i = 0; i <= w_; ++i) {
                double sum = 0.0;
                int n = 0;
                for (int y = j - 1; y <= j; ++y)
                    for (int x = i - 1; x <= i; ++x)
                        if (const gnd::Cell* c = top(x, y)) sum += c->h[(i - x) + 2 * (j - y)], ++n;
                if (n) exact_[size_t(j) * size_t(w_ + 1) + size_t(i)] = float(sum / n);
            }
        // a texture's cells a picture: the mean over its cells
        std::map<int, std::pair<double, int>> spans;
        std::map<int, size_t> uses;  // 3.0.24-beta.94: the map's most common picture but the filler's
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const gnd::Cell* c = top(x, y);
                if (!c) continue;
                const gnd::Surface& s = g.surfaces[size_t(c->top)];
                if (s.texture >= 0 && (size_t(s.texture) >= backside_.size() || !backside_[size_t(s.texture)]))
                    ++uses[s.texture];
                const float span = 0.5f * (std::fabs(s.u[1] - s.u[0]) + std::fabs(s.v[2] - s.v[0]));
                if (span <= 0.0f) continue;
                spans[s.texture].first += span;
                ++spans[s.texture].second;
            }
        for (const auto& t : spans)
            spanOf_[t.first] = std::clamp(float(t.second.first / t.second.second), 0.0625f, 1.0f);
        size_t most = 0;
        for (const auto& u : uses)
            if (u.second > most) most = u.second, common_ = u.first;
        countPictures();  // 3.0.27-beta.45
        // the ground's edge: its corners that are an open cell's the land fills too. 3.0.20-beta.31: a sea's map - a
        // quarter of them under the water at least (alberta 0.29, comodo 0.38, izlude 0.91); a river's or a lake's
        // at the edge (prt_fild08 0.17, pay_fild01 0.13) no sea: the edge all dry
        std::vector<uint32_t> rim;
        for (int j = 0; j <= h_; ++j)
            for (int i = 0; i <= w_; ++i) {
                const int16_t* v = wayAt(i, j);
                if (v[0] != 0 || v[1] != 0) continue;
                if (covered(i - 1, j - 1) || covered(i, j - 1) || covered(i - 1, j) || covered(i, j))
                    rim.push_back(uint32_t(j) * uint32_t(w_ + 1) + uint32_t(i));
            }
        size_t wet = 0;
        for (const uint32_t c : rim) {
            EdgePoint& e = edges_[c];
            e = make(int(c % uint32_t(w_ + 1)), int(c / uint32_t(w_ + 1)));
            edgeMade_[c] = kMade;
            wet += e.wet >= 0.5f ? 1 : 0;
        }
        wetShare_ = rim.empty() ? 0.0f : float(wet) / float(rim.size());
        sea_ = o.water && wetShare_ >= kSeaShare;
        if (sea_) dryRivers(rim);
        double sum = 0.0;  // the dry corners' - the land far off never sinks under the water
        size_t dry = 0;
        for (const uint32_t c : rim) {
            EdgePoint& e = edges_[c];
            if (!sea_) e.wet = 0.0f;
            if (e.wet < 0.5f) sum += e.smooth, ++dry;
        }
        if (!dry)
            for (const uint32_t c : rim) sum += edges_[c].smooth, ++dry;
        meanHeight = dry ? float(sum / double(dry)) : 0.0f;
        if (o.ringHeight && o.covered) levels();  // 3.0.27-beta.59
        settle();
        if (o.ringHeight && o.covered) ringEase();  // 3.0.24-beta.93
        nextCorners();
        if (o.ringWater && framed()) meetTheSeas();  // 3.0.27-beta.58
        if (o.coasts && framed()) tellCoasts();      // 3.0.27-beta.63: by its level there
        runDown();  // 3.0.27-beta.59
        if (meets_) layRim();
        std::vector<uint8_t>().swap(next_);
    }

    // whether the sea's frame is made at all; 3.0.24-beta.69 (Q3): or a hole of the sheet by a sea's map round it
    bool framed() const { return o_.water && any_ && !hung_ && (sea_ || o_.seaHoles); }

    // 3.0.27-beta.58 (F119): the sea's surface past the edges (core/sea_surface) - held where our own water, the
    // ring's and the next maps' end by it -, and how far each corner lies from an edge standing lower than it (the
    // ring's ground or its river's surface, a next map's, our own)
    void meetTheSeas() {
        std::vector<uint8_t>& whose = whose_;
        whose.assign(size_t(side_ - 1) * size_t(rows_ - 1), kLand);
        const auto cell = [&](int x, int y) { return size_t(y + r_) * size_t(side_ - 1) + size_t(x + r_); };
        const auto wetAt = [](const FarPoint& p) { return p.share > 0.0f && std::isfinite(p.water); };
        const std::vector<uint8_t>& next = next_;
        for (int y = -r_; y < h_ + r_; ++y)
            for (int x = -r_; x < w_ + r_; ++x) {
                if (!covered(x, y) || lidOn(x, y)) whose[cell(x, y)] = kOurs;
                else if (o_.covered && o_.covered(x, y)) whose[cell(x, y)] = kRings;
            }
        const std::vector<float> over = waterOver();  // 3.0.27-beta.63
        for (size_t c = 0; !next.empty() && c < whose.size(); ++c) {
            if (whose[c] != kLand) continue;
            const std::array<size_t, 4> k = cornersOf(c);
            const int all = next[k[0]] & next[k[1]] & next[k[2]] & next[k[3]];
            const int any = next[k[0]] | next[k[1]] | next[k[2]] | next[k[3]];
            // all four the one or the other; their land laid down under the ring's water the sea's but under their own
            if ((all & 3) && (!(any & 32) || std::isfinite(over[c]))) whose[c] = kNext;
        }
        std::vector<Edge> edges;
        std::vector<seasurface::End> ends;
        const auto shownAt = [](float ground, float water) { return ground > water ? water : ground; };  // up is -y
        FarPoint p;
        for (int y = -r_; y < h_ + r_; ++y)
            for (int x = -r_; x < w_ + r_; ++x) {
                const uint8_t of = whose[cell(x, y)];
                if (of == kLand) continue;
                for (int d = 0; d < 4; ++d) {
                    const int nx = x + (d == 0) - (d == 1), ny = y + (d == 2) - (d == 3);
                    if (nx < -r_ || ny < -r_ || nx >= w_ + r_ || ny >= h_ + r_) continue;
                    if (whose[cell(nx, ny)] != kLand) continue;
                    for (int e = 0; e < 2; ++e) {  // the side's two corners
                        const int k = d < 2 ? (d == 0 ? 1 : 0) + 2 * e : (d == 2 ? 2 : 0) + e;
                        const int i = x + (k & 1), j = y + (k >> 1);
                        float ground = 0.0f, water = std::nanf("");
                        bool sea = false;
                        if (of == kRings) {
                            ground = ringsAt(x, y, i, j);
                            water = o_.ringWater(x, y, k, sea);
                        } else if (of == kNext) {
                            if (!o_.farGround(i, j, p)) continue;
                            ground = p.height, sea = p.sea;
                            if (wetAt(p)) water = p.water;
                            else if (p.sunk) water = over[cell(x, y)];
                        } else {
                            // our own; a lid's as the ring has it, the water over it ours
                            const bool lid = lidOn(x, y) && o_.ringHeight;
                            ground = lid ? ringsAt(x, y, i, j) : exact_[size_t(j) * size_t(w_ + 1) + size_t(i)];
                            if (lid) water = o_.ringWater(x, y, k, sea);
                            else if (ground > o_.waterLevel) water = o_.waterLevel;
                            sea = sea_;
                        }
                        if (std::isfinite(water)) ends.push_back({i, j, water, sea});
                        // (the ring's height of a cell under its water is that water's)
                        if (std::isfinite(ground))
                            edges.push_back({i, j, shownAt(ground, water), ground > water - 0.01f});
                    }
                }
            }
        surface_ = seasurface::over(w_, h_, r_, ends, o_.waterLevel);
        meets_ = true;
        // the edges' corners lower than it, those within two cells of another in one run: down to a run nowhere over
        // kShoreMost lower the sea comes itself, a further one gets a bank - told anew where the sea has come down by
        // the others; none of a hollow no sea reaches
        std::vector<Edge> run, banks;
        for (int round = 0; round < kShoreRounds; ++round) {
            meetAt(ends);
            std::map<std::pair<int, int>, Edge> low;
            for (const Edge& e : edges)
                if (e.shown > surface_.at(e.x, e.y) + kLowBy) {
                    Edge& kept = low.emplace(std::pair{e.x, e.y}, e).first->second;
                    if (e.shown > kept.shown) kept = e;
                }
            banks.clear();
            const size_t before = ends.size();
            while (!low.empty()) {
                run.assign(1, low.begin()->second);
                low.erase(low.begin());
                float most = 0.0f;
                for (size_t k = 0; k < run.size(); ++k) {
                    const Edge at = run[k];
                    most = std::max(most, at.shown - surface_.at(at.x, at.y));
                    for (int d = 0; d < 25; ++d) {
                        const auto it = low.find({at.x + d % 5 - 2, at.y + d / 5 - 2});
                        if (it != low.end()) run.push_back(it->second), low.erase(it);
                    }
                }
                if (hollowBy(run)) continue;
                if (most > kShoreMost) {
                    banks.insert(banks.end(), run.begin(), run.end());
                    continue;
                }
                for (const Edge& e : run)
                    ends.push_back({e.x, e.y, e.shown + (e.wet ? 0.0f : kShoreUnder), false, true});
            }
            if (ends.size() == before) break;
            seaStats_.shores += ends.size() - before;
            surface_ = seasurface::over(w_, h_, r_, ends, o_.waterLevel);
        }
        layHollows();
        seaStats_.held = surface_.held, seaStats_.mouths = surface_.mouths;
        seaStats_.highest = seaStats_.lowest = seaAt(0, 0);
        for (const seasurface::End& e : ends) {
            const float at = surface_.at(e.x, e.y);
            seaStats_.highest = std::min(seaStats_.highest, at), seaStats_.lowest = std::max(seaStats_.lowest, at);
        }
        std::vector<float>& off = lowOff_;
        for (const Edge& e : banks) {
            if (!(e.shown > surface_.at(e.x, e.y) + kLowBy)) continue;
            if (off.empty()) off.assign(size_t(side_) * size_t(rows_), kNoneLow);
            off[size_t(e.y + r_) * size_t(side_) + size_t(e.x + r_)] = 0.0f;
            ++seaStats_.low;
        }
        if (off.empty()) return;
        met_.assign(size_t(side_) * size_t(rows_), 0);
        for (const seasurface::End& e : ends)
            if (!e.shore && std::fabs(surface_.at(e.x, e.y) - e.level) < kRimLevel)
                met_[size_t(e.y + r_) * size_t(side_) + size_t(e.x + r_)] = 1;
        const float kDiag = 1.41421356f;  // chamfer, two sweeps
        const size_t row = size_t(side_);
        for (size_t j = 0; j < size_t(rows_); ++j)
            for (size_t i = 0; i < row; ++i) {
                float& v = off[j * row + i];
                if (i > 0) v = std::min(v, off[j * row + i - 1] + 1.0f);
                if (j == 0) continue;
                const float* above = &off[(j - 1) * row + i];
                v = std::min(v, above[0] + 1.0f);
                if (i > 0) v = std::min(v, above[-1] + kDiag);
                if (i + 1 < row) v = std::min(v, above[1] + kDiag);
            }
        for (size_t j = size_t(rows_); j-- > 0;)
            for (size_t i = row; i-- > 0;) {
                float& v = off[j * row + i];
                if (i + 1 < row) v = std::min(v, off[j * row + i + 1] + 1.0f);
                if (j + 1 >= size_t(rows_)) continue;
                const float* under = &off[(j + 1) * row + i];
                v = std::min(v, under[0] + 1.0f);
                if (i > 0) v = std::min(v, under[-1] + kDiag);
                if (i + 1 < row) v = std::min(v, under[1] + kDiag);
            }
    }
    // the height of the ring's edge at a corner of a cell by it: the land's there (ringEase)
    float ringsAt(int x, int y, int i, int j) const {
        const float own = o_.ringEdge ? o_.ringEdge(i, j) : std::nanf("");
        return std::isfinite(own) || !o_.ringHeight ? own : o_.ringHeight(x, y);
    }
    // a cell of ours the near ring draws a lid over
    bool lidOn(int x, int y) const {
        return x >= 0 && y >= 0 && x < w_ && y < h_ && lidded(o_, size_t(y) * size_t(w_) + size_t(x));
    }
    const SeaStats& seaStats() const { return seaStats_; }
    // the next maps' corners (next_)
    void nextCorners() {
        if (!o_.farGround) return;
        next_.assign(size_t(side_) * size_t(rows_), 0);
        size_t at = 0;
        for (int y = -r_; y <= h_ + r_; ++y)
            for (int x = -r_; x <= w_ + r_; ++x, ++at) {
                FarPoint p;
                const bool theirs = o_.farGround(x, y, p), wet = std::isfinite(p.water);
                next_[at] = uint8_t((theirs && p.share > 0.99f ? 1 : 0) | (theirs && p.share > 0.0f && wet ? 2 : 0) |
                                    (wet ? 4 : 0) | (p.dried ? 8 : 0) | (p.share < 0.5f ? 16 : 0) |
                                    (p.sunk ? 32 : 0) | (theirs && p.share > 0.0f ? 64 : 0));
            }
    }
    // a cell's corners among next_'s, `c` its place among whose_'s
    std::array<size_t, 4> cornersOf(size_t c) const {
        const size_t across = size_t(side_ - 1), at = c / across * size_t(side_) + c % across;
        return {at, at + 1, at + size_t(side_), at + size_t(side_) + 1};
    }
    // 3.0.27-beta.63 (pay_fild05 looking east past alberta: a green plain with a ruled shore in the sea, a dry pit 36
    // under its level behind it): how high the next maps' own water stands on the cells it goes on over their dry land
    // laid down under the ring's (farshore::grow), NaN where none; the rest of that land is the sea's. Empty: none laid
    std::vector<float> waterOver() const {
        std::vector<float> over;
        if (std::none_of(next_.begin(), next_.end(), [](uint8_t n) { return (n & 32) != 0; })) return over;
        over.assign(whose_.size(), std::nanf(""));
        const int across = side_ - 1, down = rows_ - 1;
        struct Front {
            size_t cell;
            std::array<int, 4> box;  // the water's own map's: no further
        };
        std::vector<Front> now, on;
        FarPoint p;
        const auto told = [&](size_t k) -> const FarPoint& {
            p = {};
            o_.farGround(int(k % size_t(side_)) - r_, int(k / size_t(side_)) - r_, p);
            return p;
        };
        const auto dried = [&](size_t c) {  // FarGround::leftDry
            for (const size_t k : cornersOf(c))
                if (next_[k] & 8) return true;
            return false;
        };
        for (size_t c = 0; c < over.size(); ++c) {
            const std::array<size_t, 4> k = cornersOf(c);  // a cell of its own water has it at all four
            if (whose_[c] != kLand || !(next_[k[0]] & next_[k[1]] & next_[k[2]] & next_[k[3]] & 4)) continue;
            over[c] = told(k[0]).water;
            now.push_back({c, p.box});
        }
        // two cells less than theirs goes: it stops at the sheet, no cell is left between the two
        for (int step = 0; step < kQuadMost - 2 && !now.empty(); ++step, now.swap(on)) {
            on.clear();
            for (const auto& [c, box] : now)
                for (int d = 0; d < 9; ++d) {
                    const int x = int(c % size_t(across)) - 1 + d % 3, y = int(c / size_t(across)) - 1 + d / 3;
                    if (x < std::max(box[0] + r_, 0) || y < std::max(box[1] + r_, 0) ||
                        x >= std::min(box[2] + r_, across) || y >= std::min(box[3] + r_, down))
                        continue;
                    const size_t q = size_t(y) * size_t(across) + size_t(x);
                    if (whose_[q] != kLand || std::isfinite(over[q]) || dried(q)) continue;
                    bool under = false;  // it, at a corner of that land (up is -y)
                    for (const size_t k : cornersOf(q)) under = under || ((next_[k] & 32) && told(k).height > over[c]);
                    if (under) over[q] = over[c], on.push_back({q, box});
                }
        }
        return over;
    }
    // 3.0.27-beta.59 (F137): the next maps' waters down to where they end (Runs), their beds under them (runBed_): at
    // their level, by the ring's edge as far under it as their ground was laid down there, no lower than the ring's
    // own water; from an end lower than that up to it within kRunOut cells of water, the nearest end's, eight ways.
    // Their ends: the sheet where it is seen beside them - by the land drawn under its level, and on over their own
    // bed under it in the outer half of its way there (nearring::kFarEase; as far across the whole of a river); the
    // ring's water; else the land drawn there, just under it
    void runDown() {
        const size_t row = size_t(side_), n = next_.size();
        const float kNone = std::nanf("");
        struct Water {
            uint32_t at;
            float level, base;  // its own level; that gone down with its ground by the ring's edge
            float depth;        // of its own ground under it, less than 0 a bank's
        };
        std::vector<Water> waters;
        std::vector<int32_t> of;  // each corner's among them, -1 none
        const auto placeOf = [&](size_t k, int& i, int& j) { i = int(k % row) - r_, j = int(k / row) - r_; };
        const auto round = [&](size_t k, const auto& each) {
            const int i = int(k % row), j = int(k / row);
            for (int d = 0; d < 9; ++d) {
                const int x = i - 1 + d % 3, y = j - 1 + d / 3;
                if (d == 4 || x < 0 || y < 0 || x >= side_ || y >= rows_) continue;
                each(size_t(y) * row + size_t(x), d % 2 ? 1.0f : 1.41421356f);
            }
        };
        std::vector<float> moved;  // how far each one's ground was laid down
        for (size_t k = 0; k < n; ++k) {
            if (!(next_[k] & 4)) continue;
            int i = 0, j = 0;
            placeOf(k, i, j);
            FarPoint p;
            o_.farGround(i, j, p);
            if (of.empty()) of.assign(n, -1);
            of[k] = int32_t(waters.size());
            waters.push_back({uint32_t(k), p.water, p.water, p.height - p.moved - p.water});
            moved.push_back(std::max(p.moved, 0.0f));
        }
        if (waters.empty()) return;
        for (size_t w = 0; w < waters.size(); ++w) {
            Water& its = waters[w];
            float down = moved[w];
            if (!(its.depth > 0.0f)) {  // a bank's corner as the beds beside it
                float sum = 0.0f;
                int beds = 0;
                round(its.at, [&](size_t q, float) {
                    if (of[q] >= 0 && waters[size_t(of[q])].depth > 0.0f) sum += moved[size_t(of[q])], ++beds;
                });
                if (beds) down = sum / float(beds);
            }
            its.base += down;
            if (!ringB_.empty() && ringD_[its.at] < float(kRingEase) && std::isfinite(ringB_[its.at]))
                its.base = std::max(its.level, std::min(its.base, ringH_[ringFrom_[its.at]]));
        }
        // their ends
        enum : uint8_t { kSheet, kRing, kGround };
        struct End {
            float off = float(kRunOut), height = 0.0f;  // the cells of water to it, the surface it has there
            uint8_t by = kSheet;
        };
        std::vector<End> ends;
        using From = std::pair<float, uint32_t>;
        std::priority_queue<From, std::vector<From>, std::greater<From>> on;
        const auto landAt = [&](size_t k) {  // up is -y
            int i = 0, j = 0;
            placeOf(k, i, j);
            const float land = drawnAt(i, j);
            return std::isnan(land) ? height(i, j) : land;
        };
        const auto isWater = [&](int x, int y) {  // a cell of theirs drawn there
            if (x < -r_ || y < -r_ || x >= w_ + r_ || y >= h_ + r_) return true;
            const size_t k = size_t(y + r_) * row + size_t(x + r_);
            return of[k] >= 0 && of[k + 1] >= 0 && of[k + row] >= 0 && of[k + row + 1] >= 0 && covered(x, y) &&
                   !(o_.covered && o_.covered(x, y));
        };
        const auto endAt = [&](size_t k, float to, uint8_t by) {
            if (ends.empty()) ends.assign(n, End{});
            ends[k] = {0.0f, to, by};
            on.push({0.0f, uint32_t(k)});
        };
        for (const Water& w : waters) {
            int i = 0, j = 0;
            placeOf(w.at, i, j);
            if (std::max({-i, i - w_, -j, j - h_}) > o_.ring) continue;
            if (underSheet(i, j)) {
                const float sea = seaAt(i, j);
                bool seen = (next_[w.at] & 16) && landAt(w.at) > sea;
                for (int c = 0; c < 4 && !seen; ++c) {  // the dry corners of the sheet's cells by it
                    const int x = i - (c & 1), y = j - (c >> 1);
                    if (!sheetOn(x, y)) continue;
                    for (int e = 0; e < 4 && !seen; ++e) {
                        const int ex = x + (e & 1), ey = y + (e >> 1);
                        const size_t q = size_t(ey + r_) * row + size_t(ex + r_);
                        seen = !(next_[q] & 2) && landAt(q) > seaAt(ex, ey);
                    }
                }
                if (seen) {
                    endAt(w.at, sea, kSheet);
                    continue;
                }
            }
            if (!ringB_.empty() && ringD_[w.at] == 0.0f && std::isfinite(ringB_[w.at])) {
                endAt(w.at, ringH_[w.at], kRing);
                continue;
            }
            if (!(w.depth > 0.0f) || (isWater(i, j) && isWater(i - 1, j) && isWater(i, j - 1) && isWater(i - 1, j - 1)))
                continue;
            const float land = landAt(w.at);
            if (land > w.base + 0.5f) endAt(w.at, land + 1.0f, kGround);
        }
        while (!on.empty()) {
            const auto [off, k] = on.top();
            on.pop();
            if (off > ends[k].off) continue;
            round(k, [&, from = ends[k], so = off](size_t q, float by) {
                if (of[q] < 0) return;
                if (so == 0.0f && from.by == kSheet && ends[q].off > 0.0f && (next_[q] & 16) && landAt(q) > from.height)
                    by = 0.0f;
                if (so + by >= ends[q].off) return;
                ends[q] = {so + by, from.height, from.by};
                int i = 0, j = 0;
                placeOf(q, i, j);
                if (so + by == 0.0f && underSheet(i, j)) ends[q].height = seaAt(i, j);  // there its very surface
                on.push({so + by, uint32_t(q)});
            });
        }
        // each corner's surface, its bed under the lowest that comes to within a quad: its side goes straight, the
        // water in a curve - as deep as it lay, by an end on the ground none
        std::vector<float> tops(waters.size());
        std::vector<uint32_t> near;  // those off their level
        for (size_t w = 0; w < waters.size(); ++w) {
            const Water& its = waters[w];
            tops[w] = its.base;
            if (!ends.empty() && ends[its.at].off < float(kRunOut)) {
                const End& end = ends[its.at];
                int i = 0, j = 0;
                placeOf(its.at, i, j);
                const float fall = std::max(end.height - its.base, 0.0f);
                const float part = smoothBetween(0.0f, float(kRunOut), end.off);
                tops[w] += fall * (1.0f - part);
                if (its.depth > 0.0f && fall > 0.0f) {
                    if (runBed_.empty()) runBed_.assign(n, kNone);
                    const float low = 1.0f - smoothBetween(0.0f, float(kRunOut), end.off - quadsAt(i, j));
                    const float depth = std::min(its.depth, kRunBed) * (end.by == kGround ? part : 1.0f);
                    runBed_[its.at] = its.base + fall * low + depth;
                }
            }
            if (std::fabs(tops[w] - its.level) > 0.01f) near.push_back(its.at);
        }
        for (size_t k = 0; k < runBed_.size(); ++k)
            if (std::isfinite(runBed_[k])) heights_[k] = kUnset;  // asked for before they were known
        if (near.empty()) return;
        // told at them and at their banks: the dry corners by one off its level, each by the water nearest to it - the
        // level one's too -, as far as their sheets go on (farshore::grow: the width of the quads there, all of the
        // land under the ring's water); none on the land where one was left out
        std::vector<uint8_t> there(n, 0);
        for (size_t k = 0; k < n; ++k)
            if (next_[k] & 8) there[k] = 1;
        for (const uint32_t k : near) there[k] = 2;
        for (size_t from = 0, wide = 0; wide < size_t(kQuadMost) && from < near.size(); ++wide)
            for (const size_t end = near.size(); from < end; ++from)
                round(near[from], [&](size_t q, float) {
                    if (there[q]) return;
                    int i = 0, j = 0;
                    placeOf(q, i, j);
                    if (of[q] < 0 && !(next_[q] & 32) && float(wide) >= quadsAt(i, j)) return;
                    there[q] = 2, near.push_back(uint32_t(q));
                });
        Runs runs;
        runs.x0 = runs.y0 = -r_, runs.across = side_, runs.down = rows_;
        runs.top.assign(n, kNone);
        std::vector<float> dry(n, float(kQuadMost) * 2.0f);  // how far a bank's corner is from the water
        for (const uint32_t k : near)
            if (of[k] >= 0) runs.top[k] = tops[size_t(of[k])], dry[k] = 0.0f, on.push({0.0f, k});
        while (!on.empty()) {
            const auto [off, k] = on.top();
            on.pop();
            if (off > dry[k]) continue;
            round(k, [&, from = k, so = off](size_t q, float by) {
                if (there[q] != 2 || so + by >= dry[q]) return;
                dry[q] = so + by, runs.top[q] = runs.top[from];
                on.push({so + by, uint32_t(q)});
            });
        }
        // which of them it comes to: past a shore over it the land lies dry, however low it was laid down there
        aground_.assign(n, 0);
        std::vector<uint32_t> comes;
        for (const uint32_t k : near)
            if (of[k] >= 0) comes.push_back(k);
            else aground_[k] = 1;
        for (size_t from = 0; from < comes.size(); ++from) {
            const uint32_t k = comes[from];
            if (of[k] < 0 && landAt(k) <= runs.top[k]) continue;
            round(k, [&](size_t q, float) {
                if (aground_[q]) aground_[q] = 0, comes.push_back(uint32_t(q));
            });
        }
        runs_ = std::move(runs);
    }
    const Runs& runs() const { return runs_; }
    const seasurface::Surface& surface() const { return surface_; }
    bool meets() const { return meets_; }
    // the sea's level at a corner: one, our water's, but where the ring's waters are known (meetTheSeas)
    float seaAt(int i, int j) const { return meets_ ? surface_.at(i, j) : o_.waterLevel; }
    // how wide the land's quads are round a corner (cells), some more
    float quadsAt(int i, int j) const {
        const float d = std::hypot(float(std::max({0, i - w_, -i})), float(std::max({0, j - h_, -j})));
        return std::max(1.5f, d / 18.0f);
    }
    // how much of the bank by a lower edge is at a corner (0-1): whole out to its crest's end
    float crestAt(int i, int j) const {
        if (lowOff_.empty()) return 0.0f;
        const float off = lowOff_[size_t(j + r_) * size_t(side_) + size_t(i + r_)], wide = quadsAt(i, j);
        const float end = float(kRingEase) + 3.0f * wide + kCrestLeast;
        return 1.0f - smoothBetween(end, end + std::max(kBankLeast, 2.0f * wide), off);
    }
    // whether a cell past the map's own ground is a neighbour's or a next map's, its own water there
    bool theirs(int x, int y) const {
        if (!meets_ || x < -r_ || y < -r_ || x >= w_ + r_ || y >= h_ + r_) return false;
        return whose_[size_t(y + r_) * size_t(side_ - 1) + size_t(x + r_)] != kLand;
    }
    // whether the sea's frame lies on a cell
    bool sheetOn(int x, int y) const {
        x = std::clamp(x, -r_, w_ + r_ - 1), y = std::clamp(y, -r_, h_ + r_ - 1);
        if (sheet_.empty()) {
            sheet_.assign(size_t(side_ - 1) * size_t(rows_ - 1), 0);
            size_t at = 0;
            for (int cy = -r_; cy < h_ + r_; ++cy)
                for (int cx = -r_; cx < w_ + r_; ++cx) sheet_[at++] = laidOn(cx, cy) ? 1 : 0;
        }
        return sheet_[size_t(y + r_) * size_t(side_ - 1) + size_t(x + r_)] != 0;
    }
    // whether the sea told by the ring's waters lies by a corner, its rim (layRim) not counted: the land's by that
    bool underSheet(int i, int j) const {
        const auto laid = [this](int x, int y) {
            return sheetOn(x, y) && sheet_[size_t(std::clamp(y, -r_, h_ + r_ - 1) + r_) * size_t(side_ - 1) +
                                           size_t(std::clamp(x, -r_, w_ + r_ - 1) + r_)] == 1;
        };
        return meets_ && (laid(i, j) || laid(i - 1, j) || laid(i, j - 1) || laid(i - 1, j - 1));
    }
    // 3.0.27-beta.59 (F141; cmd_fild08 looking north, ve_fild07 looking south): the sheet left out by a lower edge's
    // bank, the bank rises within a cell or two - our own water ended before it at the map's edge, straight as that,
    // a dark slope behind its end; the sheet's end so in a hollow of the land. On from both over the low cells beside
    // them, kRimMost off at the most, where the land closes it: not within kRimLeak cells of a way out to lower land.
    // Near the map alone, where every corner of the land is drawn
    void layRim() {
        if (met_.empty()) return;
        sheetOn(0, 0);
        enum : uint8_t { kNone, kLow, kOut, kLaid };
        const auto cell = [&](int x, int y) { return size_t(y + r_) * size_t(side_ - 1) + size_t(x + r_); };
        const auto open = [&](int x, int y) {  // the land's, no sheet on it
            const int off = std::max({-x, x - w_ + 1, -y, y - h_ + 1});
            return off <= kStepFrom[1] && whose_[cell(x, y)] == kLand && !sheet_[cell(x, y)];
        };
        // the corners of a cell's side (east, west, north, south) under the sea's level, those a water ends at met
        const auto low = [&](int x, int y, int d, int& met) {
            int n = 0;
            met = 0;
            for (int e = 0; e < 2; ++e) {
                const int i = x + (d == 0) + (d >= 2 ? e : 0), j = y + (d == 2) + (d < 2 ? e : 0);
                if (!(height(i, j) > seaAt(i, j) + kRimLevel)) continue;  // up is -y
                ++n, met += met_[size_t(j + r_) * size_t(side_) + size_t(i + r_)];
            }
            return n;
        };
        const auto beside = [](int x, int y, int d) {
            return std::array<int, 2>{x + (d == 0) - (d == 1), y + (d == 2) - (d == 3)};
        };
        struct At { int x, y, off; };
        std::vector<At> found, outs;
        std::vector<uint8_t> of(whose_.size(), kNone);
        int met = 0;
        const int near = kStepFrom[1];
        for (int y = -near; y < h_ + near; ++y)
            for (int x = -near; x < w_ + near; ++x) {
                if (!open(x, y)) continue;
                for (int d = 0; d < 4 && of[cell(x, y)] == kNone; ++d) {
                    const auto [a, b] = beside(x, y, d);
                    const bool water = sheet_[cell(a, b)] != 0;
                    if (!water && whose_[cell(a, b)] == kLand) continue;
                    if (const int n = low(x, y, d, met); n && (water || met == n))
                        of[cell(x, y)] = kLow, found.push_back({x, y, 1});
                }
            }
        for (size_t k = 0; k < found.size(); ++k) {
            const At at = found[k];
            for (int d = 0; d < 4; ++d) {
                const int n = low(at.x, at.y, d, met);
                if (!n) continue;
                const auto [a, b] = beside(at.x, at.y, d);
                if (sheet_[cell(a, b)] || of[cell(a, b)] != kNone) continue;
                if (open(a, b) && at.off < kRimMost) {
                    of[cell(a, b)] = kLow, found.push_back({a, b, at.off + 1});
                } else if ((whose_[cell(a, b)] == kLand || met < n) && of[cell(at.x, at.y)] != kOut) {
                    of[cell(at.x, at.y)] = kOut, outs.push_back({at.x, at.y, 1});  // a way out
                }
            }
        }
        for (size_t k = 0; k < outs.size(); ++k) {
            const At at = outs[k];
            for (int d = 0; d < 4 && at.off < kRimLeak; ++d) {
                const auto [a, b] = beside(at.x, at.y, d);
                if (of[cell(a, b)] == kLow && low(at.x, at.y, d, met))
                    of[cell(a, b)] = kOut, outs.push_back({a, b, at.off + 1});
            }
        }
        outs.clear();  // what is left, by cells of it from a water's side on
        for (const At& at : found)
            if (at.off == 1 && of[cell(at.x, at.y)] == kLow) of[cell(at.x, at.y)] = kLaid, outs.push_back(at);
        for (size_t k = 0; k < outs.size(); ++k) {
            const At at = outs[k];
            sheet_[cell(at.x, at.y)] = 2, ++seaStats_.rim;
            for (int d = 0; d < 4; ++d) {
                const auto [a, b] = beside(at.x, at.y, d);
                if (of[cell(a, b)] != kLow || !low(at.x, at.y, d, met)) continue;
                of[cell(a, b)] = kLaid, outs.push_back({a, b, 0});
            }
        }
        std::vector<uint8_t>().swap(met_);
    }
    // 3.0.27-beta.59: whether a next map's water is told at a corner of dry land it does not come to (runDown)
    bool aground(int cx, int cy) const {
        if (aground_.empty() || cx < -r_ || cy < -r_ || cx > w_ + r_ || cy > h_ + r_) return false;
        return aground_[size_t(cy + r_) * size_t(side_) + size_t(cx + r_)] != 0;
    }
    // 3.0.27-beta.58 (F33): the level of the water over the land at a corner - a next map's own there, the sea's
    // where its frame lies on a cell by it, the higher of the two (up along -y the less); NaN none
    float waterAt(int cx, int cy) const {
        FarPoint real;
        float level = std::numeric_limits<float>::quiet_NaN();
        if (!aground(cx, cy) && o_.farGround && o_.farGround(cx, cy, real) && real.share > 0.0f)
            level = runs_.at(cx, cy, real.water);
        if (!framed()) return level;
        for (int k = 0; k < 4; ++k)
            if (sheetOn(cx - (k & 1), cy - (k >> 1))) {
                const float sea = seaAt(cx, cy);
                return std::isfinite(level) ? std::min(level, sea) : sea;
            }
        return level;
    }

    // 3.0.27-beta.46 (TestHD 22.12, Hugel: a ditch from the river at its north edge straight to the horizon - a quarter
    // of the sea's bed for ever): the edge's corners with some of the water by them (`rim`), those touching a run; one
    // too narrow for the sea (kRiverMost) dry, as on a map that is no sea's
    void dryRivers(const std::vector<uint32_t>& rim) {
        const uint32_t row = uint32_t(w_ + 1);
        std::vector<uint8_t> left(edges_.size(), 0);
        for (const uint32_t c : rim) left[c] = edges_[c].wet > 0.0f ? 1 : 0;
        std::vector<uint32_t> run;
        for (const uint32_t first : rim) {
            if (!left[first]) continue;
            run.assign(1, first), left[first] = 0;
            size_t half = 0;
            for (size_t k = 0; k < run.size(); ++k) {
                const int i = int(run[k] % row), j = int(run[k] / row);
                half += edges_[run[k]].wet >= 0.5f ? 1 : 0;
                for (int y = std::max(j - 1, 0); y <= std::min(j + 1, h_); ++y)
                    for (int x = std::max(i - 1, 0); x <= std::min(i + 1, w_); ++x) {
                        const uint32_t next = uint32_t(y) * row + uint32_t(x);
                        if (left[next]) left[next] = 0, run.push_back(next);
                    }
            }
            if (half > kRiverMost) continue;
            for (const uint32_t c : run) edges_[c].wet = 0.0f;
        }
    }

    // 3.0.27-beta.48: the chasms' ways out - of the corners the land begins at those by a cell of the makers' own pits
    // (Options::pits) and those of the near ring's ground told black (Options::ringColour), kMouthLeast in a row of
    // them at the least; the rest of the corners round them (`bank_`). Asked for once the land's heights are known
    void findMouths() {
        const bool pits = o_.pits && o_.pits->size() == size_t(w_) * size_t(h_);
        const bool ring = o_.ringColour && !ringD_.empty();
        if (!any_ || (!pits && !ring)) return;
        const auto lands = [this](int x, int y) { return covered(x, y) && !(o_.covered && o_.covered(x, y)); };
        const auto pitAt = [&](int x, int y) {
            return pits && x >= 0 && y >= 0 && x < w_ && y < h_ && pitCell(o_, size_t(y) * size_t(w_) + size_t(x));
        };
        std::vector<std::pair<int, int>> edge;
        std::set<std::pair<int, int>> black;
        const int out = ring ? r_ : 0;
        for (int j = -out; j <= h_ + out; ++j)
            for (int i = -out; i <= w_ + out; ++i) {
                const int16_t* v = wayAt(i, j);
                const bool theirs = ring && ringD_[size_t(j + r_) * size_t(side_) + size_t(i + r_)] == 0.0f;
                if ((v[0] != 0 || v[1] != 0) && !theirs) continue;
                bool land = false, pit = false;
                for (int k = 0; k < 4; ++k) {
                    const int x = i - 1 + (k & 1), y = j - 1 + (k >> 1);
                    land = land || lands(x, y), pit = pit || pitAt(x, y);
                }
                if (!land) continue;
                RingCorner told;
                if (pit)
                    mouth_.push_back({i, j});
                else if (theirs && o_.ringColour(i, j, height(i, j), told) && (told.colour & 0xFFFFFFu) == 0)
                    black.insert({i, j});
                else
                    edge.push_back({i, j});
            }
        while (!black.empty()) {
            std::vector<std::pair<int, int>> run{*black.begin()};
            black.erase(black.begin());
            for (size_t k = 0; k < run.size(); ++k)
                for (int d = 0; d < 25; ++d) {
                    const auto it = black.find({run[k].first + d % 5 - 2, run[k].second + d / 5 - 2});
                    if (it != black.end()) run.push_back(*it), black.erase(it);
                }
            std::vector<std::pair<int, int>>& to = run.size() >= kMouthLeast ? mouth_ : edge;
            to.insert(to.end(), run.begin(), run.end());
        }
        if (mouth_.empty()) return;
        // how far each corner of the land lies from the nearest of them, up to kPitFade; the squares of kPitFade cells
        // no more than three off one of them - the rest of the edge there alone tells
        mouthOff_.assign(size_t(side_) * size_t(rows_), float(kPitFade));
        std::set<std::pair<int, int>> squares;
        for (const auto& c : mouth_) {
            for (int j = std::max(c.second - kPitFade, -r_); j <= std::min(c.second + kPitFade, h_ + r_); ++j)
                for (int i = std::max(c.first - kPitFade, -r_); i <= std::min(c.first + kPitFade, w_ + r_); ++i) {
                    float& off = mouthOff_[size_t(j + r_) * size_t(side_) + size_t(i + r_)];
                    off = std::min(off, std::hypot(float(i - c.first), float(j - c.second)));
                }
            squares.insert({(c.first + r_) / kPitFade, (c.second + r_) / kPitFade});
        }
        for (const auto& c : edge) {
            bool by = false;
            for (int d = 0; d < 49 && !by; ++d)
                by = squares.count({(c.first + r_) / kPitFade + d % 7 - 3, (c.second + r_) / kPitFade + d / 7 - 3}) > 0;
            if (by) bank_.push_back(c);
        }
    }

    // 3.0.24-beta.93: each corner's distance (cells, up to kRingEase) to the ring's own ground and its height there -
    // chamfer 1 and 1.414, two sweeps, from the corners of the cells a neighbour covers with ground
    void ringEase() {
        const size_t n = size_t(side_) * size_t(rows_);
        const float kOff = 1e9f, kDiag = 1.41421356f;
        ringD_.assign(n, kOff);
        ringH_.assign(n, 0.0f);
        if (o_.ringBed) ringB_.assign(n, std::nanf(""));
        std::vector<uint8_t> cells(o_.ringEdge ? n : 0, 0);  // 3.0.27-beta.59: how many of its ground by a corner
        for (int j = -r_; j <= h_ + r_; ++j)
            for (int i = -r_; i <= w_ + r_; ++i) {
                if (!o_.covered(i, j)) continue;
                const float hgt = o_.ringHeight(i, j);
                if (!std::isfinite(hgt)) continue;
                const float bed = o_.ringBed ? o_.ringBed(i, j) : std::nanf("");
                for (int k = 0; k < 4; ++k) {  // the cell's four corners
                    const int ci = i + (k & 1), cj = j + (k >> 1);
                    if (ci > w_ + r_ || cj > h_ + r_) continue;
                    const size_t at = size_t(cj + r_) * size_t(side_) + size_t(ci + r_);
                    ringD_[at] = 0.0f, ringH_[at] = hgt;
                    if (!cells.empty()) ++cells[at];
                    if (std::isfinite(bed) && !(ringB_[at] > bed)) ringB_[at] = bed;  // the deepest beside it
                }
            }
        // 3.0.27-beta.59 (F134): each corner of its edge at that ground's very height there, no wall between them
        // (ringEdge), and that edge alone the land is eased to: not to a lid's inner corner, our own ground alone
        // past it (cmd_fild08's north by the river: through our ground a crest up to 40 over the land on both sides)
        for (size_t at = 0; at < cells.size(); ++at) {
            if (cells[at] == 0 || cells[at] == 4) continue;
            const int i = int(at % size_t(side_)) - r_, j = int(at / size_t(side_)) - r_;
            int held = cells[at];
            for (int k = 0; k < 4; ++k) held += covered(i - (k & 1), j - (k >> 1)) ? 0 : 1;
            const float own = o_.ringEdge(i, j);
            if (held == 4) ringD_[at] = kOff;
            if (std::isfinite(own)) ringH_[at] = own;
        }
        // 3.0.27-beta.35 (TestHD 18.12 over gef_fild13: a thin step running diagonally off a corner of the ring's
        // land where it meets the lake - the nearest edge's height jumped where two edges level at the corner part
        // along it: a crease up the bisector the ease's whole width): the step spread - each pair of side by side
        // corners keeps its difference as carried (the land's own slopes, a bumpy edge's bumps straight out) unless
        // their edge corners lie apart (that line: eased together), relaxed (a field with those differences)
        std::vector<uint32_t>& from = ringFrom_;
        from.assign(n, UINT32_MAX);
        for (size_t at = 0; at < n; ++at)
            if (ringD_[at] == 0.0f) from[at] = uint32_t(at);
        const auto step = [&](size_t at, int ci, int cj, float by) {
            if (ci < 0 || cj < 0 || ci >= side_ || cj >= rows_) return;
            const size_t o = size_t(cj) * size_t(side_) + size_t(ci);
            if (!(ringD_[o] + by < ringD_[at]) || (!cells.empty() && cells[o] == 4)) return;
            ringD_[at] = ringD_[o] + by, ringH_[at] = ringH_[o], from[at] = from[o];
            if (!ringB_.empty()) ringB_[at] = ringB_[o];
        };
        for (int cj = 0; cj < rows_; ++cj)
            for (int ci = 0; ci < side_; ++ci) {
                const size_t at = size_t(cj) * size_t(side_) + size_t(ci);
                step(at, ci - 1, cj, 1.0f), step(at, ci, cj - 1, 1.0f);
                step(at, ci - 1, cj - 1, kDiag), step(at, ci + 1, cj - 1, kDiag);
            }
        for (int cj = rows_ - 1; cj >= 0; --cj)
            for (int ci = side_ - 1; ci >= 0; --ci) {
                const size_t at = size_t(cj) * size_t(side_) + size_t(ci);
                step(at, ci + 1, cj, 1.0f), step(at, ci, cj + 1, 1.0f);
                step(at, ci + 1, cj + 1, kDiag), step(at, ci - 1, cj + 1, kDiag);
            }
        std::vector<size_t> zone;
        bool split = false;  // a pair apart at all (none: the carried as it is)
        const auto apart = [&](size_t a, size_t b) {
            if (from[a] == UINT32_MAX || from[b] == UINT32_MAX) return true;
            const int ax = int(from[a] % uint32_t(side_)), ay = int(from[a] / uint32_t(side_));
            const int bx = int(from[b] % uint32_t(side_)), by = int(from[b] / uint32_t(side_));
            return std::max(std::abs(ax - bx), std::abs(ay - by)) > kRingApart;
        };
        for (int cj = 0; cj < rows_; ++cj)
            for (int ci = 0; ci < side_; ++ci) {
                const size_t at = size_t(cj) * size_t(side_) + size_t(ci);
                if (!(ringD_[at] > 0.0f && ringD_[at] < float(kRingEase))) continue;
                zone.push_back(at);
                if (ci + 1 < side_ && ringD_[at + 1] < float(kRingEase) && apart(at, at + 1)) split = true;
                if (cj + 1 < rows_ && ringD_[at + size_t(side_)] < float(kRingEase) && apart(at, at + size_t(side_)))
                    split = true;
            }
        if (!split) return;
        struct Eased {
            size_t at;
            uint8_t near, k;  // its side by side corners within the ease (bits W E N S), how many
            float kept;       // their carried differences kept (those apart: none)
        };
        std::vector<Eased> eased;
        eased.reserve(zone.size());
        const ptrdiff_t by[4] = {-1, 1, -ptrdiff_t(side_), ptrdiff_t(side_)};
        for (const size_t at : zone) {
            const int ci = int(at % size_t(side_)), cj = int(at / size_t(side_));
            Eased e{at, 0, 0, 0.0f};
            const int dx[4] = {-1, 1, 0, 0}, dy[4] = {0, 0, -1, 1};
            for (int q = 0; q < 4; ++q) {
                const int x = ci + dx[q], y = cj + dy[q];
                if (x < 0 || y < 0 || x >= side_ || y >= rows_) continue;
                const size_t o = size_t(y) * size_t(side_) + size_t(x);
                if (ringD_[o] >= float(kRingEase)) continue;
                e.near = uint8_t(e.near | (1u << q)), ++e.k;
                if (!apart(at, o)) e.kept += ringH_[at] - ringH_[o];
            }
            if (e.k) eased.push_back(e);
        }
        const auto relax = [&](const Eased& e) {
            float sum = e.kept;
            for (int q = 0; q < 4; ++q)
                if (e.near >> q & 1u) sum += ringH_[size_t(ptrdiff_t(e.at) + by[q])];
            ringH_[e.at] = sum / float(e.k);
        };
        for (int sweep = 0; sweep < kRingSmooth; ++sweep) {
            for (const Eased& e : eased) relax(e);
            for (auto it = eased.rbegin(); it != eased.rend(); ++it) relax(*it);
        }
    }

    // 3.0.27-beta.48: how much of a chasm's black reaches a corner of the land (0-1): whole at its way out, none
    // kPitFade cells off nor at the edge of the ground beside it (findMouths)
    float dark(int i, int j) const {
        if (mouthOff_.empty() || i < -r_ || j < -r_ || i > w_ + r_ || j > h_ + r_) return 0.0f;
        const float mouth = mouthOff_[size_t(j + r_) * size_t(side_) + size_t(i + r_)];
        if (mouth >= float(kPitFade)) return 0.0f;
        int least = INT32_MAX;
        for (const auto& c : bank_) {
            const int dx = c.first - i, dy = c.second - j;
            least = std::min(least, dx * dx + dy * dy);
        }
        const float bank = std::sqrt(float(least));
        const float whose = bank_.empty() ? 1.0f : smooth01(bank / std::max(bank + mouth, 1e-6f));
        return (1.0f - smoothBetween(0.0f, float(kPitFade), mouth)) * whose;
    }

    bool any() const { return any_; }    // a cell of ground at all
    bool hung() const { return hung_; }  // in the sky by its makers: no land round it
    bool sea() const { return sea_; }
    float wetShare() const { return wetShare_; }
    int reach() const { return r_; }
    // an open cell the land fills: any past the rectangle, within it one reached from outside
    bool covered(int x, int y) const {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return true;
        return out_[size_t(y) * size_t(w_) + size_t(x)] != 0;
    }
    bool ground(int x, int y) const { return top(x, y) != nullptr; }
    // a corner's (as far as reach() off the rectangle; past it: the last one's) way to the ground, cells
    float distance(int i, int j) const {
        const int16_t* v = wayAt(clampI(i), clampJ(j));
        return std::sqrt(float(int(v[0]) * v[0] + int(v[1]) * v[1]));
    }
    // its nearest corner of the ground, row by row of width + 1
    uint32_t corner(int i, int j) const {
        i = clampI(i), j = clampJ(j);
        const int16_t* v = wayAt(i, j);
        return uint32_t(std::clamp(j + v[1], 0, h_)) * uint32_t(w_ + 1) + uint32_t(std::clamp(i + v[0], 0, w_));
    }
    EdgePoint edge(int i, int j) const {
        const uint32_t c = corner(i, j);
        if (__atomic_load_n(&edgeMade_[c], __ATOMIC_ACQUIRE) == kMade) return edges_[c];
        EdgePoint its = make(int(c % uint32_t(w_ + 1)), int(c / uint32_t(w_ + 1)));
        if (!sea_) its.wet = 0.0f;
        uint8_t none = kNotMade;  // 3.0.27-beta.70: of several at it at once one keeps it
        if (__atomic_compare_exchange_n(&edgeMade_[c], &none, uint8_t(kMaking), false, __ATOMIC_ACQUIRE,
                                        __ATOMIC_RELAXED)) {
            edges_[c] = its;
            __atomic_store_n(&edgeMade_[c], uint8_t(kMade), __ATOMIC_RELEASE);
        }
        return its;
    }
    // 3.0.27-beta.45: the land's picture at a corner of it, its bed's (`under` the water) or the dry land's: the most
    // common one the ground's cells alike count for (votesOf) round the edge's corner nearest to it - its place shifted
    // by a noise the more the further it lies -, the window as wide as it lies off, its cells by the edge alone
    // (kPictureDeep); none in it: a wider one, the whole edge's, the other kind's (the dry land past a moat: its
    // bed's), the whole map's; no plain picture at all: the edge's most common one, as beta.30's
    int picture(int i, int j, bool under) const {
        int aside[2];
        bendOf(i, j, distance(i, j), o_.seed, aside[0], aside[1]);
        i += aside[0], j += aside[1];
        const uint32_t c = corner(i, j);
        const int x = int(c % uint32_t(w_ + 1)), y = int(c / uint32_t(w_ + 1));
        const float d = distance(i, j);
        for (int level = 0; level < kPictureLevels; ++level) {
            const int reach = kWindow << level;
            if (level + 1 < kPictureLevels && float(reach) < d) continue;
            const int t = mostCommon(x - reach, y - reach, x + reach, y + reach, under);
            if (t >= 0) return t;
        }
        const int alike = under ? 1 : 0;
        for (const int k : {alike, under ? 3 : 1 - alike, under ? 1 - alike : 2, under ? 2 : 3})
            if (plainMost_[k] >= 0) return plainMost_[k];
        return edge(i, j).texture;
    }
    // 3.0.27-beta.46: the picture a cell of the land wears (of the .gnd's), kNextMaps where it is the next maps' -
    // their share 1/2 or more, their colour known (3.0.24-beta.92) -, by its corner nearest to the ground, dry or the
    // bed's by its middle's height over the water; kNoPicture none at all. Asked once a cell
    int16_t cellPicture(int x, int y) const {
        x = std::clamp(x, -r_, w_ + r_ - 1), y = std::clamp(y, -r_, h_ + r_ - 1);
        int16_t& kept = cellPictures_[size_t(y + r_) * size_t(side_) + size_t(x + r_)];
        if (const int16_t its = keptAt(kept); its != kNotAsked) return its;
        FarPoint next;
        if ((o_.farTexture >= 0 || o_.farTile) && o_.farGround && o_.farGround(x, y, next) && next.share >= 0.5f &&
            next.albedo[0] >= 0.0f)
            return keepAt(kept, kNextMaps);
        int ci = x, cj = y;
        float least = 1e30f;
        for (int k = 0; k < 4; ++k) {
            const float d = distance(x + (k & 1), y + (k >> 1));
            if (d < least) least = d, ci = x + (k & 1), cj = y + (k >> 1);
        }
        // 3.0.27-beta.58: under the water really over it
        const float over = meets_ ? waterAt(x, y) : o_.waterLevel;
        const bool under = o_.water && 0.25f * (height(x, y) + height(x + 1, y) + height(x, y + 1) +
                                                height(x + 1, y + 1)) > over;
        int t = o_.landPictures ? o_.landPictures->at(x, y, under) : -1;  // 3.0.27-beta.62 (F152): a neighbour's
        if (t < 0 || t >= kNextMaps) t = picture(ci, cj, under);
        return keepAt(kept, t >= 0 && t < kNextMaps ? int16_t(t) : kNoPicture);
    }
    // a cell's picture where the land lies on it - kNoPicture on the map's own ground, on a neighbour
    int16_t landPicture(int x, int y) const {
        x = std::clamp(x, -r_, w_ + r_ - 1), y = std::clamp(y, -r_, h_ + r_ - 1);
        int16_t& kept = landPictures_[size_t(y + r_) * size_t(side_) + size_t(x + r_)];
        if (const int16_t its = keptAt(kept); its != kNotAsked) return its;
        return keepAt(kept, covered(x, y) && !(o_.covered && o_.covered(x, y)) ? cellPicture(x, y) : kNoPicture);
    }
    // 3.0.27-beta.46: the pictures at a corner of the land where the widest quads meeting there are `wide` cells - by
    // the place alone, the same for every chunk drawing it. .62 (F152): the land's own over more cells the farther
    // off the ground (kMixFar); the next maps' edges as they were
    Mix mixAt(int i, int j, int wide) const {
        const int reach = std::max(kMixReach, wide);
        const Mix beside = mixOver(i, j, reach, std::max(1, wide / 2), false);
        const int far = int(kMixFar * (o_.landPictures ? o_.landPictures->offOf(i, j) : distance(i, j)));
        if (far <= reach) return beside;
        const Mix round = mixOver(i, j, far, far / 4, true);
        const float next = beside.shareOf(kNextMaps);
        if (!round.n || next >= 1.0f) return beside;
        if (next <= 0.0f) return round;
        Tally both;
        both.add(round, 1.0f - next), both.add(kNextMaps, next);
        return both.mix(kMixMost, kMixLeast);
    }
    // those of the land's cells round it (the map's own ground and a neighbour's not counted unless they are all
    // there is), one in `by` each way: a tent `reach` cells each way; `own`: the next maps' not counted, none told of
    // nothing but them
    Mix mixOver(int i, int j, int reach, int by, bool own) const {
        const auto first = [&](int at) {  // the same cells asked for every corner: its shares change evenly
            const int from = at - reach;
            return from >= 0 ? from / by * by : -((by - 1 - from) / by * by);
        };
        const int x0 = first(i), y0 = first(j), n = (2 * reach + by - 1) / by + 1;
        const auto near = [&](int from, int k, int at) {
            return 1.0f - std::fabs(float(from + k * by) + 0.5f * float(by) - float(at)) / float(reach);
        };
        const auto told = [&](int k) {
            const int16_t t = landPicture(x0 + k % n * by + by / 2, y0 + k / n * by + by / 2);
            return own && t == kNextMaps ? kNoPicture : t;
        };
        // most of the land one picture all round: told by looking alone
        int16_t one = kNoPicture;
        bool same = true;
        for (int k = 0; k < n * n && same; ++k) {
            if (near(x0, k % n, i) <= 0.0f || near(y0, k / n, j) <= 0.0f) continue;
            const int16_t t = told(k);
            if (one == kNoPicture) one = t;
            same = t == one || t == kNoPicture;
        }
        if (same && (own || one != kNoPicture)) {
            Mix whole;
            if (one != kNoPicture) whole.n = 1, whole.of[0] = one, whole.share[0] = 1.0f;
            return whole;
        }
        Tally some;
        for (int k = 0; k < n * n; ++k) {
            const float across = near(x0, k % n, i), along = near(y0, k / n, j);
            if (across <= 0.0f || along <= 0.0f) continue;
            const int x = x0 + k % n * by + by / 2, y = y0 + k / n * by + by / 2;
            some.add(one == kNoPicture ? cellPicture(x, y) : told(k), across * along);
        }
        return some.mix(kMixMost, kMixLeast);
    }
    // 3.0.27-beta.46 (Hugel's north from above: the slopes' light in steps along the chunks where their quads grow
    // twice as wide - each by its own quads' width): the land's height's change a cell east and south at a corner,
    // over as many cells each way as the quads there are wide, that width growing smoothly with the way off the ground.
    // 3.0.27-beta.59: `dry` land's by what is seen - where it goes down under the water beside it, no steeper than from
    // its other side to it or to the water's surface, whatever drop there is under that
    void slopeAt(int i, int j, bool dry, float& east, float& south) const {
        const float d = std::hypot(float(std::max({0, i - w_, -i})), float(std::max({0, j - h_, -j})));
        int step = 0;
        while (step + 1 < kSteps && d >= kStepFrom[step + 1]) ++step;
        const float here = height(i, j);
        const auto change = [&](int x, int y, int p, int q) {  // from (x, y) to (p, q), one on either side of it
            const float a = height(x, y), b = height(p, q);
            if (!dry) return b - a;
            const float wa = waterAt(clampI(x), clampJ(y)), wb = waterAt(clampI(p), clampJ(q));  // NaN none
            return (b > wb ? std::min(b, std::max(wb, 2.0f * here - a)) : b) -
                   (a > wa ? std::min(a, std::max(wa, 2.0f * here - b)) : a);  // up is -y
        };
        const auto over = [&](int by, float& e, float& s) {
            e = change(i - by, j, i + by, j) / float(2 * by);
            s = change(i, j - by, i, j + by) / float(2 * by);
        };
        over(1 << step, east, south);
        if (step + 1 >= kSteps) return;
        const float t = (d - kStepFrom[step]) / (kStepFrom[step + 1] - kStepFrom[step]);
        if (t <= 0.0f) return;
        float e = 0.0f, s = 0.0f;
        over(2 << step, e, s);
        east += (e - east) * t, south += (s - south) * t;
    }
    // the land's height at a corner (up along -y): at the ground's edge the ground's own, a few cells on its edge's
    // smoothed, then the edge's mean, the hills, the mountains to the horizon
    float height(int i, int j) const {
        i = clampI(i), j = clampJ(j);
        float& kept = heights_[size_t(j + r_) * size_t(side_) + size_t(i + r_)];
        const float its = keptAt(kept);
        return its == kUnset ? keepAt(kept, made(i, j, true)) : its;
    }
    // 3.0.27-beta.59 (F143; gef_fild12 looking south, ve_fild07 south east: slits of the sky along a far neighbour's
    // edge): how a quad of `wide` cells is drawn - whole; cell by cell, partly on a neighbour or beside one whose edge
    // has a corner off the quad's straight side there; not at all, wholly on one
    Drawn drawnOf(int x0, int y0, int wide) const {
        const auto theirs = [this](int x, int y) { return o_.covered && o_.covered(x, y); };
        if (wide < 2 || !o_.covered) return theirs(x0, y0) ? Drawn::kNot : Drawn::kWhole;
        int cells = 0;
        for (int k = 0; k < wide * wide; ++k) cells += theirs(x0 + k % wide, y0 + k / wide) ? 1 : 0;
        if (cells) return cells < wide * wide ? Drawn::kCells : Drawn::kNot;
        for (int side = 0; side < 4; ++side) {  // north, east, south, west
            const bool down = side & 1;
            const int line = (down ? x0 : y0) + (side == 1 || side == 2 ? wide : 0);
            const int out = side == 1 || side == 2 ? line : line - 1, from = down ? y0 : x0;
            const auto its = [&](int k) { return down ? theirs(out, k) : theirs(k, out); };
            const auto at = [&](int k) { return down ? height(line, k) : height(k, line); };
            for (int k = 1; k < wide; ++k) {
                if (!its(from + k - 1) && !its(from + k)) continue;
                const float a = at(from), b = at(from + wide);
                if (std::fabs(at(from + k) - a - (b - a) * float(k) / float(wide)) > kRingOff) return Drawn::kCells;
            }
        }
        return Drawn::kWhole;
    }
    // the land's height at a cells' corner on the quads it is drawn in (quadStepOf, two triangles along the flatter
    // diagonal), of those meeting there the lowest - up is -y; NaN: none drawn
    float drawnAt(int i, int j) const {
        const auto chunkOf = [](int v) {
            return (v >= 0 ? v / kChunkCells : -((kChunkCells - 1 - v) / kChunkCells)) * kChunkCells;
        };
        float low = std::nanf("");
        for (int k = 0; k < 4; ++k) {
            const int x = i - (k & 1), y = j - (k >> 1);
            if (x < -r_ || y < -r_ || x >= w_ + r_ || y >= h_ + r_ || !covered(x, y)) continue;
            if (o_.covered && o_.covered(x, y)) continue;
            const int ox = chunkOf(x), oy = chunkOf(y), q = quadStepOf(w_, h_, o_.ring, ox, oy);
            if (!q) continue;
            const int x0 = ox + (x - ox) / q * q, y0 = oy + (y - oy) / q * q;
            float there = 0.0f;
            if (q == 1 || drawnOf(x0, y0, q) != Drawn::kWhole) {
                there = height(i, j);
            } else {
                const float a = height(x0, y0), b = height(x0 + q, y0), c = height(x0, y0 + q);
                const float d = height(x0 + q, y0 + q), u = float(i - x0) / float(q), v = float(j - y0) / float(q);
                if (std::fabs(a - d) < std::fabs(b - c))
                    there = u >= v ? a + (b - a) * u + (d - b) * v : a + (d - c) * u + (c - a) * v;
                else if (u + v <= 1.0f)
                    there = a + (b - a) * u + (c - a) * v;
                else
                    there = d + (c - d) * (1.0f - u) + (b - d) * (1.0f - v);
            }
            low = std::isnan(low) ? there : std::max(low, there);
        }
        return low;
    }
    // the same worked out; without the sea told by the ring's waters (`sheet` false) no banks by the lower edges, no
    // bed under its sheet - `share`: the sea's there by our own edge or a hole of the sheet, if given
    float made(int i, int j, bool sheet, float* share = nullptr) const {
        const float d = distance(i, j);
        // 3.0.20-beta.43: the sheet settled between the ground's edge and the edge's mean (settle) - beta.30's base
        // went by each corner's nearest corner of the edge alone, its ridges and valleys straight out
        float base = base_[size_t(j + r_) * size_t(side_) + size_t(i + r_)];
        float wet = 0.0f;  // the sea's share here (its bed past a wet edge, in a hole of the sheet by a sea's map)
        if (d > 0.0f) {
            // the sheet's last cells eased onto the mean it ends at: no crease round the map kSettle cells off
            base += (levelAt(i, j) - base) * smoothBetween(0.6f * float(kSettle), float(kSettle), d);
            EdgePoint e = edge(i, j);
            // 3.0.27-beta.63 (F155): the coast is told by a place aside (core/coasts), between its corners
            float ax = float(i), ay = float(j);
            if (!coast_.empty()) {
                const float ring = ringD_.empty() ? d : ringD_[size_t(j + r_) * size_t(side_) + size_t(i + r_)];
                coast_.bend(std::min(ring, coast_.off(ax, ay)), ax, ay);
                e.exact = e.smooth = e.wet = 0.0f;
                roundOf(ax, ay, [&](int x, int y, float part) {
                    const EdgePoint& its = edge(x, y);
                    e.exact += its.exact * part, e.smooth += its.smooth * part, e.wet += its.wet * part;
                });
            }
            // 3.0.24-beta.69 (Q3): or in a hole of the sheet by a sea's map
            wet = e.wet;
            if (o_.holeSea && o_.water)
                wet = std::max(wet, amid(ax, ay, [this](int x, int y) { return holeSeaAt(x, y); }));
            if (!coast_.empty() && wet < 1.0f)
                wet = std::max(wet, smoothBetween(-kBayBank, kBayBank, coast_.bay(ax, ay)));
            if (share) *share = wet;
            // 3.0.20-beta.31: past a wet edge the sea's bed - flat, 15 units under the water's level at least
            const float level = seaAt(i, j), dry = base;
            if (o_.water) {
                // 3.0.27-beta.58 (F130, lou_fild01's corners: an islet of sand in the open sea, a light strip from it
                // along both edges): from its own bed on, not up with the sheet towards the mean of all the edges
                const float own = e.exact + (e.smooth - e.exact) * smoothBetween(0.0f, kBedOwn, d);
                if (base < own) base += (own - base) * e.wet;
                const float bed = std::max(e.smooth, level + 15.0f);
                base += (bed - base) * wet * smoothBetween(0.0f, bankAt(i, j, d, bed - base), d);
                // 3.0.27-beta.63 (F155): land out into it in capes, from as high as it is by the edge to their shore
                // all the way (ayothaya's north west: 80 down within six cells - a thin dark line along the edge)
                if (wet > 0.0f && !coast_.empty()) {
                    const float in = coast_.cape(ax, ay), t = std::sin(1.5707963f * std::min(in / coasts::kPast, 1.0f));
                    float over = t * (in < 0.0f ? bed - level : kCapeHigh);
                    if (in > 0.0f) over += (level - dry - over) * smoothBetween(0.0f, in + coast_.off(ax, ay), in);
                    base = std::min(base, level - over);  // up along -y
                    wet *= 1.0f - smoothBetween(-1.0f, 3.0f, in);
                }
            }
            if (o_.relief) {
                const float cx = float(i), cy = float(j);
                const float hills = kHills * fbm(cx / 26.0f, cy / 26.0f, o_.seed) * smoothBetween(0.0f, 12.0f, d);
                const float mountains = kMountains * smoothBetween(40.0f, 240.0f, offGround(i, j, d)) *
                                        (0.3f + 0.7f * ridged(cx / 110.0f, cy / 110.0f, o_.seed + 7u));
                base -= (hills + mountains) * (1.0f - wet);
            }
            // 3.0.27-beta.58 (F119): the bank by a lower river or land, up from our own edge within kRingEase cells
            // too
            const float crest = sheet ? crestAt(i, j) * smoothBetween(0.0f, float(kRingEase), d) : 0.0f;
            float left = crest;  // how much of it there is once the edges have eased the land to themselves
            if (crest > 0.0f) {
                base += (std::min(base, level - kCrestOver) - base) * crest;
                wet *= 1.0f - crest;
            }
            // 3.0.24-beta.80 (idea 6): the next maps' real ground where they lie
            FarPoint real;
            float next = 0.0f;  // how much of the land is theirs
            if (o_.farGround && o_.farGround(i, j, real) && real.share > 0.0f && std::isfinite(real.height)) {
                next = std::min(real.share, 1.0f);
                base += (real.height - base) * next, left *= 1.0f - next;
                // 3.0.27-beta.59 (F137): their river's bed under it where it runs down to its end
                if (sheet && !runBed_.empty()) {
                    const float under = runBed_[size_t(j + r_) * size_t(side_) + size_t(i + r_)];
                    if (under > base) base = under;  // NaN: none
                }
            }
            // 3.0.24-beta.93: by the ring's own edge its height (no cliff from a neighbour's table to the land);
            // 3.0.24-beta.95: the sea's bed never (a beach out of the sea by alb2trea's coast) - the coast meets it
            // deep; land under our water's level that is no sea eased all the same (prontera's 23 over its meadows)
            // 3.0.27-beta.37 (TestHD 18.12 from the sea south of gef_fild12 in gef_fild13's ring: a wall of stretched
            // grass ~100 over the ice along the neighbour's coast - the sea's bed 150 under its edge, the ring's
            // nothing laid there and the step closed by a wall; the census: 966 such corners over 20 on gef_fild13):
            // by a coast over our water the land eased up to it where it stands over the water - a bank down to the
            // water's edge, the sea's bed under the water past it as before (no shallow shelf: .95's light strips)
            // 3.0.27-beta.38 (F32, gef_fild13 from above: a dark notch where the ring's lake ice meets the land past
            // it by 308,200 - the next maps' hill at 7.4 over the ice at 20 in a hole of the sheet by a sea's map,
            // wet, so never eased: the ring's wall up to it stood 13 over the ice): land standing over our water eased
            // as dry land - down to the ring's water by its edge, or into the sea where the ring's edge is its bed
            if (!ringD_.empty()) {
                const size_t at = size_t(std::lround(ay) + r_) * size_t(side_) + size_t(std::lround(ax) + r_);
                const auto told = [&](const std::vector<float>& of) {
                    const float v = amid(ax, ay, [&](int x, int y) {
                        return of[size_t(y + r_) * size_t(side_) + size_t(x + r_)];
                    });
                    return std::isnan(v) ? of[at] : v;
                };
                const float off = told(ringD_);
                if (off < float(kRingEase)) {
                    const float edge = told(ringH_), bed = ringB_.empty() ? std::nanf("") : told(ringB_);
                    const float own = base;
                    const float by = 1.0f - smoothBetween(0.0f, float(kRingEase), off);
                    // 3.0.27-beta.59 (F132; gef_fild01's north in gef_fild10's ring, hu_fild06's in hu_fild07's: a
                    // dead straight light band along the edge in the middle of a lake): where a next map's own water
                    // lies level with the ring's, to the ring's bed under it - up to its surface the land stood as a
                    // dam, a cell or two wide, between the two beds. By its depth: a shore's at the surface as before
                    float goal = edge;
                    if (std::isfinite(bed) && std::fabs(real.water - goal) <= kLowBy)
                        goal += (bed - goal) * smoothBetween(0.0f, kUnderWhole, own - real.water);
                    // 3.0.27-beta.59 (F144; cmd_fild09 looking west: a bar of sand in the sea, its one side straight
                    // along the neighbour's edge; a river of moc_fild02's ring ending at a ruled line - 3813 corners
                    // of 42862 on 87 of 180 rings): by that water going on as the sea's sheet up from its bed too,
                    // out of the water by itself - low land kRingEase cells off at the most, high within kBeach
                    if (sheet && bed > goal && levelWithSea(at) && underSheet(i, j)) {
                        const float most = float(kRingEase), high = smoothBetween(0.0f, kBeachOver, level - own);
                        goal += (bed - goal) * (1.0f - crestAt(i, j)) *
                                (1.0f - smoothBetween(0.0f, most + (kBeach - most) * high, off));
                    }
                    const float bank = own + (goal - own) * by;
                    // its land's share: none at our water's level, whole kLandOver over it (up is -y) - as the dry land
                    // beside it, and no step where the land comes out of the water (Prontera's ring: 16 else)
                    const float land = o_.water ? smoothBetween(0.0f, kLandOver, level - own) : 1.0f;
                    // 3.0.27-beta.58: under the sea's sheet its bed wherever the hole's share of the sea begins, no
                    // ridge up to a lake's surface at the sea's level (glast_01's south west corner); down to that
                    // lake's deeper bed (gef_fild12's south east: a light square of ours between the neighbours'),
                    // whole from kUnderWhole under the level on (prt_fild03's south: a stair of cells for a shore)
                    if (sheet && own > level && underSheet(i, j)) {
                        const float under = smoothBetween(0.0f, kUnderWhole, own - level);
                        wet = std::max(wet, under);
                        if (bed > own) base += (bed - own) * by * under;
                        // (F131, izlude's and hu_fild06's south: a light shelf cut off by a straight line) down from
                        // the ring's shallower bed under the same water within kShelf cells
                        if (bed > level && bed < own)
                            base += (bed - own) * smoothBetween(0.0f, kUnderWhole, bed - level) *
                                    (1.0f - smoothBetween(0.0f, kShelf, off));
                    }
                    base += (bank - base) * ((1.0f - wet) + wet * land);
                    left *= 1.0f - by * ((1.0f - wet) + wet * land);
                    // the sea's bed up to a coast over the water (.37), down to a deeper edge with the land beside it
                    // (.38, prt_fild01's ring: a wall of 45 under the water else) - never up to a shallower (.95),
                    // nor (3.0.27-beta.58) to a water the sea meets there, no more than kLowBy over it
                    // - nor by a corner of that water, where the sea falls away from it faster than the ease does
                    // (alberta's south: a tuft of grass in the open sea)
                    if (wet > 0.0f && o_.water)
                        base = bank < level - (meets_ ? kLowBy : 0.0f) && !byMetWater(at) ? std::min(base, bank)
                                                                                         : std::max(base, bank);
                    // 3.0.27-beta.59 (F134; dashes along ve_fild07's own lids): at the very edge its height whole,
                    // both over the water
                    if (off == 0.0f && std::max(base, bank) < level) base = bank;
                }
            }
            if (sheet && !lowOff_.empty())
                base += (std::min(base, level - kCrestOver) - base) * bankLack(i, j, d, next, left);
        }
        return base;
    }
    // 3.0.27-beta.63 (F155): the edges by the land past them, for its coasts (core/coasts) - the ring's outer one, our
    // own where no ring is, the next maps' where they begin. Land lower than the sea there (a bank keeps the sea off
    // it, or no sea comes near) has neither capes nor bays, as a water of another level
    void tellCoasts() {
        coast_ = coasts::Field(-r_, -r_, side_, rows_, o_.seed);
        const auto tell = [&](int i, int j, float ground, float water) {  // its water's surface there, NaN none
            const bool wet = std::isfinite(water);
            const float over = seaAt(i, j) - (wet ? water : ground);  // up is -y
            const bool other = wet ? std::fabs(over) > kLowBy : over < -kLowBy;
            coast_.tell(i, j, other ? coasts::End::kNeither : wet ? coasts::End::kSea : coasts::End::kDry);
        };
        const auto past = [&](int x, int y) { return covered(x, y) && !(o_.covered && o_.covered(x, y)); };
        const auto theirs = [&](int i, int j) {  // by a hair of it
            return i < -r_ || j < -r_ || i > w_ + r_ || j > h_ + r_ ||
                   (next_[size_t(j + r_) * size_t(side_) + size_t(i + r_)] & 64);
        };
        size_t at = 0;
        for (int j = -r_; j <= h_ + r_; ++j)
            for (int i = -r_; i <= w_ + r_; ++i, ++at) {
                const bool ring = !ringD_.empty() && ringD_[at] == 0.0f;
                if (ring || !(distance(i, j) > 0.0f)) {
                    if (!past(i, j) && !past(i - 1, j) && !past(i, j - 1) && !past(i - 1, j - 1)) continue;
                    const float ground = ring ? ringH_[at] : edge(i, j).exact;  // (the ring's under its water: that's)
                    const bool under = ring ? !ringB_.empty() && std::isfinite(ringB_[at]) : ground > o_.waterLevel;
                    tell(i, j, ground, !under ? std::nanf("") : ring ? ground : o_.waterLevel);
                } else if (!next_.empty() && theirs(i, j) &&
                           !(theirs(i - 1, j) && theirs(i + 1, j) && theirs(i, j - 1) && theirs(i, j + 1))) {
                    FarPoint p;
                    if (o_.farGround(i, j, p)) tell(i, j, p.height, p.water);
                }
            }
        for (size_t k = 0; k < dry_.size(); ++k) {  // (moc_fild17 looking north west: the bank by a hollow gone)
            if (!dry_[k]) continue;
            const int across = hollowsAcross(), a = int(k) % across, b = int(k) / across;
            for (int c = 0; c < 4; ++c)
                coast_.tell((a + (c & 1)) * kCrestBlock - r_, (b + (c >> 1)) * kCrestBlock - r_, coasts::End::kNeither);
        }
        coast_.spread();
    }
    // Options::holeSea at a corner, asked once: every place aside asks for the four round it
    float holeSeaAt(int x, int y) const {
        float& kept = holes_[size_t(y + r_) * size_t(side_) + size_t(x + r_)];
        const float its = keptAt(kept);
        return std::isnan(its) ? keepAt(kept, o_.holeSea(x, y)) : its;
    }
    // the corners round a place between them, each with its part of it, none without one
    template <typename Each>
    void roundOf(float x, float y, const Each& each) const {
        const int x0 = std::min(int(std::floor(x)), w_ + r_ - 1), y0 = std::min(int(std::floor(y)), h_ + r_ - 1);
        const float u = x - float(x0), v = y - float(y0);
        for (int k = 0; k < 4; ++k) {
            const float part = (k & 1 ? u : 1.0f - u) * (k >> 1 ? v : 1.0f - v);
            if (part > 0.0f) each(x0 + (k & 1), y0 + (k >> 1), part);
        }
    }
    template <typename At>
    float amid(float x, float y, const At& at) const {
        float sum = 0.0f;
        roundOf(x, y, [&](int i, int j, float part) { sum += at(i, j) * part; });
        return sum;
    }
    // 3.0.27-beta.59 (F134; ve_fild07 looking south on TestHD 23.12: at 205-215, -5..-13 the sea ended in stairs with
    // right angles over its shallow bed, prt_fild01's and prt_fild02's far south the same): how much of the bank by a
    // lower edge a corner still lacks, `has` of it there - up from our own edge within kRingEase cells, eased away by
    // the ring's and the next maps' (`next`: how much of the land is theirs) within as many, it stood too low where
    // the strip between them and the lower edge is narrower than that and the way to the sheet's end together
    // (laidOn), and that end lay open. From where the lower edge's own ease is over on the whole of it, up from any
    // other edge within kBankRise cells by that end, the further past it the wider: a shore slanting out to the sea
    float bankLack(int i, int j, float d, float next, float has) const {
        const size_t at = size_t(j + r_) * size_t(side_) + size_t(i + r_);
        const float low = lowOff_[at];
        const float ends = sheetEnd(i, j) - 0.71f * float(kCrestBlock);  // its blocks' corners at the nearest
        const float out = smoothBetween(ends - float(kCrestBlock), ends, low);
        if (!(out > 0.0f)) return 0.0f;
        const float past = std::max(0.0f, low - sheetEnd(i, j) - 0.71f * float(kCrestBlock));
        const float off = ringD_.empty() ? d : std::min(d, ringD_[at]);
        const float whole = crestAt(i, j) * out * smoothBetween(0.0f, kBankRise * (1.0f + past), off) * (1.0f - next);
        return whole > has ? (whole - has) / (1.0f - has) : 0.0f;
    }
    // how far the ring's edge nearest to a corner lies under the sea's level there (up along -y; over it: less than 0)
    float edgeUnderSea(size_t at) const {
        const uint32_t edge = ringFrom_[at], side = uint32_t(side_);
        return ringH_[edge] - seaAt(int(edge % side) - r_, int(edge / side) - r_);
    }
    // 3.0.27-beta.58 (F130): whether that edge is a water the sea meets there; 3.0.27-beta.59: one level with it (the
    // edge's height as carried off it goes over to another's beside it, ringEase)
    bool byMetWater(size_t at) const {
        return meets_ && !ringB_.empty() && std::isfinite(ringB_[at]) && edgeUnderSea(at) > -kLowBy;
    }
    bool levelWithSea(size_t at) const { return ringFrom_[at] != UINT32_MAX && std::fabs(edgeUnderSea(at)) <= kLowBy; }
    // 3.0.27-beta.54: the cells the bank at a corner of the land takes (d of them off the edge), `fall` down to the
    // bed; by the near ring's ground (our own lids too) kBankLeast - the ease from it does the rest (kRingEase)
    float bankAt(int i, int j, float d, float fall) const {
        const float wide = std::clamp(fall / kBankSlope, kBankLeast, kBankMost);
        if (ringD_.empty()) return wide;
        const float off = ringD_[size_t(j + r_) * size_t(side_) + size_t(i + r_)] - d;
        return kBankLeast + (wide - kBankLeast) * smoothBetween(0.0f, kBankLeast, off);
    }
    // 3.0.27-beta.47: the corner of the ring's own ground nearest to a corner of the land, nearer than `most` cells -
    // how far off (cells); `most`: none. 3.0.27-beta.59 (F144): `dry` - of its edge's, no water by it
    float ringCorner(int i, int j, float most, bool dry, int& ri, int& rj) const {
        if (ringD_.empty()) return most;
        i = clampI(i), j = clampJ(j);
        const auto off = [this](int x, int y) {
            return ringD_[size_t(y + r_) * size_t(side_) + size_t(x + r_)];
        };
        if (!(off(i, j) < most)) return most;
        const auto takes = [&](int x, int y) {
            if (off(x, y) != 0.0f || !dry) return off(x, y) == 0.0f;
            const size_t at = size_t(y + r_) * size_t(side_) + size_t(x + r_);
            if ((!ringB_.empty() && std::isfinite(ringB_[at])) || height(x, y) > waterAt(x, y)) return false;
            for (int k = 0; k < 4; ++k)
                if (covered(x - (k & 1), y - (k >> 1)) && !o_.covered(x - (k & 1), y - (k >> 1))) return true;
            return false;
        };
        const int reach = takes(i, j) || (off(i, j) == 0.0f && !dry) ? 0 : int(std::ceil(most));
        float least = most;
        for (int y = clampJ(j - reach); y <= clampJ(j + reach); ++y)
            for (int x = clampI(i - reach); x <= clampI(i + reach); ++x) {
                const float d = std::hypot(float(x - i), float(y - j));
                if (d < least && takes(x, y)) least = d, ri = x, rj = y;
            }
        return least;
    }
    float spanOf(int texture) const {
        const auto it = spanOf_.find(texture);
        return it != spanOf_.end() ? it->second : o_.landPictures ? o_.landPictures->spanOf(texture) : 0.25f;
    }
    float meanHeight = 0.0f;  // of the edge's dry corners' smoothed heights: the land far off settles to it (no ring)
    bool madeFor(const gnd::Ground& g, const Options& o) const { return &g_ == &g && &o_ == &o; }
    // 3.0.27-beta.70 (F167): before several threads ask of it at once - what is worked out for all its places together
    void atOnce() const {
        if (framed()) sheetOn(0, 0);
    }

private:
    static constexpr int16_t kFar = 16000;
    static constexpr float kUnset = -3.0e38f;
    // 3.0.27-beta.58: whose ground a cell is - ours, the ring's, a next map's (its four corners wholly theirs, or
    // under its water); the land's else
    enum : uint8_t { kLand, kOurs, kRings, kNext };
    // a corner of its edge: what is shown there - the ground, or the water over it
    struct Edge {
        int x, y;
        float shown;
        bool wet;
    };
    // what a corner looked for a hollow by is (hollowBy): the land there under the sea's level, by the sea or not;
    // over it, or none of the land's
    enum : uint8_t { kUnseen, kOver, kUnder, kBySea, kHollow };
    // 3.0.27-beta.58: the corners a hollow is looked for by - every kCrestBlock-th of the box's, row by row
    int hollowsAcross() const { return (w_ + 2 * r_) / kCrestBlock + 1; }
    int hollowsDown() const { return (h_ + 2 * r_) / kCrestBlock + 1; }
    // what one of them is, the land there as it lies without the sea; `wet`: the sea's bed there
    uint8_t hollowAt(int a, int b, bool& wet) const {
        const int i = a * kCrestBlock - r_, j = b * kCrestBlock - r_;
        bool land = false;
        for (int k = 0; k < 4 && !land; ++k) {
            const int x = i - (k & 1), y = j - (k >> 1);
            land = x >= -r_ && y >= -r_ && x < w_ + r_ && y < h_ + r_ &&
                   whose_[size_t(y + r_) * size_t(side_ - 1) + size_t(x + r_)] == kLand;
        }
        float share = 0.0f;
        if (!land || !(made(i, j, false, &share) > seaAt(i, j))) return kOver;  // up is -y
        wet = share > 0.0f || (!metAt_.empty() && metAt_[size_t(b) * size_t(hollowsAcross()) + size_t(a)]);
        return kUnder;
    }
    // those of them round the ends the sea is held at
    void meetAt(const std::vector<seasurface::End>& ends) {
        metAt_.assign(size_t(hollowsAcross()) * size_t(hollowsDown()), 0);
        for (const seasurface::End& e : ends) {
            if (!(std::fabs(surface_.at(e.x, e.y) - e.level) < 0.05f)) continue;
            const int a = (e.x + r_) / kCrestBlock, b = (e.y + r_) / kCrestBlock;
            for (int k = 0; k < 4; ++k) {
                const int x = a + (k & 1), y = b + (k >> 1);
                if (x >= 0 && y >= 0 && x < hollowsAcross() && y < hollowsDown())
                    metAt_[size_t(y) * size_t(hollowsAcross()) + size_t(x)] = 1;
            }
        }
    }
    // whether a run of the lower edges' corners lies by a hollow of the land no sea reaches: on from it over the land
    // under the sea's level, to a corner of the sea's bed or one the sea is held at - none. Told once a corner
    bool hollowBy(const std::vector<Edge>& run) {
        const int across = hollowsAcross(), down = hollowsDown();
        if (hollows_.empty()) hollows_.assign(size_t(across) * size_t(down), kUnseen);
        std::vector<int> found;
        bool sea = false, hollow = false;
        const auto look = [&](int a, int b) {
            if (a < 0 || b < 0 || a >= across || b >= down) return;
            uint8_t& of = hollows_[size_t(b) * size_t(across) + size_t(a)];
            sea = sea || of == kBySea, hollow = hollow || of == kHollow;
            if (of != kUnseen) return;
            bool wet = false;
            of = hollowAt(a, b, wet);
            if (of == kUnder) found.push_back(b * across + a), sea = sea || wet;
        };
        for (size_t k = 0; k < run.size() && !sea; ++k) {
            const int a = (run[k].x + r_) / kCrestBlock, b = (run[k].y + r_) / kCrestBlock;
            for (int d = 0; d < 16 && !sea; ++d) look(a - 1 + d % 4, b - 1 + d / 4);
        }
        for (size_t k = 0; k < found.size() && !sea; ++k)
            for (int d = 0; d < 9 && !sea; ++d) look(found[k] % across - 1 + d % 3, found[k] / across - 1 + d / 3);
        for (const int at : found) hollows_[size_t(at)] = sea ? kBySea : kHollow;
        if (sea || (!hollow && found.empty())) return false;
        for (const Edge& e : run) hollowBy_.push_back({e.x, e.y});
        return true;
    }
    // the hollows' blocks of cells, those of the edges by them, and those round them the land stands over the sea in,
    // left out of its sheet
    void layHollows() {
        if (hollowBy_.empty()) return;
        const int across = hollowsAcross(), down = hollowsDown();
        std::vector<uint8_t> dry(hollows_.size(), 0);
        const auto block = [&](int a, int b) -> uint8_t& { return dry[size_t(b) * size_t(across) + size_t(a)]; };
        for (int b = 0; b < down; ++b)
            for (int a = 0; a < across; ++a) {
                if (hollows_[size_t(b) * size_t(across) + size_t(a)] != kHollow) continue;
                ++seaStats_.hollows;
                for (int k = 0; k < 4; ++k)
                    if (a >= (k & 1) && b >= (k >> 1)) block(a - (k & 1), b - (k >> 1)) = 1;
            }
        for (const auto& e : hollowBy_)
            for (int k = 0; k < 4; ++k)
                block((clampI(e.first - (k & 1)) + r_) / kCrestBlock,
                      (clampJ(e.second - (k >> 1)) + r_) / kCrestBlock) = 1;
        dry_ = dry;
        const auto over = [&](int a, int b) {
            if (a >= across || b >= down) return true;
            uint8_t& of = hollows_[size_t(b) * size_t(across) + size_t(a)];
            bool wet = false;
            if (of == kUnseen) of = hollowAt(a, b, wet);
            return of == kOver;
        };
        for (int b = 0; b < down; ++b)
            for (int a = 0; a < across; ++a) {
                if (block(a, b)) continue;
                bool by = false;
                for (int d = 0; d < 9 && !by; ++d) {
                    const int x = a - 1 + d % 3, y = b - 1 + d / 3;
                    by = x >= 0 && y >= 0 && x < across && y < down && block(x, y);
                }
                if (by && over(a, b) && over(a + 1, b) && over(a, b + 1) && over(a + 1, b + 1))
                    dry_[size_t(b) * size_t(across) + size_t(a)] = 1;
            }
    }
    // the sea's frame's rule for a cell: over the open cells within the map; 3.0.24-beta.73: round it less the
    // neighbours', with their own water; 3.0.27-beta.58: none by a lower edge's bank, none in a hollow no sea reaches
    bool laidOn(int x, int y) const {
        const bool within = x >= 0 && y >= 0 && x < w_ && y < h_;
        if (meets_ ? theirs(x, y) : within ? !covered(x, y) : theirs(x, y)) return false;
        if (!dry_.empty() && dry_[size_t((clampJ(y) + r_) / kCrestBlock) * size_t(hollowsAcross()) +
                                  size_t((clampI(x) + r_) / kCrestBlock)])
            return false;
        if (lowOff_.empty()) return true;
        const auto middle = [](int v) {
            const int block = v >= 0 ? v / kCrestBlock : -((kCrestBlock - 1 - v) / kCrestBlock);
            return block * kCrestBlock + kCrestBlock / 2;
        };
        const int i = clampI(middle(x)), j = clampJ(middle(y));
        return lowOff_[size_t(j + r_) * size_t(side_) + size_t(i + r_)] >= sheetEnd(i, j);
    }
    // how far off a lower edge the sheet begins again, by the middle of a block of its cells
    float sheetEnd(int i, int j) const {
        return float(kRingEase) + 1.5f * quadsAt(i, j) + 0.5f * float(kCrestBlock);
    }
    int clampI(int i) const { return std::clamp(i, -r_, w_ + r_); }
    int clampJ(int j) const { return std::clamp(j, -r_, h_ + r_); }
    int16_t* wayAt(int i, int j) { return &way_[(size_t(j + r_) * size_t(side_) + size_t(i + r_)) * 2]; }
    const int16_t* wayAt(int i, int j) const { return &way_[(size_t(j + r_) * size_t(side_) + size_t(i + r_)) * 2]; }
    // 3.0.25-beta.33: a top's light as the game draws it - its lightmap's brightness, a filler's black
    // (3.0.27-beta.47: its surface's colour apart, the land's tint there)
    float bedLight(const gnd::Surface& s) const {
        if (s.texture >= 0 && size_t(s.texture) < backside_.size() && backside_[size_t(s.texture)]) return 0.0f;
        double brightness = 0.0;
        if (s.lightmap < g_.lightmaps.size())
            for (const uint8_t b : g_.lightmaps[s.lightmap].brightness) brightness += b;
        return float(brightness / (64.0 * 255.0));
    }
    // a cell with a top at all (the makers' filler too)
    bool topped(int x, int y) const {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return false;
        const gnd::Cell& c = g_.cells[size_t(y) * size_t(w_) + size_t(x)];
        return c.top >= 0 && size_t(c.top) < g_.surfaces.size();
    }
    // a cell of the ground: with a top that is not the makers' filler lying dry (3.0.20-beta.48, fillerCell's rule)
    const gnd::Cell* top(int x, int y) const {
        if (!topped(x, y)) return nullptr;
        const size_t at = size_t(y) * size_t(w_) + size_t(x);
        return filler_[at] ? nullptr : &g_.cells[at];
    }
    // 3.0.27-beta.53 (yuno_fild11: two cells of its sea's bed left - a ridge 100 over the sea from them to the
    // horizon): the ground's cells the near ring's lids leave in pieces of their own, kPieceMost at the most (17 pieces
    // on 7 of the 180 rings' maps, none over 34) - no edge of it for the land; 1 a cell, empty: none
    std::vector<uint8_t> pieces() const {
        std::vector<uint8_t> out;
        if (!o_.lids) return out;
        std::vector<uint8_t> seen(filler_.size(), 0);
        std::vector<size_t> run;
        for (size_t first = 0; first < seen.size(); ++first) {
            if (seen[first] || !top(int(first % size_t(w_)), int(first / size_t(w_)))) continue;
            run.assign(1, first), seen[first] = 1;
            bool lid = false;
            for (size_t k = 0; k < run.size(); ++k)
                for (int d = 0; d < 4; ++d) {
                    const int x = int(run[k] % size_t(w_)) + (d == 0) - (d == 1);
                    const int y = int(run[k] / size_t(w_)) + (d == 2) - (d == 3);
                    if (x < 0 || y < 0 || x >= w_ || y >= h_) continue;
                    const size_t at = size_t(y) * size_t(w_) + size_t(x);
                    if (!top(x, y))
                        lid = lid || lidded(o_, at);
                    else if (!seen[at])
                        seen[at] = 1, run.push_back(at);
                }
            if (!lid || run.size() > kPieceMost) continue;
            out.resize(seen.size(), 0);
            for (const size_t at : run) out[at] = 1;
        }
        return out;
    }
    // 3.0.27-beta.45: how far in from the ground's edge each cell lies (from a cell the land fills, the map's
    // rectangle's outside among them; cells, 255 at the most) - two sweeps over the cells, the eight round each
    std::vector<uint8_t> depths() const {
        std::vector<uint8_t> in(size_t(w_) * size_t(h_), 255);
        const auto at = [&](int x, int y) { return covered(x, y) ? 0 : int(in[size_t(y) * size_t(w_) + size_t(x)]); };
        const auto step = [&](int x, int y, int by) {
            int least = at(x, y);
            for (const int dx : {-1, 0, 1}) least = std::min(least, at(x + dx, y + by) + 1);
            least = std::min(least, at(x + by, y) + 1);
            in[size_t(y) * size_t(w_) + size_t(x)] = uint8_t(std::min(least, 255));
        };
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) step(x, y, -1);
        for (int y = h_ - 1; y >= 0; --y)
            for (int x = w_ - 1; x >= 0; --x) step(x, y, 1);
        return in;
    }
    // 3.0.27-beta.45: the picture each cell of the ground counts for, those lying dry (`under` false) or under the
    // water by their mean height - its own where a plain one (Options::plain), else that of the cell alike with a plain
    // one nearest to it: a cliff's cell counts for the ground it stands in (a field's edge all cliffs but a town's
    // paving in some rows of one side, prt_fild08: the land the field's meadow); -1 nothing, another kind's cell
    std::vector<int16_t> votesOf(bool under) const {
        std::vector<int16_t> votes(size_t(w_) * size_t(h_), -1);
        std::vector<uint8_t> alike(votes.size(), 0);
        std::vector<int> queue;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const gnd::Cell* c = top(x, y);
                if (!c) continue;
                if ((o_.water && 0.25f * (c->h[0] + c->h[1] + c->h[2] + c->h[3]) > o_.waterLevel) != under) continue;
                const size_t at = size_t(y) * size_t(w_) + size_t(x);
                alike[at] = 1;
                const int t = g_.surfaces[size_t(c->top)].texture;
                if (t < 0 || size_t(t) >= g_.textures.size() || backside_[size_t(t)]) continue;
                if (!o_.plain.empty() && (size_t(t) >= o_.plain.size() || !o_.plain[size_t(t)])) continue;
                if (builtTexture(g_.textures[size_t(t)])) continue;  // 3.0.27-beta.62 (F152)
                votes[at] = int16_t(t);
                queue.push_back(int(at));
            }
        for (size_t q = 0; q < queue.size(); ++q) {
            const int x = queue[q] % w_, y = queue[q] / w_;
            for (int b = std::max(y - 1, 0); b <= std::min(y + 1, h_ - 1); ++b)
                for (int a = std::max(x - 1, 0); a <= std::min(x + 1, w_ - 1); ++a) {
                    const size_t to = size_t(b) * size_t(w_) + size_t(a);
                    if (votes[to] >= 0) continue;
                    votes[to] = votes[size_t(queue[q])];
                    queue.push_back(int(to));
                }
        }
        for (size_t at = 0; at < votes.size(); ++at)
            if (!alike[at]) votes[at] = -1;
        return votes;
    }
    // 3.0.27-beta.45: the votes counted - for each picture with any by the edge (kPictureDeep) a table of the count of
    // them in the rectangle from the map's corner to each corner of a cell, so any window's in four reads (a cell in
    // eight asked of a wide one: a row of paving in the very row asked was a fourth of the whole edge); the whole
    // edge's most common one and the whole map's
    void countPictures() {
        const std::vector<uint8_t> in = depths();
        for (const bool under : {false, true}) {
            const std::vector<int16_t> votes = votesOf(under);
            std::vector<int> all(g_.textures.size(), 0), edge(g_.textures.size(), 0);
            for (size_t at = 0; at < votes.size(); ++at)
                if (votes[at] >= 0) ++all[size_t(votes[at])], edge[size_t(votes[at])] += in[at] <= kPictureDeep ? 1 : 0;
            const auto best = [](const std::vector<int>& of) {
                int most = 0, t = -1;
                for (size_t k = 0; k < of.size(); ++k)
                    if (of[k] > most) most = of[k], t = int(k);
                return t;
            };
            plainMost_[under ? 1 : 0] = best(edge), plainMost_[under ? 3 : 2] = best(all);
            for (size_t t = 0; t < edge.size(); ++t) {
                if (edge[t] == 0) continue;
                counts_.push_back({int(t), under, std::vector<int>(size_t(w_ + 1) * size_t(h_ + 1), 0)});
                std::vector<int>& sum = counts_.back().sum;
                for (int y = 0; y < h_; ++y)
                    for (int x = 0, row = 0; x < w_; ++x) {
                        const size_t at = size_t(y) * size_t(w_) + size_t(x);
                        row += votes[at] == int(t) && in[at] <= kPictureDeep ? 1 : 0;
                        sum[size_t(y + 1) * size_t(w_ + 1) + size_t(x + 1)] =
                            sum[size_t(y) * size_t(w_ + 1) + size_t(x + 1)] + row;
                    }
            }
        }
    }
    // the most common picture the ground's cells by the edge count for in [x0, x1) x [y0, y1); -1 none there
    int mostCommon(int x0, int y0, int x1, int y1, bool under) const {
        x0 = std::clamp(x0, 0, w_), x1 = std::clamp(x1, 0, w_), y0 = std::clamp(y0, 0, h_), y1 = std::clamp(y1, 0, h_);
        int best = -1, most = 0;
        for (const Count& c : counts_) {
            if (c.under != under) continue;
            const auto to = [&](int x, int y) { return c.sum[size_t(y) * size_t(w_ + 1) + size_t(x)]; };
            const int n = to(x1, y1) - to(x0, y1) - to(x1, y0) + to(x0, y0);
            if (n > most) most = n, best = c.picture;
        }
        return best;
    }
    // 3.0.27-beta.59 (F128, the 180 rings: past the ring and the next maps the land went back to our edge's mean,
    // 100-300 over or under them - a wall round the world, its mountains' foot by the ring's edge): the level the land
    // far off lies at by all the ground there is - ours, the ring's and the next maps', dry (a lake's surface tells
    // nothing of the land's) -, a sheet between them and on from them (every place the mean of those round it, free
    // where the land ends), and how far off any of it a place lies: the mountains begin past them all
    void levels() {
        levelsW_ = (side_ - 1) / kLevelStep + 2, levelsH_ = (rows_ - 1) / kLevelStep + 2;
        const size_t n = size_t(levelsW_) * size_t(levelsH_);
        std::vector<double> sum(n, 0.0);
        std::vector<int> count(n, 0);
        const auto placeOf = [&](int v) { return size_t((v + r_ + kLevelStep / 2) / kLevelStep); };
        for (int y = -r_; y <= h_ + r_; y += 2)
            for (int x = -r_; x <= w_ + r_; x += 2) {
                const float height = dryGround(x, y);
                if (!std::isfinite(height)) continue;
                const size_t at = placeOf(y) * size_t(levelsW_) + placeOf(x);
                sum[at] += double(height), ++count[at];
            }
        level_.assign(n, meanHeight);
        off_.assign(n, float(side_ + rows_));
        std::vector<uint8_t> known(n, 0);
        for (size_t k = 0; k < n; ++k)
            if (count[k] >= kLevelLeast) known[k] = 1, level_[k] = float(sum[k] / double(count[k])), off_[k] = 0.0f;
        // each other place the nearest one's to begin with
        const auto from = [&](int x, int y, int dx, int dy) {
            const int X = x + dx, Y = y + dy;
            if (X < 0 || Y < 0 || X >= levelsW_ || Y >= levelsH_) return;
            const size_t to = size_t(y) * size_t(levelsW_) + size_t(x), of = size_t(Y) * size_t(levelsW_) + size_t(X);
            const float by = off_[of] + float(kLevelStep) * (dx && dy ? 1.41421356f : 1.0f);
            if (by < off_[to]) off_[to] = by, level_[to] = level_[of];
        };
        for (int y = 0; y < levelsH_; ++y)
            for (int x = 0; x < levelsW_; ++x)
                from(x, y, -1, 0), from(x, y, 0, -1), from(x, y, -1, -1), from(x, y, 1, -1);
        for (int y = levelsH_ - 1; y >= 0; --y)
            for (int x = levelsW_ - 1; x >= 0; --x)
                from(x, y, 1, 0), from(x, y, 0, 1), from(x, y, 1, 1), from(x, y, -1, 1);
        const auto relax = [&](size_t at) {
            if (known[at]) return;
            const int x = int(at % size_t(levelsW_)), y = int(at / size_t(levelsW_));
            float round = 0.0f;
            int beside = 0;
            if (x > 0) round += level_[at - 1], ++beside;
            if (x + 1 < levelsW_) round += level_[at + 1], ++beside;
            if (y > 0) round += level_[at - size_t(levelsW_)], ++beside;
            if (y + 1 < levelsH_) round += level_[at + size_t(levelsW_)], ++beside;
            level_[at] += 1.7f * (round / float(beside) - level_[at]);
        };
        for (int sweep = 0; sweep < kLevelSweeps; ++sweep)
            for (size_t k = 0; k < n; ++k) relax(sweep & 1 ? n - 1 - k : k);
    }
    // the ground's height at a cell, whoever's: ours, the ring's, a next map's; NaN none there, or under its water
    float dryGround(int x, int y) const {
        constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
        if (const gnd::Cell* c = top(x, y)) {
            const float mean = 0.25f * (c->h[0] + c->h[1] + c->h[2] + c->h[3]);
            return o_.water && mean > o_.waterLevel ? kNone : mean;
        }
        if (o_.covered(x, y))  // (a bed is told under its water alone)
            return o_.ringBed && std::isfinite(o_.ringBed(x, y)) ? kNone : o_.ringHeight(x, y);
        FarPoint real;
        if (!o_.farGround || !o_.farGround(x, y, real) || real.share <= 0.0f) return kNone;
        return real.height > real.water ? kNone : real.height;
    }
    // one of the two between their places, with no edge at any (a cubic B-spline's)
    float between(const std::vector<float>& of, int i, int j) const {
        const auto weights = [](float t, float* w) {
            const float u = 1.0f - t;
            w[0] = u * u * u / 6.0f, w[1] = ((3.0f * t - 6.0f) * t * t + 4.0f) / 6.0f;
            w[2] = ((3.0f * u - 6.0f) * u * u + 4.0f) / 6.0f, w[3] = t * t * t / 6.0f;
        };
        const int x = (i + r_) / kLevelStep, y = (j + r_) / kLevelStep;
        float wx[4], wy[4], sum = 0.0f;
        weights(float((i + r_) % kLevelStep) / float(kLevelStep), wx);
        weights(float((j + r_) % kLevelStep) / float(kLevelStep), wy);
        for (int b = 0; b < 4; ++b) {
            const size_t row = size_t(std::clamp(y + b - 1, 0, levelsH_ - 1)) * size_t(levelsW_);
            for (int a = 0; a < 4; ++a)
                sum += wx[a] * wy[b] * of[row + size_t(std::clamp(x + a - 1, 0, levelsW_ - 1))];
        }
        return sum;
    }
    // no ring: the mean of our edge everywhere, the way off our ground `d`
    float levelAt(int i, int j) const { return level_.empty() ? meanHeight : between(level_, i, j); }
    float offGround(int i, int j, float d) const { return off_.empty() ? d : between(off_, i, j); }
    // 3.0.20-beta.43: the land's base - a sheet between the ground's edge (its corners' own heights) and the edge's
    // mean (3.0.27-beta.59: levelAt) kSettle cells off, every corner between the mean of its four neighbours: sweeps to
    // and fro, each corner taken past the mean of its neighbours (successive over-relaxation), from a first guess by
    // the distance alone
    void settle() {
        base_.assign(size_t(side_) * size_t(rows_), meanHeight);
        std::vector<uint32_t> between;
        const int most = kSettle * kSettle, end = (kSettle + 2) * (kSettle + 2);  // and the corners beside its last
        for (int j = -r_; j <= h_ + r_; ++j)
            for (int i = -r_; i <= w_ + r_; ++i) {
                const int16_t* v = wayAt(i, j);
                const int d2 = int(v[0]) * v[0] + int(v[1]) * v[1];
                if (d2 >= end) continue;
                const size_t at = size_t(j + r_) * size_t(side_) + size_t(i + r_);
                const float own = exact_[corner(i, j)];
                if (d2 == 0) {
                    base_[at] = own;
                    continue;
                }
                const float level = levelAt(i, j);
                base_[at] = own + (level - own) * smoothBetween(0.0f, float(kSettle), std::sqrt(float(d2)));
                if (d2 < most) between.push_back(uint32_t(at));
            }
        constexpr int kSweeps = 120;
        constexpr float kOver = 1.9f;
        const ptrdiff_t row = side_;
        for (int sweep = 0; sweep < kSweeps; ++sweep) {
            const auto relax = [&](uint32_t at) {
                float* p = &base_[at];
                const float mean = 0.25f * (p[-1] + p[1] + p[-row] + p[row]);
                *p += kOver * (mean - *p);
            };
            if (sweep & 1)
                for (size_t k = between.size(); k-- > 0;) relax(between[k]);
            else
                for (const uint32_t at : between) relax(at);
        }
    }
    EdgePoint make(int x, int y) const {
        EdgePoint p;
        double exact = 0.0;
        int n = 0;
        for (int j = y - 1; j <= y; ++j)
            for (int i = x - 1; i <= x; ++i)
                if (const gnd::Cell* c = top(i, j)) {
                    exact += c->h[(x - i) + 2 * (y - j)];
                    ++n;
                }
        double sum = 0.0, bed = 0.0;
        int cells = 0, wet = 0;
        for (int j = y - kWindow; j < y + kWindow; ++j)
            for (int i = x - kWindow; i < x + kWindow; ++i)
                if (const gnd::Cell* c = top(i, j)) {
                    const float mean = 0.25f * (c->h[0] + c->h[1] + c->h[2] + c->h[3]);
                    sum += mean;
                    ++cells;
                    const bool under = o_.water && mean > o_.waterLevel;
                    wet += under ? 1 : 0;
                    if (under) bed += bedLight(g_.surfaces[size_t(c->top)]);
                }
        p.smooth = cells ? float(sum / cells) : 0.0f;
        p.bed = wet ? float(bed / wet) : -1.0f;
        p.exact = n ? float(exact / n) : p.smooth;
        p.wet = cells ? float(wet) / float(cells) : 0.0f;
        // its picture: the most common one round it but the filler, further in when there is none of another near
        for (int reach = kWindow; reach <= kWindow * 8 && p.texture < 0; reach *= 2) {
            std::map<int, int> textures;
            for (int j = y - reach; j < y + reach; ++j)
                for (int i = x - reach; i < x + reach; ++i)
                    if (const gnd::Cell* c = top(i, j)) {
                        const int t = g_.surfaces[size_t(c->top)].texture;
                        if (t >= 0 && (size_t(t) >= backside_.size() || !backside_[size_t(t)])) ++textures[t];
                    }
            int most = 0;
            for (const auto& t : textures)
                if (t.second > most) most = t.second, p.texture = t.first;
        }
        // 3.0.24-beta.94 (alberta's north-east corner: the filler under its sea 71 cells round it): none near - the
        // map's most common (every quad by such a corner was left out: the sea's frame alone over the sky)
        if (p.texture < 0) p.texture = common_;
        return p;
    }
    const gnd::Ground& g_;
    const Options& o_;
    int w_ = 0, h_ = 0, r_ = 0, side_ = 0, rows_ = 0;
    std::vector<uint8_t> out_;      // a cell of the map row by row: 1 open and reached from outside
    std::vector<int16_t> way_;      // a corner's way to its nearest corner of the ground: x, y (cells)
    mutable std::vector<float> heights_;
    mutable std::vector<float> holes_;  // 3.0.27-beta.63: holeSeaAt's
    std::vector<float> runBed_;  // 3.0.27-beta.59: runDown's - a next map's river's bed at a corner; NaN: as it is
    enum : uint8_t { kNotMade, kMaking, kMade };
    mutable std::vector<EdgePoint> edges_;  // by the ground's corners, made when first asked for
    mutable std::vector<uint8_t> edgeMade_;
    mutable std::vector<int16_t> cellPictures_, landPictures_;  // 3.0.27-beta.46: by the cells' first corners
    std::vector<float> exact_;              // the ground's corners' own heights
    std::vector<float> base_;               // 3.0.20-beta.43: the land's base, every corner as far as it goes
    // 3.0.27-beta.59: the level far off and the way off any ground, a place every kLevelStep corners (levels)
    std::vector<float> level_, off_;
    int levelsW_ = 0, levelsH_ = 0;
    std::map<int, float> spanOf_;
    std::vector<float> ringD_, ringH_;  // 3.0.24-beta.93: ringEase's
    coasts::Field coast_;               // 3.0.27-beta.63: tellCoasts'; empty with no sea past the edges
    std::vector<float> ringB_;  // 3.0.27-beta.58: the nearest edge's bed under its water (Options::ringBed; NaN none)
    std::vector<uint32_t> ringFrom_;  // each corner's nearest corner of the ring's edge (UINT32_MAX none)
    bool meets_ = false;                // 3.0.27-beta.58: meetTheSeas'
    std::vector<uint8_t> whose_;        // by the cells of the box
    seasurface::Surface surface_;
    SeaStats seaStats_;
    // the next maps' corners: 1 wholly theirs, 2 by their water, 4 at their very edge too, 8 one of theirs left out,
    // 16 less than half theirs, 32 their land laid down under the ring's water
    std::vector<uint8_t> next_;
    Runs runs_;                  // 3.0.27-beta.59
    std::vector<uint8_t> aground_;  // the corners they are told at with a shore between; empty: none
    std::vector<float> lowOff_;           // a corner's way to a lower edge (cells); empty: none lower
    std::vector<uint8_t> met_;            // 1: a corner another water ends at, the sea at its level (with lowOff_)
    std::vector<uint8_t> metAt_, hollows_, dry_;  // hollowBy's corners, those the sea is held at; the blocks left out
    std::vector<std::pair<int, int>> hollowBy_;   // the lower edges' corners by the hollows
    mutable std::vector<uint8_t> sheet_;  // by the cells: 1 the sea's frame on it (sheetOn), 2 its rim (layRim)
    std::vector<std::pair<int, int>> mouth_, bank_;  // 3.0.27-beta.48: findMouths'
    std::vector<float> mouthOff_;
    int common_ = -1;                   // 3.0.24-beta.94: the map's most common picture but the filler's
    // 3.0.27-beta.45: the votes by the edge counted (countPictures); the most common picture of the dry cells by the
    // edge, of those under the water there, of the whole map's dry ones and wet ones (-1 none)
    struct Count {
        int picture = -1;
        bool under = false;
        std::vector<int> sum;  // by the cells' corners, row by row
    };
    std::vector<Count> counts_;
    int plainMost_[4] = {-1, -1, -1, -1};
    std::vector<bool> backside_;
    std::vector<uint8_t> filler_;  // the cells the land takes of its own (fillerCell)
    bool any_ = false, hung_ = false, sea_ = false;
    float wetShare_ = 0.0f;
};

namespace {

// a chunk's quads in one picture - whole, or softly over those before it
struct Part {
    std::vector<terrain::Vertex> vertices;
    std::vector<uint32_t> indices;
    // by the kind of patch (core/land_patches) a cells' corner's vertex, -1 none yet, and the patch it is in
    std::vector<int32_t> grid[landpatches::kMost], patch[landpatches::kMost];
};
// 3.0.27-beta.67 (F161): what a quad of the land wears - a picture, in one of its patches; a quad of so many cells or
// fewer every patch at its corners, a wider one (far off) a single one of a kind
constexpr int kEachPatch = 4;
struct Worn {
    int16_t picture = kNoPicture;
    uint8_t kind = 0;
    int32_t patch = 0;
    float share = 0.0f;  // the most of it at one of its corners
    bool operator<(const Worn& o) const {
        return std::tie(picture, kind, patch) < std::tie(o.picture, o.kind, o.patch);
    }
};
// 3.0.27-beta.46: a corner of the land, the same in each of its pictures - its height, its slope's normal, the next
// map's colour, the pictures' shares; 3.0.27-beta.47: its colours (red, green, blue, 1 whole) in the ground's pictures
// and, with no tint of the ground's, in the next maps'
struct Corner {
    uint32_t made = 0;  // the chunk's number it was made for
    float height = 0.0f, normal[3] = {0.0f, -1.0f, 0.0f}, albedo[3] = {}, ours[3] = {}, theirs[3] = {};
    // 3.0.27-beta.62: the painted light it lies in, how much of ours' ground it is told by (landlight::Look) - in the
    // ground's pictures, in the next maps'
    float light[2] = {1.0f, 1.0f}, own[2] = {1.0f, 1.0f};
    Mix mix;
    bool told = false;  // 3.0.27-beta.58: a next map's own water there (build's theirWater), once asked for
    float water = 0.0f;
};
// 3.0.27-beta.58 (F33): the corner the water's line has on a side of a quad - how far along it (0-1), 0 none
struct ShorePoint {
    uint32_t made = 0;  // the chunk's number it was looked for in
    float t = 0.0f;
    Corner corner;
};

// the cells of [xa, xb) x [ya, yb) `in` takes as boxes: each row's runs, a run the same as the row's before joined to
// its box (3.0.20-beta.42's way for the open cells; 3.0.24-beta.73 for the frame less the neighbours too)
struct CellBox {
    int x0, x1, y0, y1;  // cells: x0 .. x1 - 1, y0 .. y1 - 1
    bool taken = false;  // joined to the row's after
};
template <class In>
std::vector<CellBox> boxesOf(int xa, int xb, int ya, int yb, const In& in) {
    std::vector<CellBox> open, done;
    for (int y = ya; y <= yb; ++y) {
        std::vector<CellBox> next;
        for (int x = xa; y < yb && x < xb;) {
            if (!in(x, y)) {
                ++x;
                continue;
            }
            int end = x;
            while (end < xb && in(end, y)) ++end;
            CellBox b{x, end, y, y + 1};
            for (CellBox& before : open)
                if (!before.taken && before.x0 == b.x0 && before.x1 == b.x1 && before.y1 == y) {
                    b.y0 = before.y0;
                    before.taken = true;
                }
            next.push_back(b);
            x = end;
        }
        for (const CellBox& before : open)
            if (!before.taken) done.push_back(before);
        open.swap(next);
    }
    return done;
}

// 3.0.20-beta.31 (6 and 7: the sea past a map's wet edges), 3.0.20-beta.42 (over the open cells within the map too -
// its own water ends where its ground does): four quads round the rectangle, then the open cells within it the land
// fills, their rows' runs joined downwards
std::vector<float> seaOf(const gnd::Ground& g, const Options& o, const Plan& plan) {
    std::vector<float> out;
    if (!plan.framed()) return out;
    const int w = g.width, h = g.height, ring = o.ring;
    const float x0 = -0.5f * float(w) * g.zoom, z0 = -0.5f * float(h) * g.zoom;
    std::vector<CellBox> boxes;  // in cells from the map's corner
    if (plan.meets()) {
        const auto round = [&](int x, int y) {
            return (x < 0 || y < 0 || x >= w || y >= h) && plan.sheetOn(x, y);
        };
        boxes = boxesOf(-ring, w + ring, -ring, h + ring, round);
    } else {
        boxes = {{-ring, w + ring, -ring, 0}, {-ring, w + ring, h, h + ring}, {-ring, 0, 0, h}, {w, w + ring, 0, h}};
    }
    for (const CellBox& b : boxesOf(0, w, 0, h, [&plan](int x, int y) { return plan.sheetOn(x, y); }))
        boxes.push_back(b);
    // 3.0.27-beta.58 (F119): where the sea isn't level its tiles narrow enough that none lies off it by over kSeaOff
    // in its middle - the same all over it (another width's corners beside a wider one's side: a slit)
    int tile = kSeaTile;
    const auto offIn = [&](int x, int y) {
        const auto at = [&](int i, int j) { return plan.seaAt(x + i, y + j); };
        return std::fabs(at(tile / 2, tile / 2) - 0.25f * (at(0, 0) + at(tile, 0) + at(0, tile) + at(tile, tile)));
    };
    for (bool good = plan.surface().flat(); !good && tile > kSeaEdge;) {
        good = true;
        for (int y = -ring; y < h + ring && good; y += tile)
            for (int x = -ring; x < w + ring && good; x += tile)
                good = !(offIn(x, y) > kSeaOff && plan.sheetOn(x + tile / 2, y + tile / 2));
        if (!good) tile /= 2;
    }
    // 3.0.27-beta.27 (TestHD 17.12: thin dark lines across the sea from the neighbours' corners and along their water,
    // gone with [view3d] world_bend 0): the bend lowers each corner by k (d - from)^2 - a side straight between two
    // corners far apart lies under the water beside it bent at corners of its own in between, a slit of k L^2 / 4
    // showing the dark bed. So a corner wherever another's is: the tiles at the multiples of kSeaTile cells (as their
    // neighbours in the next box), a box's corners on the sides of those it meets (each line's below), and where the
    // map's or a neighbour's own water lies beside a side the multiples of kSeaEdge (theirs: nearring::kWaterRun)
    std::map<int, std::vector<int>> rows, cols;
    for (const CellBox& b : boxes) {
        for (const int y : {b.y0, b.y1}) rows[y].insert(rows[y].end(), {b.x0, b.x1});
        for (const int x : {b.x0, b.x1}) cols[x].insert(cols[x].end(), {b.y0, b.y1});
    }
    // the map's own water's cell (not the frame's), a neighbour's keeping its own, or past the ring a next map's water
    const auto other = [&](int x, int y) {
        if (x >= 0 && y >= 0 && x < w && y < h) return !plan.covered(x, y) || plan.lidOn(x, y);
        if (plan.theirs(x, y)) return true;
        FarPoint p;
        const bool past = x < -ring || y < -ring || x >= w + ring || y >= h + ring;
        return past && o.farGround && o.farGround(x, y, p) && std::isfinite(p.water);
    };
    const auto multipleAfter = [](int v, int m) { return (v >= 0 ? v / m : -((m - 1 - v) / m)) * m + m; };
    std::vector<int> at;
    std::vector<uint8_t> by;
    // a side along a row's line (alongX) or a column's from a to b (a < b), the cells beyond it at `far`: the places
    // strictly between where it is cut, ascending - the other boxes' corners, by another water the multiples of
    // kSeaEdge and where it begins or ends (theirs ends there: its corner; a box of ours beyond: its corner too)
    const auto cutsOf = [&](bool alongX, int line, int a, int b, int far) {
        at.clear();
        const std::map<int, std::vector<int>>& corners = alongX ? rows : cols;
        if (const auto it = corners.find(line); it != corners.end())
            for (const int c : it->second)
                if (c > a && c < b) at.push_back(c);
        by.resize(size_t(b - a));
        for (int c = a; c < b; ++c) by[size_t(c - a)] = alongX ? other(c, far) : other(far, c);
        // by the map's own water the multiples of its chunks' (terrain::kChunk: theirs at the same places)
        const bool ours = alongX ? far >= 0 && far < h : far >= 0 && far < w;
        const int step = ours ? std::min(kSeaEdge, terrain::kChunk) : kSeaEdge;
        for (int c = a + 1; c < b; ++c) {
            const bool before = by[size_t(c - 1 - a)] != 0, after = by[size_t(c - a)] != 0;
            if (before != after || ((before || after) && multipleAfter(c - 1, step) == c)) at.push_back(c);
        }
        std::sort(at.begin(), at.end());
        at.erase(std::unique(at.begin(), at.end()), at.end());
        if (plan.surface().flat()) return;
        // 3.0.27-beta.58: and where the sea off the line between two of them lies over kSeaOff (the ring's waters
        // meet from level to level within some cells), halved - the same from both sides of the line. Beside another
        // water, which has a corner at every cell it isn't level over (alb2trea by Alberta's quay, a thin dotted
        // black line: the bed through a slit half a unit high), at the corner most off it till none is by kSeaSlit
        const auto level = [&](int c) { return alongX ? plan.seaAt(c, line) : plan.seaAt(line, c); };
        const auto offLine = [&](int c, int from, int to) {
            const float t = float(c - from) / float(to - from);
            return std::fabs(level(c) - level(from) - (level(to) - level(from)) * t);
        };
        for (size_t k = 0; k <= at.size();) {
            const int from = k ? at[k - 1] : a, to = k < at.size() ? at[k] : b;
            int cut = (from + to) / 2;
            float over = cut > from ? offLine(cut, from, to) - kSeaOff : 0.0f;
            if (by[size_t(from - a)])  // to its end: cut already where the other water begins or ends
                for (int c = from + 1; c < to; ++c)
                    if (const float off = offLine(c, from, to) - kSeaSlit; off > over) over = off, cut = c;
            if (over > 0.0f)
                at.insert(at.begin() + ptrdiff_t(k), cut);
            else
                ++k;
        }
    };
    std::vector<std::array<int, 2>> loop;
    std::vector<int> xs, ys;
    for (const CellBox& b : boxes) {
        if (b.x1 <= b.x0 || b.y1 <= b.y0) continue;
        xs.assign(1, b.x0);  // 3.0.24-beta.78: in tiles of kSeaTile cells at most (the far land's bend)
        for (int c = multipleAfter(b.x0, tile); c < b.x1; c += tile) xs.push_back(c);
        xs.push_back(b.x1);
        ys.assign(1, b.y0);
        for (int c = multipleAfter(b.y0, tile); c < b.y1; c += tile) ys.push_back(c);
        ys.push_back(b.y1);
        for (size_t j = 0; j + 1 < ys.size(); ++j)
            for (size_t i = 0; i + 1 < xs.size(); ++i) {
                const int px = xs[i], qx = xs[i + 1], pz = ys[j], qz = ys[j + 1];
                loop.clear();
                loop.push_back({px, pz});  // round it: north west to east, east, south east to west, west
                if (j == 0) {
                    cutsOf(true, pz, px, qx, pz - 1);
                    for (const int c : at) loop.push_back({c, pz});
                }
                loop.push_back({qx, pz});
                if (i + 2 == xs.size()) {
                    cutsOf(false, qx, pz, qz, qx);
                    for (const int c : at) loop.push_back({qx, c});
                }
                loop.push_back({qx, qz});
                if (j + 2 == ys.size()) {
                    cutsOf(true, qz, px, qx, qz);
                    for (auto c = at.rbegin(); c != at.rend(); ++c) loop.push_back({*c, qz});
                }
                loop.push_back({px, qz});
                if (i == 0) {
                    cutsOf(false, px, pz, qz, px - 1);
                    for (auto c = at.rbegin(); c != at.rend(); ++c) loop.push_back({px, *c});
                }
                const auto put = [&](float cx, float cz) {  // the fan's middle between two corners' levels
                    const int i = int(std::floor(cx)), j = int(std::floor(cz));
                    const float level = 0.5f * (plan.seaAt(i, j) + plan.seaAt(int(std::ceil(cx)), int(std::ceil(cz))));
                    out.insert(out.end(), {x0 + cx * g.zoom, level, z0 + cz * g.zoom});
                };
                if (loop.size() == 4) {  // no cut: two triangles
                    for (const int k : {0, 1, 3, 1, 2, 3}) put(float(loop[size_t(k)][0]), float(loop[size_t(k)][1]));
                    continue;
                }
                const float mx = 0.5f * float(px + qx), mz = 0.5f * float(pz + qz);  // a fan from its middle
                for (size_t k = 0; k < loop.size(); ++k) {
                    const std::array<int, 2>& p = loop[k];
                    const std::array<int, 2>& q = loop[(k + 1) % loop.size()];
                    put(mx, mz);
                    put(float(p[0]), float(p[1]));
                    put(float(q[0]), float(q[1]));
                }
            }
    }
    return out;
}

// Options::end of a map's plan
std::vector<uint8_t> endOf(const gnd::Ground& g, const Options& o, const Plan& plan) {
    std::vector<uint8_t> out(size_t(kEndWays), 0);
    if (!plan.framed()) return out;
    const float midX = 0.5f * float(g.width), midY = 0.5f * float(g.height);
    const float halfX = midX + float(o.ring), halfY = midY + float(o.ring);
    for (int k = 0; k < kEndWays; ++k) {
        const float way = 6.2831853f * (float(k) + 0.5f) / float(kEndWays), cx = std::cos(way), cy = std::sin(way);
        const float t = std::min(halfX / std::max(std::fabs(cx), 1e-6f), halfY / std::max(std::fabs(cy), 1e-6f));
        const int x = std::clamp(int(std::floor(midX + t * cx)), -o.ring, g.width + o.ring - 1);
        const int y = std::clamp(int(std::floor(midY + t * cy)), -o.ring, g.height + o.ring - 1);
        out[size_t(k)] = plan.sheetOn(x, y) && plan.height(x, y) > plan.seaAt(x, y) ? 1 : 0;  // up is -y
    }
    return out;
}

}  // namespace

Plainness plainnessOf(const uint32_t* argb, int width, int height) {
    Plainness p;
    if (!argb || width <= 0 || height <= 0) return p;
    using Colour = std::array<double, 3>;
    // the mean colour of the picture's part from (ax, ay) to (bx, by), in 1/n of its sides (a texel at the least)
    const auto mean = [&](int ax, int ay, int bx, int by, int n) {
        const int x0 = std::min(ax * width / n, width - 1), x1 = std::max(std::min(bx * width / n, width), x0 + 1);
        const int y0 = std::min(ay * height / n, height - 1), y1 = std::max(std::min(by * height / n, height), y0 + 1);
        Colour sum = {0.0, 0.0, 0.0};
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const uint32_t c = argb[size_t(y) * size_t(width) + size_t(x)];
                for (int k = 0; k < 3; ++k) sum[size_t(k)] += double((c >> (16 - 8 * k)) & 0xFFu);
            }
        for (double& s : sum) s /= double((x1 - x0) * (y1 - y0));
        return sum;
    };
    const auto apart = [](const Colour& a, const Colour& b) {
        return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
    };
    const Colour whole = mean(0, 0, 1, 1, 1);
    double blots = 0.0;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            const double d = apart(mean(x, y, x + 1, y + 1, 4), whole);
            blots += d * d;
        }
    p.blots = float(std::sqrt(blots / 16.0));
    double across = 0.0, down = 0.0;  // its opposite edges, a sixteenth deep, eight pieces along each
    for (int k = 0; k < 16; k += 2) {
        across += apart(mean(0, k, 1, k + 2, 16), mean(15, k, 16, k + 2, 16));
        down += apart(mean(k, 0, k + 2, 1, 16), mean(k, 15, k + 2, 16, 16));
    }
    p.seam = float(std::max(across, down) / 8.0);
    return p;
}

void bendOf(int x, int y, float off, uint32_t seed, int& dx, int& dy) {
    dx = dy = 0;
    const float away = std::min(0.5f * off, kPictureWander), sway = std::min(kPictureSway * off, kPictureSwayMost);
    if (away < 1.0f) return;
    const float fx = float(x) / kPictureWave, fy = float(y) / kPictureWave;
    const float sx = float(x) / kPictureSwayWave, sy = float(y) / kPictureSwayWave;
    dx = int(std::lround(away * 3.0f * (fbm(fx, fy, seed + 1201u) - 0.5f) +
                         sway * 3.0f * (valueNoise(sx, sy, seed + 1409u) - 0.5f)));
    dy = int(std::lround(away * 3.0f * (fbm(fx + 37.7f, fy + 11.3f, seed + 1303u) - 0.5f) +
                         sway * 3.0f * (valueNoise(sx + 19.4f, sy + 53.1f, seed + 1511u) - 0.5f)));
}

bool plainPicture(const uint32_t* argb, int width, int height) {
    if (!argb || width <= 0 || height <= 0) return false;
    const Plainness p = plainnessOf(argb, width, height);
    return p.blots <= kPlainBlots && p.seam <= kPlainSeam;
}

float bedShade(float depth) {
    if (!(depth > 0.0f)) return 1.0f;  // up along -y: over the water, or no depth known
    return std::max(kBedLeast, std::exp(-depth / kBedFade));
}

bool fillerCell(const gnd::Ground& g, const Options& o, int x, int y) {
    const auto of = [&](int cx, int cy) -> const gnd::Cell* {  // a cell of its picture, no pit
        if (cx < 0 || cy < 0 || cx >= g.width || cy >= g.height) return nullptr;
        const size_t at = size_t(cy) * size_t(g.width) + size_t(cx);
        if (at >= g.cells.size() || pitCell(o, at)) return nullptr;
        const gnd::Cell& c = g.cells[at];
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return nullptr;
        const int t = g.surfaces[size_t(c.top)].texture;
        return t >= 0 && size_t(t) < g.textures.size() && fillerTexture(g.textures[size_t(t)]) ? &c : nullptr;
    };
    const gnd::Cell* c = of(x, y);
    if (!c) return false;
    if (dryCell(*c, o)) return true;
    // 3.0.27-beta.48: the bank - a side over the water, both its corners, by a dry one of it
    const auto by = [&](int a, int b, int cx, int cy) {
        if (!(c->h[a] < o.waterLevel && c->h[b] < o.waterLevel)) return false;  // up is -y
        const gnd::Cell* next = of(cx, cy);
        return next && dryCell(*next, o);
    };
    return by(0, 2, x - 1, y) || by(1, 3, x + 1, y) || by(0, 1, x, y - 1) || by(2, 3, x, y + 1);
}

namespace {

// the brightest channel of a cell's surface's colour - of an ordinary picture's (`filler`: of a filler's instead, its
// own rule: fillerCell); -1 the other's, no top, off the map
int brightestOf(const gnd::Ground& g, int x, int y, bool filler = false) {
    if (x < 0 || y < 0 || x >= g.width || y >= g.height) return -1;
    const size_t at = size_t(y) * size_t(g.width) + size_t(x);
    if (at >= g.cells.size()) return -1;
    const gnd::Cell& c = g.cells[at];
    if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return -1;
    const gnd::Surface& s = g.surfaces[size_t(c.top)];
    if (filler != (s.texture >= 0 && size_t(s.texture) < g.textures.size() &&
                   fillerTexture(g.textures[size_t(s.texture)])))
        return -1;
    return int(std::max({(s.color >> 16) & 255u, (s.color >> 8) & 255u, s.color & 255u}));
}

bool byEdge(const gnd::Ground& g, int x, int y) {
    return std::min({x, y, g.width - 1 - x, g.height - 1 - y}) < kBlackEdge;
}

}  // namespace

bool blackCell(const gnd::Ground& g, int x, int y) {
    const int m = brightestOf(g, x, y);
    return m >= 0 && m <= int(kBlackMost);
}

bool blackEdgeCell(const gnd::Ground& g, int x, int y) {
    return byEdge(g, x, y) && blackCell(g, x, y);
}

namespace {

// 3.0.27-beta.49: an area painted black by its surfaces' colours (kVoidLeast's note)
struct Painted {
    std::vector<size_t> cells;   // its own, past kBlackEdge of the edge; a pit's joined to it not among them
    std::vector<size_t> way;     // its mouth's straight way to the edge, the border's corner between two of them too
    size_t mouth = 0, sides = 0;
    bool pit = false;   // a pit's cells joined to it
    double deep = 0.0;  // its floor under the ground round it, on the mean
};

std::vector<Painted> paintedOf(const gnd::Ground& g, const Options& o) {
    const int w = g.width, h = g.height, in = kBlackEdge;
    if (w <= 2 * in || h <= 2 * in || g.cells.size() < size_t(w) * size_t(h)) return {};
    const size_t n = size_t(w) * size_t(h);
    enum : uint8_t { kLit, kColour, kPit, kFrame };  // kFrame: the filler's, or none - of a way out alone
    std::vector<uint8_t> kind(n, kLit), seen(n, 0);
    bool any = false;
    for (size_t i = 0; i < n; ++i) {
        const int x = int(i % size_t(w)), y = int(i / size_t(w));
        if (pitCell(o, i)) kind[i] = kPit;
        else if (g.cells[i].top < 0 || fillerCell(g, o, x, y)) kind[i] = kFrame;
        else if (blackCell(g, x, y) && dryCell(g.cells[i], o)) kind[i] = kColour, any = true;
    }
    if (!any) return {};
    static const int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    const auto inner = [&](int x, int y) { return x >= in && y >= in && x < w - in && y < h - in; };
    const auto heightOf = [&g](size_t at) {
        const float* v = g.cells[at].h;
        return 0.25 * (double(v[0]) + double(v[1]) + double(v[2]) + double(v[3]));
    };
    std::vector<uint32_t> wave(n, 0);  // the area the ground round was last counted for
    uint32_t number = 0;
    std::vector<Painted> out;
    for (int fy = in; fy < h - in; ++fy)
        for (int fx = in; fx < w - in; ++fx) {
            const size_t from = size_t(fy) * size_t(w) + size_t(fx);
            if (kind[from] != kColour || seen[from]) continue;
            Painted a;
            std::vector<size_t> all{from}, round;
            seen[from] = 1, ++number;
            double low = 0.0, high = 0.0;
            std::map<size_t, int> corners;  // of the inner corners' cells of it, the ways out
            for (size_t k = 0; k < all.size(); ++k) {
                const size_t at = all[k];
                const int x = int(at % size_t(w)), y = int(at / size_t(w));
                low += heightOf(at);
                if (kind[at] == kColour) a.cells.push_back(at);
                else a.pit = true;
                for (const auto& d : kWays) {
                    int nx = x + d[0], ny = y + d[1];
                    size_t to = size_t(ny) * size_t(w) + size_t(nx);
                    if (!inner(nx, ny)) {  // black straight on to the edge: its mouth
                        const size_t before = a.way.size();
                        bool on = true;
                        for (; on && nx >= 0 && ny >= 0 && nx < w && ny < h; nx += d[0], ny += d[1]) {
                            to = size_t(ny) * size_t(w) + size_t(nx);
                            on = kind[to] != kLit;
                            if (on && g.cells[to].top >= 0) a.way.push_back(to);
                        }
                        if (!on) a.way.resize(before);
                        ++(on ? a.mouth : a.sides);
                        if (on) ++corners[at];
                    } else if (kind[to] == kColour || kind[to] == kPit) {
                        if (!seen[to]) seen[to] = 1, all.push_back(to);
                    } else {
                        ++a.sides;
                        if (kind[to] == kLit && wave[to] != number) wave[to] = number, round.push_back(to);
                    }
                }
            }
            if (a.cells.size() < kVoidLeast || round.empty()) continue;
            size_t step = 0;  // the first of the cells a step further from the area
            for (int far = 1; far <= kPitRound && step < round.size(); ++far)
                for (const size_t end = round.size(); step < end; ++step) {
                    high += heightOf(round[step]);
                    if (far == kPitRound) continue;
                    for (const auto& d : kWays) {
                        const int x = int(round[step] % size_t(w)) + d[0], y = int(round[step] / size_t(w)) + d[1];
                        const size_t to = size_t(y) * size_t(w) + size_t(x);
                        if (x < 0 || y < 0 || x >= w || y >= h || kind[to] != kLit || wave[to] == number) continue;
                        wave[to] = number, round.push_back(to);
                    }
                }
            a.deep = low / double(all.size()) - high / double(round.size());  // up is -y
            for (const auto& [at, ways] : corners) {
                if (ways < 2) continue;
                const int cx = int(at % size_t(w)), cy = int(at / size_t(w));
                for (int y = cy == in ? 0 : h - in; y < (cy == in ? in : h); ++y)
                    for (int x = cx == in ? 0 : w - in; x < (cx == in ? in : w); ++x) {
                        const size_t to = size_t(y) * size_t(w) + size_t(x);
                        if (kind[to] != kLit && g.cells[to].top >= 0) a.way.push_back(to);
                    }
            }
            out.push_back(std::move(a));
        }
    return out;
}

// whether such an area is the map's outside: open to the edge by most of its round, no deeper than the ground beside it
bool outsideArea(const Painted& a) {
    return !a.pit && std::fabs(a.deep) < double(kPitDeep) && float(a.mouth) > kPitMouth * float(a.mouth + a.sides);
}

std::vector<uint8_t> fillerPitsOf(const gnd::Ground& g, const Options& o);

}  // namespace

size_t openWays(gnd::Ground& g, const std::vector<uint8_t>& pits, std::vector<uint8_t>* laid) {
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || pits.size() != n || g.cells.size() < n) return 0;
    std::vector<size_t> waiting, left, now;
    for (size_t i = 0; i < n; ++i)
        if (pits[i] == kPitShut) waiting.push_back(i);
    std::vector<uint8_t> open = pits;  // 1: its floor's, as the file has it or laid
    // the cell straight in from it, and which of that one's corners its own four take: its side towards the edge
    static const struct {
        int dx, dy, from[4];
    } kIn[4] = {{1, 0, {0, 0, 2, 2}}, {-1, 0, {1, 1, 3, 3}}, {0, 1, {0, 1, 0, 1}}, {0, -1, {2, 3, 2, 3}}};
    size_t made = 0;
    do {  // out from the floor, a cell at a time
        left.clear(), now.clear();
        for (const size_t i : waiting) {
            const int x = int(i % size_t(w)), y = int(i / size_t(w));
            const bool by[4] = {x < kWayShut, x >= w - kWayShut, y < kWayShut, y >= h - kWayShut};
            const auto floorAt = [&](int k) {
                const int sx = x + kIn[k].dx, sy = y + kIn[k].dy;
                if (!by[k] || sx < 0 || sy < 0 || sx >= w || sy >= h) return false;
                return open[size_t(sy) * size_t(w) + size_t(sx)] == 1;
            };
            int k = 0;
            while (k < 4 && !floorAt(k)) ++k;
            if (k == 4) {
                left.push_back(i);
                continue;
            }
            const gnd::Cell& in = g.cells[size_t(y + kIn[k].dy) * size_t(w) + size_t(x + kIn[k].dx)];
            gnd::Cell& c = g.cells[i];
            for (int q = 0; q < 4; ++q) c.h[q] = in.h[kIn[k].from[q]];
            c.top = in.top, c.front = c.right = -1;
            if (laid && i < laid->size()) (*laid)[i] = 1;
            now.push_back(i);
        }
        for (const size_t i : now) open[i] = 1;
        made += now.size();
        waiting.swap(left);
    } while (!now.empty() && !waiting.empty());
    return made;
}

namespace {

// kPitShut's note: told in what pitsOf tells
void tellShut(const gnd::Ground& g, std::vector<uint8_t>& pits) {
    const int w = g.width, h = g.height;
    const auto ground = [&](size_t i) { return pits[i] != 0 && g.cells[i].top >= 0; };
    const auto meanOf = [&g](size_t i) {
        const float* v = g.cells[i].h;
        return 0.25f * (v[0] + v[1] + v[2] + v[3]);
    };
    std::vector<size_t> shut;
    for (int side = 0; side < 4; ++side) {  // west, east, south, north
        const int along = side < 2 ? h : w, deep = side < 2 ? w : h;
        for (int t = 0; t < along; ++t) {
            const auto cell = [&](int in) {
                const int d = side & 1 ? deep - 1 - in : in;
                return side < 2 ? size_t(t) * size_t(w) + size_t(d) : size_t(d) * size_t(w) + size_t(t);
            };
            int last = -1;  // the cell before the last such step
            for (int in = 0; in < std::min(kWayShut, deep - 1) && ground(cell(in)) && ground(cell(in + 1)); ++in)
                if (std::fabs(meanOf(cell(in + 1)) - meanOf(cell(in))) > kPitDeep) last = in;
            for (int in = 0; in <= last; ++in) shut.push_back(cell(in));
        }
    }
    for (const size_t i : shut) pits[i] = kPitShut;
    if (shut.empty() || w < 2 * kWayShut || h < 2 * kWayShut) return;
    for (int corner = 0; corner < 4; ++corner) {
        const auto cell = [&](int inX, int inY) {
            const int x = corner & 1 ? w - 1 - inX : inX, y = corner & 2 ? h - 1 - inY : inY;
            return size_t(y) * size_t(w) + size_t(x);
        };
        for (int y = kWayShut - 1; y >= 0; --y)  // out from the inner one
            for (int x = kWayShut - 1; x >= 0; --x)
                if (ground(cell(x, y)) && pits[cell(x + 1, y)] == kPitShut && pits[cell(x, y + 1)] == kPitShut)
                    pits[cell(x, y)] = kPitShut;
    }
}

}  // namespace

std::vector<uint8_t> pitsOf(const gnd::Ground& g, const Options& o) {
    std::vector<uint8_t> pits = fillerPitsOf(g, o);
    Options with = o;
    with.pits = &pits;
    std::vector<size_t> more;
    for (const Painted& a : paintedOf(g, with))
        if (a.deep >= double(kPitDeep)) more.insert(more.end(), a.way.begin(), a.way.end());
    if (!more.empty()) pits.resize(size_t(g.width) * size_t(g.height), 0);
    for (const size_t at : more) pits[at] = 1;
    if (!pits.empty()) tellShut(g, pits);  // 3.0.27-beta.50
    return pits;
}

std::vector<int32_t> outsideOf(gnd::Ground& g, const Options& o) {
    const int w = g.width;
    std::vector<size_t> now, next;
    std::vector<uint8_t> off(g.cells.size(), 0);  // the cells their paint is taken off: 1 and the level steps up to it
    for (const Painted& a : paintedOf(g, o))
        if (outsideArea(a))
            for (const std::vector<size_t>* some : {&a.cells, &a.way})
                for (const size_t at : *some) {
                    if (off[at] || !blackCell(g, int(at % size_t(w)), int(at / size_t(w)))) continue;  // the frame's
                    off[at] = 1, now.push_back(at);
                }
    if (now.empty()) return {};
    for (int step = 0; step < kPaintFade && !now.empty(); ++step) {  // and its fade, step by step lighter
        next.clear();
        for (const size_t at : now) {
            const int x = int(at % size_t(w)), y = int(at / size_t(w)), dark = brightestOf(g, x, y);
            for (int k = 0; k < 9; ++k) {  // over the corners too, as the makers' brush laid it
                const int nx = x + k % 3 - 1, ny = y + k / 3 - 1, light = brightestOf(g, nx, ny);
                if (light < dark || light > std::min(dark + kPaintStep, kPaintMost)) continue;  // -1 off the map
                const size_t to = size_t(ny) * size_t(w) + size_t(nx);
                const int run = light > dark ? 1 : off[at] + 1;
                if (run > kPaintLevel + 1 || (off[to] && off[to] <= run)) continue;
                if (!pitCell(o, to) && dryCell(g.cells[to], o)) off[to] = uint8_t(run), next.push_back(to);
            }
        }
        now.swap(next);
    }
    std::vector<int32_t> lit(g.cells.size(), -1);
    std::map<int32_t, int32_t> copies;  // a surface -> its own without the paint
    for (size_t at = 0; at < off.size(); ++at) {
        if (!off[at]) continue;
        const auto copy = copies.emplace(g.cells[at].top, int32_t(g.surfaces.size()));
        if (copy.second) {
            gnd::Surface s = g.surfaces[size_t(g.cells[at].top)];
            s.color = 0xFFFFFFFFu;
            g.surfaces.push_back(s);
        }
        lit[at] = copy.first->second;
    }
    return lit;
}

namespace {

std::vector<uint8_t> fillerPitsOf(const gnd::Ground& g, const Options& o) {
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return {};
    const int w = g.width, h = g.height;
    const size_t n = size_t(w) * size_t(h);
    Options every = o;  // the filler's cells, whatever pits are told
    every.pits = nullptr;
    enum : uint8_t { kGround, kNone, kFiller };
    std::vector<uint8_t> kind(n, kGround), seen(n, 0), pits(n, 0);
    for (size_t i = 0; i < n; ++i)
        kind[i] = g.cells[i].top < 0 ? kNone : fillerCell(g, every, int(i % size_t(w)), int(i / size_t(w))) ? kFiller
                                                                                                         : kGround;
    const auto inside = [w, h](int x, int y, int by) { return x >= by && y >= by && x < w - by && y < h - by; };
    static const int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    static const int kMine[4][2] = {{0, 2}, {1, 3}, {0, 1}, {2, 3}};  // the corners of a cell's side that way
    static const int kTheirs[4][2] = {{1, 3}, {0, 2}, {2, 3}, {0, 1}};
    // their frame's own band deeper than kPitFrame: a run in from the edge of kPitBand cells at the most, ground behind
    std::vector<uint8_t> band(n, 0);
    for (int side = 0; side < 4; ++side) {
        const bool alongX = side < 2;
        const int len = alongX ? w : h, deep = alongX ? h : w;
        const auto cellAt = [&](int place, int in) {
            const int d = side & 1 ? deep - 1 - in : in;
            return alongX ? size_t(d) * size_t(w) + size_t(place) : size_t(place) * size_t(w) + size_t(d);
        };
        for (int t = 0; t < len; ++t) {
            int to = 0;
            while (to < deep && to <= kPitBand && kind[cellAt(t, to)] != kGround) ++to;
            if (to > kPitBand || to >= deep) continue;
            for (int d = 0; d < to; ++d) band[cellAt(t, d)] = 1;
        }
    }
    // the filler's cells the lids over it come to, a cell a step from the ground (nearring::healFiller)
    std::vector<uint8_t> lidded(n, 0);
    {
        std::vector<size_t> now, next;
        for (size_t i = 0; i < n; ++i)
            if (kind[i] == kGround) now.push_back(i);
        for (int step = 0; step < kLidReach && !now.empty(); ++step) {
            next.clear();
            for (const size_t at : now)
                for (const auto& d : kWays) {
                    const int x = int(at % size_t(w)) + d[0], y = int(at / size_t(w)) + d[1];
                    const size_t to = size_t(y) * size_t(w) + size_t(x);
                    if (inside(x, y, 0) && kind[to] == kFiller && !lidded[to]) lidded[to] = 1, next.push_back(to);
                }
            now.swap(next);
        }
    }
    const auto heightOf = [&g](size_t at) {
        const float* v = g.cells[at].h;
        return 0.25 * (double(v[0]) + double(v[1]) + double(v[2]) + double(v[3]));
    };
    struct Out {  // the way out of a patch into the frame by the map's edge: its last cell there, the way
        size_t at;
        int way;
    };
    std::vector<uint32_t> wave(n, 0);  // the patch the ground round was last counted for
    uint32_t number = 0;
    bool any = false;
    const auto blacked = [&](int x, int y) {
        return kind[size_t(y) * size_t(w) + size_t(x)] == kFiller || blackCell(g, x, y);
    };
    for (int fy = kPitFrame; fy < h - kPitFrame; ++fy)
        for (int fx = kPitFrame; fx < w - kPitFrame; ++fx) {
            const size_t from = size_t(fy) * size_t(w) + size_t(fx);
            if (kind[from] != kFiller || seen[from] || band[from]) continue;
            ++number;
            std::vector<size_t> patch{from}, round;
            std::vector<Out> mouth;
            seen[from] = 1;
            size_t filler = 0, sides = 0, black = 0, past = 0;
            size_t beside = 0, met = 0;  // 3.0.27-beta.50: the filler's own sides by the ground, those at its heights
            double low = 0.0;
            for (size_t k = 0; k < patch.size(); ++k) {
                const size_t at = patch[k];
                if (kind[at] == kFiller) ++filler, low += heightOf(at), past += lidded[at] ? 0 : 1;
                for (int d = 0; d < 4; ++d) {
                    const int x = int(at % size_t(w)) + kWays[d][0], y = int(at / size_t(w)) + kWays[d][1];
                    const size_t to = size_t(y) * size_t(w) + size_t(x);
                    if (!inside(x, y, kPitFrame) && (kind[to] == kNone || blacked(x, y))) {
                        mouth.push_back({at, d});
                    } else if (kind[to] == kGround) {
                        ++sides, black += blackCell(g, x, y) ? 1 : 0;
                        if (kind[at] == kFiller) {
                            const float *mine = g.cells[at].h, *its = g.cells[to].h;
                            ++beside;
                            met += std::fabs(mine[kMine[d][0]] - its[kTheirs[d][0]]) <= kPitMeets &&
                                   std::fabs(mine[kMine[d][1]] - its[kTheirs[d][1]]) <= kPitMeets;
                        }
                        if (wave[to] != number) wave[to] = number, round.push_back(to);
                    } else if (!seen[to] && !band[to]) {
                        seen[to] = 1, patch.push_back(to);
                    }
                }
            }
            if (!sides) continue;
            const bool wide = float(mouth.size()) > kPitMouth * float(sides + mouth.size());
            const bool dark = float(black) >= kPitBlack * float(sides) && (mouth.empty() || filler >= kPitLeast);
            const bool shaped = filler >= kPitShaped && 2 * filler >= patch.size() &&  // 3.0.27-beta.50
                                float(met) >= kPitMet * float(beside);
            if (past < kPitLeast && (wide || (!dark && !shaped))) continue;
            double high = 0.0;
            size_t step = 0;  // the first of the cells a step further from the patch
            for (int far = 1; far <= kPitRound && step < round.size(); ++far) {
                const size_t end = round.size();
                for (; step < end; ++step) {
                    high += heightOf(round[step]);
                    if (far == kPitRound) continue;
                    for (const auto& d : kWays) {
                        const int x = int(round[step] % size_t(w)) + d[0], y = int(round[step] / size_t(w)) + d[1];
                        const size_t to = size_t(y) * size_t(w) + size_t(x);
                        if (!inside(x, y, 0) || kind[to] != kGround || wave[to] == number) continue;
                        wave[to] = number, round.push_back(to);
                    }
                }
            }
            // up is -y: the pit's own heights greater
            if (!(low / double(filler) - high / double(round.size()) >= double(kPitDeep))) continue;
            any = true;
            for (const size_t at : patch)
                if (kind[at] == kFiller) pits[at] = 1;
            for (const Out& out : mouth) {  // straight on through the frame, its cells painted black with it
                int x = int(out.at % size_t(w)) + kWays[out.way][0], y = int(out.at / size_t(w)) + kWays[out.way][1];
                for (; inside(x, y, 0); x += kWays[out.way][0], y += kWays[out.way][1])
                    if (blacked(x, y)) pits[size_t(y) * size_t(w) + size_t(x)] = 1;
            }
        }
    if (!any) return {};
    for (int north = 0; north < 2; ++north)  // the frame's corner between two ways out
        for (int east = 0; east < 2; ++east) {
            const auto cell = [&](int x, int y) {
                return size_t(north ? h - 1 - y : y) * size_t(w) + size_t(east ? w - 1 - x : x);
            };
            if (w <= kPitFrame || h <= kPitFrame || !pits[cell(kPitFrame, 0)] || !pits[cell(0, kPitFrame)]) continue;
            for (int y = 0; y < kPitFrame; ++y)
                for (int x = 0; x < kPitFrame; ++x)
                    if (blacked(east ? w - 1 - x : x, north ? h - 1 - y : y)) pits[cell(x, y)] = 1;
        }
    return pits;
}

}  // namespace

std::vector<uint8_t> makersBorderOf(const gnd::Ground& g) {
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return {};
    const int w = g.width, h = g.height;
    std::vector<uint8_t> out(size_t(w) * size_t(h), 0);
    for (int side = 0; side < 4; ++side) {  // west, east, south, north
        const int along = side < 2 ? h : w, across = side < 2 ? w : h;
        const auto place = [&](int in, int q, int& x, int& y) {
            const int deep = side == 1 || side == 3 ? across - 1 - in : in;
            x = side < 2 ? deep : q, y = side < 2 ? q : deep;
        };
        int x = 0, y = 0;
        for (int in = 0; in < std::min(kBlackEdge, across); ++in) {
            int all = 0, dark = 0, darker = 0, border = 0, most = int(kDarkMost);
            for (int q = 0; q < along; ++q) {
                place(in, q, x, y);
                const int m = brightestOf(g, x, y);
                const bool black = m >= 0 && m <= int(kBlackMost);
                if (black) out[size_t(y) * size_t(w) + size_t(x)] = 1;
                if (q < kBlackEdge || q >= along - kBlackEdge) continue;
                if (black || brightestOf(g, x, y, true) >= 0) ++border;
                all += g.cells[size_t(y) * size_t(w) + size_t(x)].top >= 0 ? 1 : 0;
                if (black || m < 0) continue;
                int land = -1;
                for (int k = kBlackEdge; k < kBlackEdge + kBorderLand; ++k) {
                    place(k, q, x, y);
                    land = std::max(land, brightestOf(g, x, y));
                }
                if (2 * m > land) continue;
                ++dark, most = std::max(most, m);
                darker += m <= int(kDarkMost) && 2 * m < land ? 1 : 0;
            }
            const auto line = [&](int cells) {
                return cells && float(cells + border) >= kBorderLine * float(all);
            };
            if (!line(dark)) continue;
            const int black = line(darker) ? int(kDarkMost) : int(kBlackMost);
            for (int q = 0; q < along; ++q) {
                place(in, q, x, y);
                const int m = brightestOf(g, x, y);
                if (m < 0 || m > most) continue;
                uint8_t& at = out[size_t(y) * size_t(w) + size_t(x)];
                if (m <= black || at != 1) at = m <= black ? 1 : kDimmed;
            }
        }
    }
    return out;
}

std::vector<uint8_t> blackRimOf(const gnd::Ground& g, const Options& o, const std::vector<uint8_t>* frame) {
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return {};
    const int w = g.width, h = g.height;
    std::vector<uint8_t> out(size_t(w) * size_t(h), 0);
    std::vector<int> queue;  // the filler's cells, then the black ones reached from them, step by step
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t at = size_t(y) * size_t(w) + size_t(x);
            if ((frame && at < frame->size() && (*frame)[at]) || fillerCell(g, o, x, y)) queue.push_back(int(at));
        }
    const size_t filler = queue.size();
    size_t from = 0;
    for (int step = 1; step <= kBlackRimSteps && from < queue.size(); ++step) {
        const size_t to = queue.size();
        for (size_t k = from; k < to; ++k) {
            const int x = queue[k] % w, y = queue[k] / w;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                    const size_t at = size_t(ny) * size_t(w) + size_t(nx);
                    if (out[at] || !blackCell(g, nx, ny) || pitCell(o, at)) continue;
                    out[at] = 1;
                    queue.push_back(int(at));
                }
        }
        from = to;
    }
    if (queue.size() == filler) out.clear();
    return out;
}

std::vector<uint8_t> fillerCellsOf(const gnd::Ground& g, const Options& o, const std::vector<uint8_t>* frame) {
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return {};
    const int w = g.width, h = g.height;
    const std::vector<uint8_t> border = makersBorderOf(g), rim = blackRimOf(g, o, frame);
    std::vector<uint8_t> out(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t at = size_t(y) * size_t(w) + size_t(x);
            const bool framed = (frame && at < frame->size() && (*frame)[at]) || (!rim.empty() && rim[at]);
            if (pitCell(o, at))  // 3.0.27-beta.48: ground as the file has it; .50: but its way out shut
                out[at] = landCell(g, o, x, y) ? 1 : 0;
            else if (framed || fillerCell(g, o, x, y) || border[at])
                out[at] = 1;
            else if (o.outside && at < o.outside->size() && (*o.outside)[at] >= 0)
                out[at] = 1;  // 3.0.27-beta.49: the paint round the map no one's colour
            else if (g.cells[at].top < 0)
                out[at] = kNoGround;
            else if (const int m = brightestOf(g, x, y, true); byEdge(g, x, y) && m >= 0 && m <= int(kDarkMost))
                out[at] = 1;  // 3.0.27-beta.43: and the filler's under the water (payon's row 0)
        }
    // 3.0.27-beta.47: of the cells with no ground those the land doesn't reach (as Plan's open ones: from outside,
    // through the dry filler's)
    std::vector<uint8_t> open(size_t(w) * size_t(h), 0);
    std::vector<int> reached;
    const auto reach = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        const size_t at = size_t(y) * size_t(w) + size_t(x);
        if (open[at] || (g.cells[at].top >= 0 && !landCell(g, o, x, y))) return;
        open[at] = 1;
        reached.push_back(int(at));
    };
    for (int x = 0; x < w; ++x) reach(x, 0), reach(x, h - 1);
    for (int y = 0; y < h; ++y) reach(0, y), reach(w - 1, y);
    while (!reached.empty()) {
        const int x = reached.back() % w, y = reached.back() / w;
        reached.pop_back();
        reach(x - 1, y), reach(x + 1, y), reach(x, y - 1), reach(x, y + 1);
    }
    for (size_t at = 0; at < out.size(); ++at)
        if (out[at] == kNoGround && !open[at]) out[at] = kHole;
    return out;
}

std::vector<uint8_t> splitFiller(gnd::Ground& g, const Options& o) {
    const size_t before = g.textures.size();
    std::map<int32_t, int32_t> copies;  // a filler's surface -> its copy
    std::map<int, int> again;           // a filler's texture -> its own named again
    const auto split = [&](int32_t& surface) {
        if (size_t(g.surfaces[size_t(surface)].texture) >= before) return;  // a copy's already
        auto copy = copies.find(surface);
        if (copy == copies.end()) {
            gnd::Surface s = g.surfaces[size_t(surface)];
            auto t = again.find(s.texture);
            if (t == again.end()) {
                g.textures.push_back(g.textures[size_t(s.texture)]);
                t = again.emplace(int(s.texture), int(g.textures.size() - 1)).first;
            }
            s.texture = int16_t(t->second);
            g.surfaces.push_back(s);
            copy = copies.emplace(surface, int32_t(g.surfaces.size() - 1)).first;
        }
        surface = copy->second;
    };
    std::vector<uint8_t> taken(g.cells.size(), 0);  // the cells the land takes
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            if (!landCell(g, o, x, y)) continue;
            const size_t at = size_t(y) * size_t(g.width) + size_t(x);
            taken[at] = 1;
            split(g.cells[at].top);
        }
    if (g.textures.size() == before) return {};
    // 3.0.27-beta.49 (nameless_n: a black line over the sea round it): and its own walls to the cells beside those -
    // to any but a pit's, whose side it is
    const auto wall = [&](int32_t& surface, size_t a, size_t b) {
        if (surface < 0 || size_t(surface) >= g.surfaces.size() || !(taken[a] || taken[b])) return;
        if (shutCell(o, a) || shutCell(o, b)) return split(surface);  // 3.0.27-beta.50: the slab's, whatever picture
        const int t = g.surfaces[size_t(surface)].texture;
        if (t < 0 || size_t(t) >= g.textures.size() || !fillerTexture(g.textures[size_t(t)])) return;
        if (!pitCell(o, a) && !pitCell(o, b)) split(surface);
    };
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            const size_t at = size_t(y) * size_t(g.width) + size_t(x);
            if (x + 1 < g.width) wall(g.cells[at].right, at, at + 1);
            if (y + 1 < g.height) wall(g.cells[at].front, at, at + size_t(g.width));
        }
    std::vector<uint8_t> own(g.textures.size(), 0);
    for (size_t t = before; t < g.textures.size(); ++t) own[t] = 1;
    return own;
}

namespace {
std::string fileOf(const std::string& name) {  // a picture's file without its folder, its Latin letters small
    const size_t cut = name.find_last_of("\\/");
    std::string file = cut == std::string::npos ? name : name.substr(cut + 1);
    for (char& c : file) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return file;
}

// whether fileOf(name) is `file`, told without a copy: asked a cell at a time, those took a tenth of a map's loading
bool fileIs(const std::string& name, std::string_view file) {
    if (name.size() < file.size()) return false;
    const size_t from = name.size() - file.size();
    if (from > 0 && name[from - 1] != '\\' && name[from - 1] != '/') return false;
    return std::equal(file.begin(), file.end(), name.begin() + std::ptrdiff_t(from),
                      [](char small, char c) { return (c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c) == small; });
}
}  // namespace

bool fillerTexture(const std::string& name) {
    // 3.0.29-beta.18 (the survey 30.12, 4: a black void round the ceilings of prt_in and prt_church): Prontera's own
    // black ones - 21 maps' (gef_tower, geffen_in, morocc_in, moc_castle ...); by the pictures of all the grounds'
    // textures no other is black
    for (const char* f : {"backside.bmp", "black.bmp", "sgid2-side2.bmp", "sgid3-side1.bmp"})
        if (fileIs(name, f)) return true;
    return false;
}

size_t nameFiller(gnd::Ground& g) {
    std::vector<uint8_t> dungeon(g.textures.size(), 0);
    int filler = -1;
    for (size_t t = 0; t < g.textures.size(); ++t) {
        dungeon[t] = fileOf(g.textures[t]) == "gp-lostdun_g03.bmp" ? 1 : 0;
        if (filler < 0 && fillerTexture(g.textures[t])) filler = int(t);
    }
    size_t changed = 0;
    for (gnd::Surface& s : g.surfaces) {
        if (s.texture < 0 || size_t(s.texture) >= dungeon.size() || !dungeon[size_t(s.texture)]) continue;
        const float left = *std::min_element(s.u, s.u + 4), top = *std::min_element(s.v, s.v + 4);
        if (left < kBlackQuarter || top < kBlackQuarter) continue;
        if (filler < 0) filler = int(g.textures.size()), g.textures.push_back("BACKSIDE.BMP");
        s.texture = int16_t(filler), ++changed;
    }
    return changed;
}

bool builtTexture(const std::string& name) {
    static const char* const kBuilt[] = {
        "prt_\xB5\xB5\xBD\xC3",                                  // Prontera's streets
        "gef_0",                                                 // Geffen's
        "glst-cstle", "ingla_cat",                               // Glast Heim's halls, Einbroch's
        "aru_sinwall", "moc_\xBC\xBA\xB3\xBB", "moc_runb",       // a temple's and Morroc's walls
        "\xBE\xCB\xBA\xA3\xB8\xA3\xC5\xB8\xB8\xB6\xC0\xBB",      // Alberta's quays
        "\xBE\xCB\xB5\xA5\xB9\xD9\xB6\xF5\xB9\xD9\xB4\xDA-1",    // Aldebaran's bricks
        "\xBE\xCB\xB5\xA5\xB9\xD9\xB6\xF5\xB9\xD9\xB4\xDA" "2",  // and stones
        "\xB6\xF3\xC7\xEF\xB8\xB6\xC0\xBB",                      // Rachel's streets
        "\xB6\xF3\xC7\xEF\xBD\xC5\xC0\xFC",                      // its temple's floor
        "\xB1\xE2\xBE\xF7\xB5\xB5\xBD\xC3\xB8\xB6\xC0\xBB" "04",  // Lighthalzen's streets
        "\xC0\xFA\xC1\xD6\xB8\xB6\xC0\xBB_05",                   // Niflheim's cobbles
        "\xC0\xFA\xC1\xD6\xBC\xF6\xB5\xB5\xBF\xF8",              // and its cloister's floor
        "\xC1\xDF\xB1\xB9\xB9\xD9\xB4\xDA" "11",                 // Louyang's planks
        "\xC5\xC2\xB1\xB9\xC7\xAE\xB9\xD9\xB4\xDA" "25",         // Ayothaya's slabs
        "\xC5\xC2\xB1\xB9\xC7\xAE\xB9\xD9\xB4\xDA" "27",
        "rc_st", "des_min", "dadami", "mo-",
    };
    const std::string file = fileOf(name);
    return std::any_of(std::begin(kBuilt), std::end(kBuilt),
                       [&file](const char* begins) { return file.rfind(begins, 0) == 0; });
}

float heightAt(const gnd::Ground& g, const Options& o, float cx, float cy) {
    const Plan plan(g, o);
    if (!plan.any()) return 0.0f;
    return plan.height(int(std::lround(cx)), int(std::lround(cy)));
}

std::shared_ptr<Plan> planOf(const gnd::Ground& g, const Options& o) { return std::make_shared<Plan>(g, o); }

std::vector<float> heightsOf(const Plan& plan, int x0, int y0, int x1, int y1, const parallel::For& run) {
    std::vector<float> out;
    if (!plan.any() || x1 < x0 || y1 < y0) return out;
    const size_t across = size_t(x1 - x0 + 1);
    out.resize(across * size_t(y1 - y0 + 1));
    plan.atOnce();
    parallel::inRuns(run, size_t(y1 - y0 + 1), 8, [&](size_t from, size_t to) {
        for (size_t row = from; row < to; ++row)
            for (size_t k = 0; k < across; ++k) out[row * across + k] = plan.height(x0 + int(k), y0 + int(row));
    });
    return out;
}

std::vector<float> heightsOf(const gnd::Ground& g, const Options& o, int x0, int y0, int x1, int y1) {
    return heightsOf(Plan(g, o), x0, y0, x1, y1, o.run);
}

std::vector<float> seaFrame(const gnd::Ground& g, const Options& o) {
    if (o.runs) *o.runs = {};
    if (!o.water || g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return {};
    const Plan plan(g, o);
    if (o.runs) *o.runs = plan.runs();
    return seaOf(g, o, plan);
}

int quadStepOf(int width, int height, int ring, int ox, int oy) {
    const float gapX = float(std::max({0, ox - width, -(ox + kChunkCells)}));
    const float gapY = float(std::max({0, oy - height, -(oy + kChunkCells)}));
    const float d = std::hypot(gapX, gapY);
    if (d > float(ring)) return 0;
    int step = 0;
    while (step + 1 < kSteps && d >= kStepFrom[step + 1]) ++step;
    return 1 << step;
}

terrain::Mesh build(const gnd::Ground& g, const terrain::Atlas& atlas, const terrain::Sun& sun, const Options& o,
                    std::vector<float>* sea, const std::shared_ptr<Plan>& known) {
    terrain::Mesh m;
    if (sea) sea->clear();
    if (o.end) o.end->clear();
    if (o.runs) *o.runs = {};
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return m;
    const std::shared_ptr<Plan> its = known && known->madeFor(g, o) ? known : planOf(g, o);
    Plan& plan = *its;
    if (!plan.any() || plan.hung()) return m;  // 3.0.20-beta.42: a map hung in the sky keeps the sky round it
    if (sea) *sea = seaOf(g, o, plan);
    if (o.seaStats) *o.seaStats = plan.seaStats();
    if (o.runs) *o.runs = plan.runs();
    if (o.end) *o.end = endOf(g, o, plan);
    plan.findMouths();  // 3.0.27-beta.48
    // 3.0.27-beta.62 (F150): the light it lies in - what lies under the water in the mean of the map's, as it was all
    float even = 1.0f;
    {
        float at[2];
        terrain::lightmapUv(atlas, terrain::meanLightCell(g), 0.5f, 0.5f, at);
        const size_t row = size_t(at[1] * float(atlas.height)), column = size_t(at[0] * float(atlas.width));
        const size_t i = row * size_t(atlas.width) + column;
        if (i < atlas.argb.size()) even = float(atlas.argb[i] >> 24) / 255.0f;
    }
    landlight::Field told;
    const landlight::Field* beside = o.landLight;
    if (!beside) {
        told = landlight::fieldOf(g, fillerCellsOf(g, o),
                                  o.water ? o.waterLevel : std::numeric_limits<float>::quiet_NaN(), o.ring);
        beside = &told;
    }
    const float half[2] = {float(g.width) / 2.0f, float(g.height) / 2.0f};
    // 3.0.27-beta.47: the ground's corners in its own light - the land begins in them
    groundcolours::Corners worked;
    const groundcolours::Corners* own = o.light;
    if (!own || own->land.size() != size_t(g.width + 1) * size_t(g.height + 1)) {
        worked = groundcolours::cornersOf(g, sun, fillerCellsOf(g, o),
                                          o.water ? o.waterLevel : std::numeric_limits<float>::quiet_NaN());
        own = &worked;
    }
    const std::vector<float>* normals = o.normals;  // and in its smooth hills' light
    if (normals && normals->size() != size_t(g.width + 1) * size_t(g.height + 1) * 3) normals = nullptr;
    // 3.0.27-beta.53: the map's own ground, where no other is told (Options::shown): its cells but those the land
    // takes, the makers' pits and any other in their filler's picture (a sea's bed)
    std::vector<uint8_t> fillers;
    for (const std::string& name : g.textures) fillers.push_back(fillerTexture(name) ? 1 : 0);
    const std::vector<uint8_t> cliffs = o.shown ? std::vector<uint8_t>{} : landrim::cliffPictures(g);
    const landrim::Shown shownOwn = [&](int x, int y, landrim::Cell& out) {
        if (x < 0 || y < 0 || x >= g.width || y >= g.height || plan.covered(x, y)) return false;
        const size_t at = size_t(y) * size_t(g.width) + size_t(x);
        if (o.pits && at < o.pits->size() && (*o.pits)[at]) return false;
        if (!landrim::cellOf(g, at, out)) return false;
        out.cliff = size_t(out.texture) < cliffs.size() && cliffs[size_t(out.texture)];
        return size_t(out.texture) >= fillers.size() || !fillers[size_t(out.texture)];
    };
    // two places of the lightmaps' atlas in one light as the eye sees it
    const auto alike = [&atlas](const float a[2], const float b[2]) {
        const auto at = [&atlas](const float uv[2]) {
            const int x = int(uv[0] * float(atlas.width)), y = int(uv[1] * float(atlas.height));
            const size_t i = size_t(std::max(y, 0)) * size_t(atlas.width) + size_t(std::max(x, 0));
            return i < atlas.argb.size() ? atlas.argb[i] : 0u;
        };
        const uint32_t p = at(a), q = at(b);
        for (int part = 0; part < 32; part += 8)
            if (std::abs(int((p >> part) & 0xFF) - int((q >> part) & 0xFF)) > kSameLight) return false;
        return true;
    };
    // 3.0.27-beta.58 (F33): a next map's own water over a corner of the land, told with its light or asked for;
    // NaN none ...
    const auto theirWater = [&o, &plan](Corner& c, int cx, int cy) {
        if (c.told) return c.water;
        FarPoint real;
        const bool theirs =
            !plan.aground(cx, cy) && o.farGround && o.farGround(cx, cy, real) && real.share > 0.0f;
        c.told = true;
        c.water = theirs ? plan.runs().at(cx, cy, real.water) : std::numeric_limits<float>::quiet_NaN();
        return c.water;
    };
    // ... and the water seen there: that, or the sea's where its sheet lies on a cell by the corner - the higher of
    // the two (up along -y the less)
    const bool sheet = plan.framed();
    const auto waterOver = [&](Corner& c, int cx, int cy) {
        const float theirs = theirWater(c, cx, cy), sea = sheet ? plan.seaAt(cx, cy) : 0.0f;
        if (!sheet || !(c.height > sea) || theirs <= sea) return theirs;
        for (int k = 0; k < 4; ++k)
            if (plan.sheetOn(cx - (k & 1), cy - (k >> 1))) return sea;
        return theirs;
    };
    // how much of the way from a dry corner to one under `level`, `wide` cells on along (dx, dy), lies dry by the
    // true heights - looked at every four cells, closer where the line goes through -, the lines within `across`
    // cells beside it counted too (kShoreAcross)
    const auto dryPart = [&plan](int ax, int ay, int dx, int dy, int wide, int across, const auto& levelAt) {
        float sum = 0.0f, lines = 0.0f;
        for (int line = -across; line <= across; ++line) {
            const auto under = [&](int k) {
                const int x = ax + dx * k + dy * line, y = ay + dy * k + dx * line;
                return plan.height(x, y) - levelAt(x, y);
            };
            const auto dryOf = [&under](const auto& self, int k, float hk, int m, float hm) -> float {
                const bool same = (hk <= 0.0f) == (hm <= 0.0f);
                if (m - k > (same ? 4 : 1)) {
                    const int mid = (k + m) / 2;
                    const float h = under(mid);
                    return self(self, k, hk, mid, h) + self(self, mid, h, m, hm);
                }
                if (same) return hk <= 0.0f ? float(m - k) : 0.0f;
                return std::fabs(hk <= 0.0f ? hk : hm) / std::fabs(hk - hm);
            };
            const float weight = across && std::abs(line) == across ? 0.5f : 1.0f;
            sum += weight * dryOf(dryOf, 0, under(0), wide, under(wide)) / float(wide), lines += weight;
        }
        return std::clamp(sum / lines, kShoreEnd, 1.0f - kShoreEnd);
    };
    const int start = -((o.ring + kChunkCells - 1) / kChunkCells) * kChunkCells;
    constexpr int kSide = kChunkCells + 1;
    struct Patched {
        uint32_t made = 0;
        landpatches::Shares shares;
    };
    struct Desk {  // what the chunks are worked out on, one after another
        std::vector<Corner> corners = std::vector<Corner>(size_t(kSide) * size_t(kSide));  // 3.0.27-beta.46: its cells'
        std::vector<Patched> patched = std::vector<Patched>(corners.size());  // 3.0.27-beta.67: and the patches there
        std::vector<Worn> worn;                                               // a quad's
        // 3.0.27-beta.58: by a side's first corner - along x, along y
        std::vector<ShorePoint> points[2] = {std::vector<ShorePoint>(corners.size()),
                                             std::vector<ShorePoint>(corners.size())};
        uint32_t number = 0;  // the chunk's
    };
    struct Made {
        int ox = 0, oy = 0;
        std::map<std::pair<uint8_t, int>, Part> parts;  // by the layer, the texture: the order they are drawn in
        FarTile tile;
        BedStats bed;
    };
    const auto makeChunk =
        [&](int ox, int oy, Desk& desk, Made& made) {
            std::vector<Corner>& corners = desk.corners;
            std::vector<Patched>& patched = desk.patched;
            std::vector<Worn>& worn = desk.worn;
            std::vector<ShorePoint>(&points)[2] = desk.points;
            const float gapX = float(std::max({0, ox - g.width, -(ox + kChunkCells)}));
            const float gapY = float(std::max({0, oy - g.height, -(oy + kChunkCells)}));
            const float dmin = std::hypot(gapX, gapY);
            int round[3][3];  // its quads' width and the eight chunks' round it (0: none there)
            for (int k = 0; k < 9; ++k)
                round[k / 3][k % 3] = quadStepOf(g.width, g.height, o.ring, ox + (k % 3 - 1) * kChunkCells,
                                                 oy + (k / 3 - 1) * kChunkCells);
            const int q = round[1][1];
            if (!q) return;
            const uint32_t number = ++desk.number;
            const int n = kChunkCells / q;
            // 3.0.24-beta.61/.62: a neighbour's land (the near ring) - each quad left out whose middle lies on it, a
            // skirt down beside it (a chunk's whole by its middle drew over a neighbour or left a hole beside it)
            const auto onNeighbour = [&o, q](int x, int y) { return o.covered && o.covered(x + q / 2, y + q / 2); };
            const auto onTheirs = [&o](int x, int y) { return o.covered && o.covered(x, y); };  // a cell alone
            const auto drawnOf = [&plan](int x0, int y0, int wide) { return plan.drawnOf(x0, y0, wide); };
            // the coarser next chunk's quad beside a side of ours: by our first or last line, along y (`down`) or x,
            // from k0 cells on
            const auto wholeBeside = [&](bool down, bool last, int k0, int wide) {
                const int off = last ? kChunkCells : -wide;
                return drawnOf(ox + (down ? off : k0), oy + (down ? k0 : off), wide) == Drawn::kWhole;
            };
            // a corner's slope, colours and the next map's by the place alone (3.0.27-beta.46: whatever chunk asks;
            // 3.0.27-beta.26: any cell's corner). 3.0.27-beta.47 (TestHD 22.12: a band of another light along our edge
            // - its corners' colours as the game lights them, times the land's own slope's light once more): whole
            // colours - `ours` the edge's nearest corner's tint, the map's mean from kTintFade cells on (its bed's
            // under the water), by the light of the land's own slope; at the edge itself the very colour the ground
            // ends in. By the near ring's edge its own corners' the same way. `theirs` with no tint of ours: the next
            // maps' pictures carry their own
            const auto lightAt = [&](Corner& c, int cx, int cy) {
                // 3.0.24-beta.83: the sea's bed dark under the water over it - the sheet's, or a next map's own there
                // (the higher of the two: up along -y the less). 3.0.27-beta.59 (F138; yuno_fild05 looking north: the
                // whole plain past the edge black, ra_fild04's south, moc_fild07's west): what lies over it, no other
                // - on a map with no sea no sheet does, however low the land lies under its lake's level
                const float surface = plan.waterAt(cx, cy);
                const bool under = std::isfinite(surface) && c.height > surface;
                float dx = 0.0f, dz = 0.0f;
                plan.slopeAt(cx, cy, !under, dx, dz);
                dx /= g.zoom, dz /= g.zoom;
                const float len = std::sqrt(dx * dx + 1.0f + dz * dz);
                c.normal[0] = dx / len, c.normal[1] = -1.0f / len, c.normal[2] = dz / len;
                const float into[3] = {-c.normal[0], -c.normal[1], -c.normal[2]};
                const bool dry = !under && beside->any();
                const landlight::Look look = dry ? beside->at(float(cx), float(cy)) : landlight::Look{};
                c.light[0] = c.light[1] = dry ? look.light : even, c.own[0] = c.own[1] = look.ours;
                float light[3], by = 1.0f, shade = 1.0f;  // the slope's; the next maps' shadows over it, the water's
                terrain::lightOf(sun, into, light);
                FarPoint real;  // 3.0.24-beta.80 (idea 6): the next maps' own light there
                if (o.farGround && o.farGround(cx, cy, real) && real.share > 0.0f)
                    by *= 1.0f + (real.light - 1.0f) * std::min(real.share, 1.0f);
                // 3.0.27-beta.62: a next map's painted light its own (bright), not ours' mean by as much as theirs
                // is off its own mean
                const bool painted = real.share > 0.0f && real.bright >= 0.0f;
                if (painted) c.light[1] = real.bright, c.own[1] = 0.0f;
                c.told = true;  // 3.0.27-beta.58: theirWater's
                c.water = real.share > 0.0f && !plan.aground(cx, cy) ? plan.runs().at(cx, cy, real.water)
                                                                     : std::numeric_limits<float>::quiet_NaN();
                std::copy_n(real.albedo[0] >= 0.0f ? real.albedo : kEarth, 3, c.albedo);
                // 3.0.25-beta.33 (hugel's rim, the desktop check 11.12: from the camera's height its sea past the
                // east edge near black by its own light one - its sand 22 under, its lightmaps at 255): no darker
                // than the map's own bed by its edge (alberta's black: beta.83's dark as before); over the next
                // maps (their beds not known) beta.83's alone
                if (under) {
                    shade = bedShade(c.height - surface);
                    const EdgePoint& e = plan.edge(cx, cy);
                    const bool raised = e.bed > shade && real.share < 1.0f;
                    if (raised) shade += (e.bed - shade) * (1.0f - std::clamp(real.share, 0.0f, 1.0f));
                    ++made.bed.under;
                    made.bed.raised += raised ? 1 : 0;
                    made.bed.light += raised ? shade : 0.0f;
                }
                shade *= 1.0f - plan.dark(cx, cy);  // 3.0.27-beta.48: by a chasm's way out its black
                for (int k = 0; k < 3; ++k) c.theirs[k] = light[k] * (painted ? 1.0f : by) * shade;
                const auto part = [](uint32_t colour, int k) {
                    return float((colour >> (16 - 8 * k)) & 0xFFu) / 255.0f;
                };
                // by the ring's own ground its corner's (our healed cells' by our very edge too), its tint - a bed's as
                // dark as it lies there - going over to the land's within kTintFade cells
                const float off = plan.distance(cx, cy);
                const uint32_t corner = plan.corner(cx, cy);
                int rx = 0, ry = 0;
                // 3.0.27-beta.59 (F144; moc_fild08 looking south east, pay_fild02 south west: a black slope up out of
                // the water): dry land by its corners with no water by them alone, none of a river's bed's colours -
                // the makers' own near black there, a sea's as dark as it lies deep
                float past = o.ringColour ? plan.ringCorner(cx, cy, groundcolours::kTintFade, !under, rx, ry)
                                          : groundcolours::kTintFade;
                RingCorner rings;
                if (past < groundcolours::kTintFade && !o.ringColour(rx, ry, plan.height(rx, ry), rings))
                    past = groundcolours::kTintFade;
                if (past == 0.0f || off == 0.0f) {
                    for (int k = 0; k < 3; ++k)
                        c.ours[k] = past == 0.0f ? part(rings.colour, k) : part(own->land[corner], k) * by * shade;
                    // the smooth hills' light begins in theirs too
                    if (past == 0.0f)
                        std::copy_n(rings.normal, 3, c.normal);
                    else if (normals)
                        std::copy_n(&(*normals)[size_t(corner) * 3], 3, c.normal);
                    return;
                }
                uint32_t land = under ? own->meanUnder : own->mean;
                if (dry) {
                    land = 0xFF000000u;
                    for (int k = 0; k < 3; ++k)
                        land |= uint32_t(std::clamp(look.tint[k], 0.0f, 1.0f) * 255.0f + 0.5f) << (16 - 8 * k);
                }
                const uint32_t tint = groundcolours::easedTint(own->tint[corner], land, off);
                const float t = smoothBetween(0.0f, 1.0f, past / groundcolours::kTintFade);
                for (int k = 0; k < 3; ++k) {
                    const float ring = part(rings.tint, k), land = part(tint, k) * shade;
                    c.ours[k] = (ring + (land - ring) * t) * light[k] * by;
                }
            };
            const auto between = [](Corner& c, const Corner& a, const Corner& b, float t) {
                const auto mid = [t](float from, float to) { return from + (to - from) * t; };
                c.height = mid(a.height, b.height);
                for (int k = 0; k < 3; ++k) {
                    c.normal[k] = mid(a.normal[k], b.normal[k]), c.albedo[k] = mid(a.albedo[k], b.albedo[k]);
                    c.ours[k] = mid(a.ours[k], b.ours[k]), c.theirs[k] = mid(a.theirs[k], b.theirs[k]);
                }
                for (int k = 0; k < 2; ++k)
                    c.light[k] = mid(a.light[k], b.light[k]), c.own[k] = mid(a.own[k], b.own[k]);
                Tally both;
                both.add(a.mix, 1.0f - t), both.add(b.mix, t);
                c.mix = both.mix(Mix::kMost, 0.0f);
            };
            // 3.0.27-beta.58 (F33): the point the water's line has on the side of `wide` cells from the corner
            // (cx, cy) on, along x or `down` along y (kShoreAcross) - at the very level, in its place's own light
            // (the land bright down to the water: between the corners' it went dark before it), its pictures' shares
            // between theirs. By the near ring's edge where the ring's own ground meets the water, the lines beside
            // it not counted: the land meets the ring in its corners
            const auto pointOn = [&](const auto& corner, int cx, int cy, bool down, int wide) -> const ShorePoint& {
                ShorePoint& p = points[down ? 1 : 0][size_t(cy - oy) * size_t(kSide) + size_t(cx - ox)];
                if (p.made == number) return p;
                p.made = number, p.t = 0.0f;
                const int dx = down ? 0 : 1, dy = down ? 1 : 0, ex = cx + dx * wide, ey = cy + dy * wide;
                Corner &a = corner(corner, cx, cy), &b = corner(corner, ex, ey);
                if (a.height == b.height) return p;
                const bool falls = b.height > a.height;  // towards its end
                Corner &low = falls ? b : a, &high = falls ? a : b;
                const int lx = falls ? ex : cx, ly = falls ? ey : cy, hx = falls ? cx : ex, hy = falls ? cy : ey;
                const auto crossed = [&](float level) { return low.height > level && high.height < level; };
                const bool ours = sheet && crossed(plan.seaAt(lx, ly));
                if (!ours && !crossed(theirWater(low, lx, ly))) return p;  // nearly all
                const float level = waterOver(low, lx, ly);
                if (!crossed(level) || high.height > waterOver(high, hx, hy)) return p;  // under another's, higher
                // 3.0.27-beta.59 (F137): of a next map's off its level its height at the very place - on dry land past
                // where it is told as at the low end
                FarPoint real;
                const bool runs = level == low.water && plan.runs().by(lx, ly) && o.farGround(lx, ly, real);
                const float still = std::isfinite(real.water) ? real.water : level;
                const auto levelAt = [&](int x, int y) { return runs ? plan.runs().at(x, y, still) : level; };
                if (runs && !(high.height < levelAt(hx, hy))) return p;
                const int mx = cx + dx * (wide / 2), my = cy + dy * (wide / 2);
                const bool byRing = onTheirs(mx, my) != onTheirs(mx - dy, my - dx);
                const int across = byRing ? 0 : kShoreAcross;
                const int on = falls ? 1 : -1;
                float dry = dryPart(hx, hy, on * dx, on * dy, wide, across, levelAt);
                const float least = (level - high.height) / (kShoreFall * float(wide));
                if (!byRing) dry = std::max(dry, std::min(least, 1.0f - kShoreEnd));
                p.t = falls ? dry : 1.0f - dry;
                between(p.corner, a, b, p.t);
                p.corner.height = level;
                if (runs) {
                    const int from = std::min(int(p.t * float(wide)), wide - 1);
                    const float a = levelAt(cx + dx * from, cy + dy * from);
                    const float b = levelAt(cx + dx * (from + 1), cy + dy * (from + 1));
                    p.corner.height = a + (b - a) * (p.t * float(wide) - float(from));
                }
                // 3.0.27-beta.59: of the dry land's corner beside it, not of a drowned one's
                const int along = int(falls ? std::floor(p.t * float(wide)) : std::ceil(p.t * float(wide)));
                lightAt(p.corner, cx + dx * along, cy + dy * along);
                return p;
            };
            // a cells' corner of the chunk. 3.0.27-beta.34 (TestHD 18.12 over gef_fild13: thin sky-coloured lines
            // across the far land; the census: 68 corners on the seams of two quad sizes more than the skirts' kSkirt
            // off the coarser chunk's edge, 57 at most): one on an edge by a coarser chunk on that one's edge line -
            // no crack between two sizes however steep the land (the skirts hang the rest); 3.0.27-beta.46: its light
            // and its pictures' shares on that line too - no line of another shade; 3.0.27-beta.58: the line by way
            // of the water's point on it
            const auto cornerOf = [&](const auto& self, int cx, int cy) -> Corner& {
                const int kx = cx - ox, ky = cy - oy;
                Corner& c = corners[size_t(ky) * size_t(kSide) + size_t(kx)];
                if (c.made == number) return c;
                c.made = number, c.told = false;
                const int col = kx == 0 ? 0 : kx == kChunkCells ? 2 : 1, row = ky == 0 ? 0 : ky == kChunkCells ? 2 : 1;
                if ((col == 1) != (row == 1)) {  // on an edge, off its ends
                    const int coarse = col == 1 ? round[row][1] : round[1][col], k = col == 1 ? kx : ky;
                    const int k0 = coarse > q ? k / coarse * coarse : k;
                    if (k0 < k && wholeBeside(row == 1, std::max(col, row) == 2, k0, coarse)) {
                        const Corner& a = col == 1 ? self(self, ox + k0, cy) : self(self, cx, oy + k0);
                        const Corner& b = col == 1 ? self(self, ox + k0 + coarse, cy)
                                                   : self(self, cx, oy + k0 + coarse);
                        const ShorePoint& p = col == 1 ? pointOn(self, ox + k0, cy, false, coarse)
                                                       : pointOn(self, cx, oy + k0, true, coarse);
                        const float t = float(k - k0) / float(coarse);
                        if (p.t <= 0.0f)
                            between(c, a, b, t);
                        else if (t < p.t)
                            between(c, a, p.corner, t / p.t);
                        else
                            between(c, p.corner, b, (t - p.t) / (1.0f - p.t));
                        return c;
                    }
                }
                c.height = plan.height(cx, cy);
                lightAt(c, cx, cy);
                if (kx % q == 0 && ky % q == 0) {
                    int wide = q;  // the widest quads' meeting there
                    for (int b = std::min(row, 1); b <= std::max(row, 1); ++b)
                        for (int a = std::min(col, 1); a <= std::max(col, 1); ++a) wide = std::max(wide, round[b][a]);
                    c.mix = plan.mixAt(cx, cy, wide);
                    return c;
                }
                // a cell's of a quad drawn cell by cell: the pictures' shares between the quad's corners'
                const float tx = float(kx % q) / float(q), ty = float(ky % q) / float(q);
                Tally all;
                for (int k = 0; k < 4; ++k) {
                    const float weight = ((k & 1) ? tx : 1.0f - tx) * ((k >> 1) ? ty : 1.0f - ty);
                    if (weight > 0.0f)
                        all.add(self(self, cx - kx % q + (k & 1) * q, cy - ky % q + (k >> 1) * q).mix, weight);
                }
                c.mix = all.mix(Mix::kMost, 0.0f);
                return c;
            };
            // 3.0.24-beta.155: the chunk's own picture of the next maps, asked at its first quad on them
            FarTile& tile = made.tile;
            bool tileAsked = false;
            // a picture's number among the renderer's textures; 3.0.24-beta.92: over the next maps the plain picture;
            // 3.0.24-beta.155 (R-PE6GJP): the chunk's own picture of theirs, else the plain one
            const auto textureOf = [&](int16_t picture) {
                const auto named = [&o](int t) { return t >= 0 && o.landTextures >= 0 ? o.landTextures + t : t; };
                if (picture != kNextMaps) return named(picture);
                if (o.farTile && !tileAsked) tile = o.farTile(ox, oy, dmin), tileAsked = true;
                return tile.texture >= 0 ? tile.texture : o.farTexture >= 0 ? o.farTexture
                                                                            : named(plan.picture(ox, oy, false));
            };
            std::map<std::pair<uint8_t, int>, Part>& parts = made.parts;
            // 3.0.27-beta.67 (F161): the patches a picture lies in at a place, a cells' corner's kept
            const auto patchesAt = [&](float cx, float cy, float deep) {
                const int i = int(std::lround(cx)), j = int(std::lround(cy));
                float off = 0.0f;  // by the ground: in one piece
                if (o.patches) off = o.landPictures ? o.landPictures->offOf(i, j) : plan.distance(i, j);
                return landpatches::at(cx, cy, off, deep, o.seed);
            };
            const auto patchesOf = [&](int cx, int cy) -> const landpatches::Shares& {
                Patched& kept = patched[size_t(cy - oy) * size_t(kSide) + size_t(cx - ox)];
                if (kept.made == number) return kept.shares;
                Corner& c = cornerOf(cornerOf, cx, cy);
                kept.made = number, kept.shares = patchesAt(float(cx), float(cy), c.height - waterOver(c, cx, cy));
                return kept.shares;
            };
            // how much of what a quad wears shows at a corner over all it wears before it: with each so, all of them as
            // much as their shares
            const auto showsAt = [](const Worn& worn, const Mix& mix, const landpatches::Shares& in) {
                float before = 0.0f, share = 0.0f;
                for (int k = 0; k < mix.n && mix.of[k] < worn.picture; ++k) before += mix.share[k];
                const float whole = mix.shareOf(worn.picture);
                if (worn.picture == kNextMaps) {
                    share = whole;
                } else {
                    for (int k = 0; k < in.n && in.kind[k] <= worn.kind; ++k) {
                        if (in.kind[k] < worn.kind)
                            before += whole * in.share[k];
                        else if (in.patch[k] == worn.patch)
                            share = whole * in.share[k];
                    }
                }
                return share > 0.0f ? share / (before + share) : 0.0f;
            };
            // a corner's vertex in a picture - whole, or as much of it as shows over those before it
            const auto vertexAt = [&](Part& part, uint8_t layer, const Worn& worn, const Corner& c,
                                      const landpatches::Shares& in, float cx, float cy) -> uint32_t {
                const int16_t picture = worn.picture;
                terrain::Vertex v{};
                v.pos[0] = (cx - half[0]) * g.zoom;
                v.pos[1] = v.plain = c.height;
                v.pos[2] = (cy - half[1]) * g.zoom;
                std::copy_n(c.normal, 3, v.normal);
                const bool theirs = picture == kNextMaps, tiled = theirs && tile.texture >= 0;
                const float shows = layer == terrain::kSoft ? showsAt(worn, c.mix, in) : 1.0f;
                v.color = uint32_t(std::clamp(shows, 0.0f, 1.0f) * 255.0f + 0.5f) << 24;
                const bool named = !theirs || (!tiled && o.farTexture < 0);  // in one of the ground's pictures
                for (int k = 0; k < 3; ++k) {  // 3.0.24-beta.92: the next map's own colour, a chunk's own picture grey
                    const float part = named ? c.ours[k] : tiled ? c.theirs[k] : c.theirs[k] * c.albedo[k];
                    v.color |= uint32_t(std::clamp(part, 0.0f, 1.0f) * 255.0f + 0.5f) << (16 - 8 * k);
                }
                const float span = theirs ? 0.25f : plan.spanOf(picture);
                v.uv[0] = tiled ? fartiles::uvOf(cx - float(ox), kChunkCells, tile.side) : cx * span;
                v.uv[1] = tiled ? fartiles::uvOf(cy - float(oy), kChunkCells, tile.side) : cy * span;
                if (worn.kind) landpatches::turn(worn.patch, v.uv[0], v.uv[1]);
                terrain::lightRampUv(atlas, c.light[named ? 0 : 1], c.own[named ? 0 : 1], v.lm);
                part.vertices.push_back(v);
                return uint32_t(part.vertices.size() - 1);
            };
            const auto vertexOf = [&](Part& part, uint8_t layer, const Worn& worn, int cx, int cy) -> uint32_t {
                std::vector<int32_t>& grid = part.grid[worn.kind];
                std::vector<int32_t>& patch = part.patch[worn.kind];
                if (grid.empty())
                    grid.assign(size_t(kSide) * size_t(kSide), -1), patch.assign(size_t(kSide) * size_t(kSide), 0);
                const size_t place = size_t(cy - oy) * size_t(kSide) + size_t(cx - ox);
                if (grid[place] < 0 || patch[place] != worn.patch) {
                    grid[place] = int32_t(vertexAt(part, layer, worn, cornerOf(cornerOf, cx, cy), patchesOf(cx, cy),
                                                   float(cx), float(cy)));
                    patch[place] = worn.patch;
                }
                return uint32_t(grid[place]);
            };
            // 3.0.27-beta.36 (TestHD 18.12 on .35 over gef_fild13's NE corner: teeth along the foot of the land easing
            // down off Geffen's edge to the lake - the foot on a slant across quads all split on their other diagonal,
            // one triangle of each on the slope and one off it): a quad's two triangles split along its flatter
            // diagonal - a crease on a slant held by their edges (ties as before: b-c)
            const auto quadOf = [](Part& part, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
                const std::vector<terrain::Vertex>& v = part.vertices;
                if (std::fabs(v[a].pos[1] - v[d].pos[1]) < std::fabs(v[b].pos[1] - v[c].pos[1]))
                    part.indices.insert(part.indices.end(), {a, b, d, a, d, c});
                else
                    part.indices.insert(part.indices.end(), {a, b, c, b, d, c});
            };
            // 3.0.27-beta.58 (F33): a side of the quads here with the water's point on it - on a coarser chunk's edge
            // that one's, where it falls within this side; none: no corner
            struct Side {
                float t = 0.0f;
                const Corner* corner = nullptr;
            };
            const auto sideOf = [&](int cx, int cy, bool down) -> Side {
                const int line = down ? cx - ox : cy - oy, k = down ? cy - oy : cx - ox;
                int coarse = q;
                if (line == 0) coarse = std::max(q, down ? round[1][0] : round[0][1]);
                if (line == kChunkCells) coarse = std::max(q, down ? round[1][2] : round[2][1]);
                if (coarse > q && !wholeBeside(down, line > 0, k / coarse * coarse, coarse)) coarse = q;
                if (coarse < 2) return {};
                const int k0 = k / coarse * coarse;
                const ShorePoint& p = pointOn(cornerOf, down ? cx : ox + k0, down ? oy + k0 : cy, down, coarse);
                const float t = (p.t * float(coarse) - float(k - k0)) / float(q);
                return p.t > 0.0f && t > 1e-4f && t < 1.0f - 1e-4f ? Side{t, &p.corner} : Side{};
            };
            // how much a triangle falls a unit of its ground, squared
            const auto fallOf = [](const Part& part, uint32_t i, uint32_t j, uint32_t k) {
                const float *p = part.vertices[i].pos, *u = part.vertices[j].pos, *v = part.vertices[k].pos;
                const float ux = u[0] - p[0], uh = u[1] - p[1], uz = u[2] - p[2];
                const float vx = v[0] - p[0], vh = v[1] - p[1], vz = v[2] - p[2];
                const float area = ux * vz - vx * uz, dx = uh * vz - vh * uz, dz = vh * ux - uh * vx;
                return (dx * dx + dz * dz) / std::max(area * area, 1e-6f);
            };
            // the quad of the corners c round it (north west, north east, south east, south west), a point p on each
            // side after its corner or -1: two of them (nearly all) - cut along the line between them, a half of four
            // corners the way its steeper triangle falls the less (along the flatter diagonal, F30's rule: a sliver
            // between a point by a high corner and one at the far end of the next side - an upright wall); one - in
            // triangles from it; more (a ford, a spit) - round the vertex `middle` gives
            const auto shoreQuad = [&fallOf](Part& part, const uint32_t (&c)[4], const int64_t (&p)[4],
                                             const auto& middle) {
                const auto tri = [&part](uint32_t i, uint32_t j, uint32_t k) {
                    part.indices.insert(part.indices.end(), {i, j, k});
                };
                int on[4], n = 0;
                for (int k = 0; k < 4; ++k)
                    if (p[k] >= 0) on[n++] = k;
                if (n == 1) {
                    for (int k = 1; k < 4; ++k) tri(uint32_t(p[on[0]]), c[(on[0] + k) & 3], c[(on[0] + k + 1) & 3]);
                } else if (n == 2) {
                    for (int half = 0; half < 2; ++half) {  // from a point round the corners after it to the other
                        const int from = on[half], corners = (on[1 - half] - from) & 3;
                        const uint32_t a = uint32_t(p[from]), b = uint32_t(p[on[1 - half]]);
                        const uint32_t first = c[(from + 1) & 3], last = c[(from + corners) & 3];
                        if (corners == 1) tri(a, first, b);
                        if (corners == 3) tri(first, c[(from + 2) & 3], last);
                        if (corners == 1) continue;
                        const float byA = std::max(fallOf(part, a, first, last), fallOf(part, a, last, b));
                        const float byB = std::max(fallOf(part, a, first, b), fallOf(part, first, last, b));
                        if (byA < byB)
                            tri(a, first, last), tri(a, last, b);
                        else
                            tri(a, first, b), tri(first, last, b);
                    }
                } else {
                    const uint32_t mid = middle();
                    for (int k = 0; k < 4; ++k) {
                        const uint32_t a = c[k], b = c[(k + 1) & 3];
                        if (p[k] < 0)
                            tri(a, b, mid);
                        else
                            tri(a, uint32_t(p[k]), mid), tri(uint32_t(p[k]), b, mid);
                    }
                }
            };
            // an edge's face hanging `down` units (a skirt, a curtain)
            const auto hang = [](Part& part, uint32_t p0, uint32_t p1, float down) {
                const auto under = [&part, down](uint32_t from) {
                    terrain::Vertex v = part.vertices[from];
                    v.pos[1] += down;
                    v.plain = v.pos[1];
                    part.vertices.push_back(v);
                    return uint32_t(part.vertices.size() - 1);
                };
                const uint32_t u0 = under(p0), u1 = under(p1);
                part.indices.insert(part.indices.end(), {p0, p1, u0, p1, u1, u0});
            };
            // 3.0.27-beta.26 (moc_fild12 on TestHD 17.12: thin straight light strips in the sea along the far edges
            // of the sea's neighbours - the sky through the land; the census: 911 cells in 201 quads of 2-8 cells):
            // each quad's cells on a neighbour - wholly on it left out, partly drawn cell by cell where off it (by its
            // middle the whole was left out - a hole beside the neighbour up to q/2 wide - or drawn over its edge)
            std::vector<int> onCells;
            if (q > 1 && o.covered) {
                onCells.assign(size_t(n) * size_t(n), 0);
                for (int j = 0; j < n; ++j)
                    for (int i = 0; i < n; ++i)
                        for (int y = oy + j * q; y < oy + (j + 1) * q; ++y)
                            for (int x = ox + i * q; x < ox + (i + 1) * q; ++x)
                                onCells[size_t(j) * size_t(n) + size_t(i)] += o.covered(x, y) ? 1 : 0;
            }
            const auto onOf = [&onCells, n](int i, int j) {  // -1: not counted (a step of 1, or off the chunk)
                if (onCells.empty() || i < 0 || j < 0 || i >= n || j >= n) return -1;
                return onCells[size_t(j) * size_t(n) + size_t(i)];
            };
            const auto pastRing = [&](float mx, float my) {
                const float bx = std::clamp(mx, 0.0f, float(g.width)), by = std::clamp(my, 0.0f, float(g.height));
                return std::hypot(mx - bx, my - by) > float(o.ring);
            };
            // 3.0.27-beta.53 (F107): by the ground's edge its own cells first, the light painted on them too, mirrored
            // over it, dying out over the land's pictures and its even light (core/land_rim) - but where the land has
            // the very same picture and light
            const auto landAt = [&](int x, int y) {
                return plan.covered(x, y) && !onTheirs(x, y) && !pastRing(float(x) + 0.5f, float(y) + 0.5f);
            };
            const landrim::Rim rim(q <= kRimQuads ? (o.shown ? o.shown : shownOwn) : landrim::Shown{}, landAt, ox, oy,
                                   kChunkCells, nullptr, o.laid);
            struct Rimmed {
                const landrim::Rim::Quad* quad;
                float light[4][2];  // its corners' places in the atlas
            };
            std::vector<Rimmed> rimmed;
            std::vector<uint8_t> split;  // the land's quads of 2 cells and more it lies on
            for (const landrim::Rim::Quad& r : rim.quads) {
                if (r.cell.texture < 0) continue;
                Rimmed over;
                over.quad = &r;
                bool same = true;
                for (int k = 0; k < 4; ++k) {
                    const int own = k ^ r.turned;
                    const Corner& c = cornerOf(cornerOf, r.x + (k & 1), r.y + (k >> 1));
                    float lands[2];
                    terrain::lightRampUv(atlas, c.light[0], c.own[0], lands);
                    if (r.cell.lightmap >= 0)
                        terrain::lightmapUv(atlas, r.cell.lightmap, float(own & 1), float(own >> 1), over.light[k]);
                    else
                        std::copy_n(lands, 2, over.light[k]);
                    same = same && c.mix.n == 1 && int(c.mix.of[0]) == r.cell.texture && alike(over.light[k], lands);
                }
                if (same) continue;
                rimmed.push_back(over);
                if (q == 1) continue;
                split.resize(size_t(n) * size_t(n), 0);
                split[size_t((r.y - oy) / q) * size_t(n) + size_t((r.x - ox) / q)] = 1;
            }
            for (int k = 0; q > 1 && o.covered && k < n * n; ++k) {  // those by a neighbour's uneven edge
                if (onOf(k % n, k / n) > 0 || drawnOf(ox + k % n * q, oy + k / n * q, q) != Drawn::kCells) continue;
                split.resize(size_t(n) * size_t(n), 0);
                split[size_t(k)] = 1;
            }
            // a quad of the land drawn cell by cell: partly on a neighbour or by its uneven edge, or the rim over it
            // (on its very triangles)
            const auto byCells = [&](int i, int j) {
                if (i < 0 || j < 0 || i >= n || j >= n) return false;
                return onOf(i, j) > 0 || (!split.empty() && split[size_t(j) * size_t(n) + size_t(i)] != 0);
            };
            // 3.0.27-beta.58 (F33, gef_fild13's isle by 305,208: a line of light down to the water): and one beside
            // it in the next chunk, of the same width - partly on a neighbour
            const auto byCellsBeside = [&](int i, int j) {
                if (i >= 0 && j >= 0 && i < n && j < n) return byCells(i, j);
                if (round[j < 0 ? 0 : j < n ? 1 : 2][i < 0 ? 0 : i < n ? 1 : 2] != q) return false;
                return drawnOf(ox + i * q, oy + j * q, q) == Drawn::kCells;
            };
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    const int x0 = ox + i * q, y0 = oy + j * q;
                    // the ground's own, or a hole it closes round (q 1 wherever a chunk touches the rectangle)
                    if (q == 1 && !plan.covered(x0, y0)) continue;
                    const int on = onOf(i, j);
                    if (on < 0 ? onNeighbour(x0, y0) : on == q * q) continue;
                    const bool partly = byCells(i, j);
                    if (!partly && pastRing(float(x0) + 0.5f * float(q), float(y0) + 0.5f * float(q))) continue;
                    // 3.0.27-beta.45: plain pictures of the edge's cells alike; 3.0.27-beta.46: those with a share at
                    // any of its corners, in their order - the first whole, each next softly over it
                    worn.clear();
                    for (int k = 0; k < 4; ++k) {
                        const int cx = x0 + (k & 1) * q, cy = y0 + (k >> 1) * q;
                        const Mix& mix = cornerOf(cornerOf, cx, cy).mix;
                        const landpatches::Shares& in = patchesOf(cx, cy);
                        for (int t = 0; t < mix.n; ++t)
                            for (int p = 0; p < in.n; ++p) {
                                Worn its{mix.of[t], 0, 0, mix.share[t]};
                                if (mix.of[t] != kNextMaps)
                                    its = {mix.of[t], in.kind[p], in.patch[p], mix.share[t] * in.share[p]};
                                const auto same = std::find_if(worn.begin(), worn.end(), [&](const Worn& w) {
                                    if (w.picture != its.picture || w.kind != its.kind) return false;
                                    return w.patch == its.patch || q > kEachPatch;
                                });
                                if (same == worn.end())
                                    worn.push_back(its);
                                else if (same->share < its.share)
                                    *same = its;
                            }
                    }
                    std::sort(worn.begin(), worn.end());
                    // 3.0.27-beta.58 (F33): the water's points on its north, east, south, west side; beside a quad
                    // drawn cell by cell where the line meets those cells' side, in the light there - they have no
                    // corner at a point of ours: a jog of the line, a step of light down to it
                    Side sides[4];
                    Corner beside[4];
                    for (int k = 0; k < 4 && !partly; ++k) {
                        const int cx = x0 + (k == 1 ? q : 0), cy = y0 + (k == 2 ? q : 0), dx = k & 1 ? 0 : 1;
                        sides[k] = sideOf(cx, cy, dx == 0);
                        if (!sides[k].corner || !byCellsBeside(i + (k == 1) - (k == 3), j + (k == 2) - (k == 0)))
                            continue;
                        const float level = sides[k].corner->height;
                        for (int c = 0; c < q; ++c) {
                            const Corner& a = cornerOf(cornerOf, cx + dx * c, cy + (1 - dx) * c);
                            const Corner& b = cornerOf(cornerOf, cx + dx * (c + 1), cy + (1 - dx) * (c + 1));
                            if ((a.height > level) == (b.height > level)) continue;
                            const float t = (level - a.height) / (b.height - a.height);
                            const float way = (float(c) + t) / float(q);
                            between(beside[k], a, b, t);
                            beside[k].height = level;
                            sides[k] = way > 1e-4f && way < 1.0f - 1e-4f ? Side{way, &beside[k]} : Side{};
                            break;
                        }
                    }
                    const bool shore = sides[0].corner || sides[1].corner || sides[2].corner || sides[3].corner;
                    for (size_t w = 0; w < worn.size(); ++w) {
                        const uint8_t layer = w ? terrain::kSoft : terrain::kGround;
                        const Worn& wears = worn[w];
                        Part& part = parts[{layer, textureOf(wears.picture)}];
                        const auto at = [&](int cx, int cy) { return vertexOf(part, layer, wears, cx, cy); };
                        if (partly) {  // its cells off the neighbour, each its own corners; skirts down by the
                            // neighbour and along the quad's sides (the larger quads beside them their corners q apart)
                            for (int cy = y0; cy < y0 + q; ++cy)
                                for (int cx = x0; cx < x0 + q; ++cx) {
                                    if (onTheirs(cx, cy)) continue;
                                    if (pastRing(float(cx) + 0.5f, float(cy) + 0.5f)) continue;
                                    const uint32_t a = at(cx, cy), b = at(cx + 1, cy);
                                    const uint32_t c = at(cx, cy + 1), d = at(cx + 1, cy + 1);
                                    quadOf(part, a, b, c, d);
                                    if (cx == x0 || onTheirs(cx - 1, cy)) hang(part, a, c, kSkirt);
                                    if (cx == x0 + q - 1 || onTheirs(cx + 1, cy)) hang(part, b, d, kSkirt);
                                    if (cy == y0 || onTheirs(cx, cy - 1)) hang(part, a, b, kSkirt);
                                    if (cy == y0 + q - 1 || onTheirs(cx, cy + 1)) hang(part, c, d, kSkirt);
                                }
                            continue;
                        }
                        const uint32_t a = at(x0, y0), b = at(x0 + q, y0), c = at(x0, y0 + q), d = at(x0 + q, y0 + q);
                        int64_t point[4] = {-1, -1, -1, -1};  // the vertices of the water's points on its sides
                        if (!shore) {
                            quadOf(part, a, b, c, d);
                        } else {
                            for (int k = 0; k < 4; ++k) {
                                if (!sides[k].corner) continue;
                                const float way = sides[k].t * float(q);
                                const float px = float(x0) + (k & 1 ? (k == 1 ? float(q) : 0.0f) : way);
                                const float py = float(y0) + (k & 1 ? way : (k == 2 ? float(q) : 0.0f));
                                point[k] = int64_t(
                                    vertexAt(part, layer, wears, *sides[k].corner, patchesAt(px, py, 0.0f), px, py));
                            }
                            shoreQuad(part, {a, b, d, c}, point, [&] {  // its middle's own height and light
                                Corner mid;
                                Tally all;
                                for (int k = 0; k < 4; ++k)
                                    all.add(cornerOf(cornerOf, x0 + (k & 1) * q, y0 + (k >> 1) * q).mix, 0.25f);
                                mid.mix = all.mix(Mix::kMost, 0.0f);
                                const int cx = x0 + q / 2, cy = y0 + q / 2;
                                mid.height = plan.height(cx, cy);
                                lightAt(mid, cx, cy);
                                return vertexAt(part, layer, wears, mid, patchesOf(cx, cy), float(cx), float(cy));
                            });
                        }
                        const auto skirt = [&](int side, uint32_t from, uint32_t to) {
                            if (point[side] < 0) return hang(part, from, to, kSkirt);
                            const uint32_t mid = uint32_t(point[side]);
                            hang(part, from, mid, kSkirt), hang(part, mid, to, kSkirt);
                        };
                        // the chunk's edges a skirt down; where the ground begins a curtain
                        if (i == 0 || onNeighbour(x0 - q, y0) || byCells(i - 1, j)) skirt(3, a, c);
                        if (i == n - 1 || onNeighbour(x0 + q, y0) || byCells(i + 1, j)) skirt(1, b, d);
                        if (j == 0 || onNeighbour(x0, y0 - q) || byCells(i, j - 1)) skirt(0, a, b);
                        if (j == n - 1 || onNeighbour(x0, y0 + q) || byCells(i, j + 1)) skirt(2, c, d);
                        if (q == 1) {  // 3.0.20-beta.42: by the ground's own cells, wherever they lie
                            if (plan.ground(x0 - 1, y0)) hang(part, a, c, kCurtain);  // the ground west of it
                            if (plan.ground(x0 + 1, y0)) hang(part, b, d, kCurtain);  // east
                            if (plan.ground(x0, y0 - 1)) hang(part, a, b, kCurtain);  // north
                            if (plan.ground(x0, y0 + 1)) hang(part, c, d, kCurtain);  // south
                        }
                    }
                }
            for (const Rimmed& over : rimmed) {
                const landrim::Rim::Quad& r = *over.quad;
                Part& part = parts[{terrain::kRim, r.cell.texture}];
                const uint32_t first = uint32_t(part.vertices.size());
                for (int k = 0; k < 4; ++k) {
                    const int cx = r.x + (k & 1), cy = r.y + (k >> 1);
                    const Corner& c = cornerOf(cornerOf, cx, cy);
                    terrain::Vertex v{};
                    v.pos[0] = (float(cx) - half[0]) * g.zoom;
                    v.pos[1] = v.plain = c.height;
                    v.pos[2] = (float(cy) - half[1]) * g.zoom;
                    std::copy_n(c.normal, 3, v.normal);
                    v.color = uint32_t(rim.shows(cx, cy) * 255.0f + 0.5f) << 24;
                    for (int ch = 0; ch < 3; ++ch)
                        v.color |= uint32_t(std::clamp(c.ours[ch], 0.0f, 1.0f) * 255.0f + 0.5f) << (16 - 8 * ch);
                    v.uv[0] = r.cell.u[k], v.uv[1] = r.cell.v[k];
                    std::copy_n(over.light[k], 2, v.lm);
                    part.vertices.push_back(v);
                }
                quadOf(part, first, first + 1, first + 2, first + 3);
            }
            for (auto& t : parts)  // of no use from here on
                for (int k = 0; k < landpatches::kMost; ++k)
                    std::vector<int32_t>().swap(t.second.grid[k]), std::vector<int32_t>().swap(t.second.patch[k]);
        };
    const auto put = [&](const Made& made) {
        if (o.bedStats) {
            o.bedStats->under += made.bed.under, o.bedStats->raised += made.bed.raised;
            o.bedStats->light += made.bed.light;
        }
        const int tile = made.tile.texture >= 0 && o.farTileKept ? o.farTileKept(made.tile) : -1;
        if (made.parts.empty()) return;
        terrain::Chunk ch;
        ch.cellX = made.ox;
        ch.cellY = made.oy;
        ch.firstVertex = uint32_t(m.vertices.size());
        ch.firstBatch = uint32_t(m.batches.size());
        for (int k = 0; k < 3; ++k) ch.lo[k] = 1e30f, ch.hi[k] = -1e30f;
        for (const auto& t : made.parts) {
            terrain::Batch batch;
            batch.texture = tile >= 0 && t.first.second == made.tile.texture ? tile : t.first.second;
            batch.layer = t.first.first;
            batch.firstVertex = uint32_t(m.vertices.size());
            batch.vertexCount = uint32_t(t.second.vertices.size());
            batch.firstIndex = uint32_t(m.indices.size());
            batch.indexCount = uint32_t(t.second.indices.size());
            for (const terrain::Vertex& v : t.second.vertices)
                for (int k = 0; k < 3; ++k)
                    ch.lo[k] = std::min(ch.lo[k], v.pos[k]), ch.hi[k] = std::max(ch.hi[k], v.pos[k]);
            m.vertices.insert(m.vertices.end(), t.second.vertices.begin(), t.second.vertices.end());
            m.indices.insert(m.indices.end(), t.second.indices.begin(), t.second.indices.end());
            m.batches.push_back(batch);
        }
        ch.vertexCount = uint32_t(m.vertices.size()) - ch.firstVertex;
        ch.batchCount = uint32_t(m.batches.size()) - ch.firstBatch;
        m.chunks.push_back(ch);
    };
    // 3.0.27-beta.70 (F167): each chunk by itself, kSome of them one piece of work; into the mesh in their order
    std::vector<std::pair<int, int>> chunks;
    for (int oy = start; oy < g.height + o.ring; oy += kChunkCells)
        for (int ox = start; ox < g.width + o.ring; ox += kChunkCells)
            if (quadStepOf(g.width, g.height, o.ring, ox, oy)) chunks.emplace_back(ox, oy);
    constexpr size_t kSome = 4, kRound = 128;
    parallel::Lent<Desk> desks;
    plan.atOnce();
    parallel::inOrder<std::vector<Made>>(
        o.run, (chunks.size() + kSome - 1) / kSome, kRound,
        [&](size_t some) {
            std::vector<Made> made(std::min(kSome, chunks.size() - some * kSome));
            std::unique_ptr<Desk> desk = desks.take();
            for (size_t k = 0; k < made.size(); ++k) {
                std::tie(made[k].ox, made[k].oy) = chunks[some * kSome + k];
                makeChunk(made[k].ox, made[k].oy, *desk, made[k]);
            }
            desks.giveBack(std::move(desk));
            return made;
        },
        [&](size_t, std::vector<Made>&& made) {
            for (const Made& one : made) put(one);
        });
    return m;
}

}  // namespace uagfx::outskirts
