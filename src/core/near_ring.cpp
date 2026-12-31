#include "core/near_ring.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <cstring>
#include <string>
#include <tuple>
#include <unordered_map>

#include "core/as_laid.hpp"
#include "core/outdoors.hpp"
#include "core/seam_carry.hpp"
#include "core/slant_sweeps.hpp"

namespace uagfx::nearring {
namespace {

// 3.0.29-beta.46: a number of all a lightmap's bytes
uint64_t printOf(const gnd::Lightmap& l) {
    static_assert(sizeof(gnd::Lightmap) == 256, "its bytes alone");
    uint64_t words[32], h = 0x9E3779B97F4A7C15ull;
    std::memcpy(words, &l, sizeof words);
    for (const uint64_t v : words) {
        h = (h ^ v) * 0xFF51AFD7ED558CCDull;
        h ^= h >> 32;
    }
    return h;
}

// the neighbours' lightmaps in the merged ones: one alike to another of theirs once
class Lights {
public:
    explicit Lights(size_t most) {
        size_t n = 16;
        while (n < most * 2) n *= 2;
        slots_.resize(n);
    }
    int of(std::vector<gnd::Lightmap>& all, const gnd::Lightmap& one, uint64_t print) {
        for (size_t at = size_t(print) & (slots_.size() - 1);; at = (at + 1) & (slots_.size() - 1)) {
            Slot& s = slots_[at];
            if (s.number < 0) {
                s.print = print, s.number = int(all.size());
                all.push_back(one);
                return s.number;
            }
            if (s.print == print && std::memcmp(&all[size_t(s.number)], &one, sizeof one) == 0) return s.number;
        }
    }

private:
    struct Slot {
        uint64_t print = 0;
        int number = -1;
    };
    std::vector<Slot> slots_;
};

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

constexpr float kKeepWet = 1.0f;  // a corner kept this far on its side of its water at the most (easeBetween, stitch)

}  // namespace

namespace {

// a piece's first cell in our grid
void firstCell(const gnd::Ground& ours, const Piece& p, int& x, int& y) {
    x = int(std::lround(float(ours.width) * 0.5f + p.dx * 0.5f - float(p.g->width) * 0.5f));
    y = int(std::lround(float(ours.height) * 0.5f + p.dz * 0.5f - float(p.g->height) * 0.5f));
}

float medianOf(const gnd::Ground& g) {
    std::vector<float> ys;
    for (const gnd::Cell& c : g.cells)
        if (c.top >= 0) ys.insert(ys.end(), c.h, c.h + 4);
    if (ys.empty()) return 0.0f;
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() / 2), ys.end());
    return ys[ys.size() / 2];
}

// 3.0.24-beta.81: the median of its dry land's corners (over its water, up is -y) - all of them with no water or a
// tenth of them dry at most
float dryMedianOf(const gnd::Ground& g, bool water, float level) {
    if (!water) return medianOf(g);
    std::vector<float> ys;
    size_t all = 0;
    for (const gnd::Cell& c : g.cells)
        if (c.top >= 0)
            for (const float y : c.h) {
                ++all;
                if (y < level) ys.push_back(y);
            }
    if (ys.size() * 10 <= all) return medianOf(g);
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() / 2), ys.end());
    return ys[ys.size() / 2];
}

// 3.0.27-beta.58 (F124): whether any of its own ground, not the makers' filler, lies under its water
bool showsWater(const gnd::Ground& g, float level) {
    std::vector<uint8_t> filler(g.textures.size(), 0);
    for (size_t t = 0; t < filler.size(); ++t) filler[t] = outskirts::fillerTexture(g.textures[t]) ? 1 : 0;
    return std::any_of(g.cells.begin(), g.cells.end(), [&](const gnd::Cell& c) {
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return false;
        const int t = g.surfaces[size_t(c.top)].texture;
        if (t >= 0 && size_t(t) < filler.size() && filler[size_t(t)]) return false;
        return c.h[0] > level || c.h[1] > level || c.h[2] > level || c.h[3] > level;  // up is -y
    });
}

}  // namespace

float shownWater(const gnd::Ground& g, bool known, int type, float level) {
    return known && type != 4 && showsWater(g, level) ? level : std::numeric_limits<float>::quiet_NaN();
}

namespace {
// its side's kSideBand outer rows (0 west, 1 east, 2 south - y 0 -, 3 north) under its water at kWetSide of them
bool sideWet(const gnd::Ground& g, float level, int side) {
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return false;
    size_t wet = 0, all = 0;
    // 3.0.24-beta.87 (R-B5URTU's left: pay_fild07's river past three open rows and its black-and-filler border): each
    // line in from the side its first kSideBand cells of real ground - the open ones, the makers' filler and its
    // blackened edge passed over (kSideSkip at the most)
    const int along = side < 2 ? h : w;
    for (int k = 0; k < along; ++k) {
        int taken = 0;
        for (int b = 0; b < kSideBand + kSideSkip && taken < kSideBand; ++b) {
            const int x = side == 0 ? b : side == 1 ? w - 1 - b : k;
            const int y = side == 2 ? b : side == 3 ? h - 1 - b : k;
            if (x < 0 || y < 0 || x >= w || y >= h) break;
            const gnd::Cell& c = g.cells[size_t(y) * size_t(w) + size_t(x)];
            if (c.top < 0 || outskirts::blackEdgeCell(g, x, y)) continue;
            if (size_t(c.top) < g.surfaces.size()) {
                const int t = g.surfaces[size_t(c.top)].texture;
                if (t >= 0 && size_t(t) < g.textures.size() && outskirts::fillerTexture(g.textures[size_t(t)])) continue;
            }
            ++all, ++taken;
            wet += c.h[0] > level || c.h[1] > level || c.h[2] > level || c.h[3] > level ? 1 : 0;
        }
    }
    return all > 0 && float(wet) >= kWetSide * float(all);
}

}  // namespace

void offsetOf(const gnd::Ground& ours, const Piece& p, float& x, float& z) {
    int fx = 0, fy = 0;
    firstCell(ours, p, fx, fy);
    x = (float(fx) + float(p.g->width) * 0.5f - float(ours.width) * 0.5f) * ours.zoom;
    z = (float(fy) + float(p.g->height) * 0.5f - float(ours.height) * 0.5f) * ours.zoom;
}

long cellOf(const Merged& m, const gnd::Ground& ours, float x, float z) {
    const float zoom = ours.zoom > 0.0f ? ours.zoom : 10.0f;
    const int X = int(std::floor(x / zoom + float(ours.width) * 0.5f)) + m.ox;
    const int Y = int(std::floor(z / zoom + float(ours.height) * 0.5f)) + m.oy;
    if (X < 0 || Y < 0 || X >= m.g.width || Y >= m.g.height) return -1;
    return long(Y) * long(m.g.width) + long(X);
}

int ownerAt(const Merged& m, const gnd::Ground& ours, float x, float z) {
    const long at = cellOf(m, ours, x, z);
    return at < 0 || m.owner.size() != m.g.cells.size() ? -2 : m.owner[size_t(at)];
}

bool twinAt(const std::map<std::string, std::vector<std::pair<float, float>>>& hidden, const std::string& key, float x,
            float z, float within) {
    const auto it = hidden.find(key);
    return it != hidden.end() && nearAny(it->second, x, z, within);
}

bool nearAny(const std::vector<std::pair<float, float>>& places, float x, float z, float within) {
    for (const auto& [px, pz] : places)
        if (std::fabs(px - x) <= within && std::fabs(pz - z) <= within) return true;
    return false;
}

bool sitsOnOurs(const Merged& m, const gnd::Ground& ours, float x, float y, float z) {
    const long at = cellOf(m, ours, x, z);
    if (at < 0 || m.owner.size() != m.g.cells.size() || m.owner[size_t(at)] != -1) return false;
    const gnd::Cell& c = m.g.cells[size_t(at)];
    if (c.top < 0) return false;
    return std::fabs(y - 0.25f * (c.h[0] + c.h[1] + c.h[2] + c.h[3])) <= kSitsOn;
}

float liftOf(const gnd::Ground& ours, const gnd::Ground& theirs, bool ourWater, float ourLevel, bool theirWater,
             float theirLevel, float dx, float dz) {
    if (ourWater && theirWater && showsWater(ours, ourLevel)) {
        size_t under = 0, all = 0;
        for (const gnd::Cell& c : theirs.cells)
            if (c.top >= 0)
                for (float h : c.h) under += h > theirLevel ? 1 : 0, ++all;  // up is -y
        if (under * 3 > all) return ourLevel - theirLevel;
        // 3.0.24-beta.81: one sea between them - both wet by the seam facing the other
        if (dx != 0.0f || dz != 0.0f) {
            const bool across = std::fabs(dx) >= std::fabs(dz);
            const int ourSide = across ? (dx > 0.0f ? 1 : 0) : (dz > 0.0f ? 3 : 2);
            const int theirSide = across ? (dx > 0.0f ? 0 : 1) : (dz > 0.0f ? 2 : 3);
            if (sideWet(ours, ourLevel, ourSide) && sideWet(theirs, theirLevel, theirSide))
                return ourLevel - theirLevel;
        }
    }
    return dryMedianOf(ours, ourWater, ourLevel) - dryMedianOf(theirs, theirWater, theirLevel);
}

float waterMeetLift(const Merged& m, const gnd::Ground& ours, const Piece& next, const std::vector<float>& surfaces,
                    float ourSurface, size_t least, size_t* meets, int* by) {
    if (meets) *meets = 0;
    if (by) *by = -2;
    const float none = std::numeric_limits<float>::quiet_NaN();
    if (!next.g || !next.water || m.owner.size() != m.g.cells.size()) return none;
    const gnd::Ground& g = *next.g;
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return none;
    int fx = 0, fy = 0;
    firstCell(ours, next, fx, fy);
    const auto under = [](const gnd::Cell& c, float level) {  // up is -y: a corner under it
        return c.h[0] > level || c.h[1] > level || c.h[2] > level || c.h[3] > level;
    };
    std::vector<size_t> met(surfaces.size() + 1, 0);  // the last: ours
    constexpr int stepX[4] = {1, -1, 0, 0}, stepY[4] = {0, 0, 1, -1};
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            const gnd::Cell& c = g.cells[size_t(y) * size_t(g.width) + size_t(x)];
            if (c.top < 0 || !under(c, next.waterLevel)) continue;
            const int X = fx + x + m.ox, Y = fy + y + m.oy;
            if (X >= 0 && Y >= 0 && X < m.g.width && Y < m.g.height) {
                const size_t at = size_t(Y) * size_t(m.g.width) + size_t(X);
                if (m.owner[at] != -2 || (at < m.filled.size() && m.filled[at])) continue;  // the ring's own there
            }
            for (int d = 0; d < 4; ++d) {
                const int nx = X + stepX[d], ny = Y + stepY[d];
                if (nx < 0 || ny < 0 || nx >= m.g.width || ny >= m.g.height) continue;
                const size_t at = size_t(ny) * size_t(m.g.width) + size_t(nx);
                const int o = m.owner[at];
                const float level = o == -1                                       ? ourSurface
                                    : o >= 0 && size_t(o) < surfaces.size() ? surfaces[size_t(o)]
                                                                              : none;
                if (!std::isfinite(level) || m.g.cells[at].top < 0 || !under(m.g.cells[at], level)) continue;
                ++met[o == -1 ? surfaces.size() : size_t(o)];
            }
        }
    size_t best = met.size();
    for (size_t k = 0; k < met.size(); ++k)
        if (met[k] && (best == met.size() || met[k] > met[best])) best = k;
    if (best == met.size()) return none;
    if (meets) *meets = met[best];
    if (met[best] < least) return none;
    if (by) *by = best == surfaces.size() ? -1 : int(best);
    return (best == surfaces.size() ? ourSurface : surfaces[best]) - next.waterLevel;
}

static uint32_t lightOf(const gnd::Ground& g, const gnd::Cell& c) {
    return c.top >= 0 && size_t(c.top) < g.surfaces.size() ? g.surfaces[size_t(c.top)].lightmap : kNoLight;
}
std::vector<uint32_t> lightsOf(const gnd::Ground& g) {
    std::vector<uint32_t> of(g.cells.size(), kNoLight);
    for (size_t i = 0; i < of.size(); ++i) of[i] = lightOf(g, g.cells[i]);
    return of;
}

Merged merge(const gnd::Ground& ours, const std::vector<Piece>& pieces, const std::vector<uint8_t>* oursHealed,
             const gnd::Ground* file, const std::vector<uint8_t>* oursLeft, const std::vector<uint8_t>* oursPits,
             const parallel::For& run) {
    Merged m;
    const int w = ours.width, h = ours.height;
    // each piece's first cell in our grid: its middle at ours plus its offset (the game's cells, two a ground cell)
    std::vector<int> px(pieces.size()), py(pieces.size());
    int minX = 0, minY = 0, maxX = w, maxY = h;
    for (size_t p = 0; p < pieces.size(); ++p) {
        const gnd::Ground& g = *pieces[p].g;
        firstCell(ours, pieces[p], px[p], py[p]);
        minX = std::min(minX, px[p]), minY = std::min(minY, py[p]);
        maxX = std::max(maxX, px[p] + g.width), maxY = std::max(maxY, py[p] + g.height);
    }
    m.ox = -minX, m.oy = -minY;
    m.ourWidth = w, m.ourHeight = h;  // 3.0.24-beta.76
    for (size_t p = 0; p < pieces.size(); ++p)
        m.rects.push_back({px[p] + m.ox, py[p] + m.oy, px[p] + m.ox + pieces[p].g->width,
                           py[p] + m.oy + pieces[p].g->height});
    gnd::Ground& out = m.g;
    out.width = maxX - minX, out.height = maxY - minY, out.zoom = ours.zoom;
    gnd::Cell empty;
    for (float& v : empty.h) v = 0.0f;
    empty.top = empty.front = empty.right = -1;
    out.cells.assign(size_t(out.width) * size_t(out.height), empty);
    m.theirs.assign(out.cells.size(), 0);
    m.healed.assign(out.cells.size(), 0);
    m.owner.assign(out.cells.size(), int16_t(-2));  // 3.0.24-beta.94
    m.lent.assign(out.cells.size(), 0);             // 3.0.27-beta.46
    m.left.assign(out.cells.size(), 0);             // 3.0.27-beta.48
    m.pit.assign(out.cells.size(), 0);              // 3.0.27-beta.49
    std::vector<uint8_t> taken(out.cells.size(), 0);
    // ours as they are: its textures, lightmaps and surfaces first, their indices kept
    out.textures = ours.textures;
    size_t lights = ours.lightmaps.size() + 1, surfaces = ours.surfaces.size();  // at the most
    for (const Piece& p : pieces) lights += p.g->lightmaps.size(), surfaces += p.g->surfaces.size();
    out.lightmaps.reserve(lights), out.surfaces.reserve(surfaces);
    out.lightmaps.insert(out.lightmaps.end(), ours.lightmaps.begin(), ours.lightmaps.end());
    out.surfaces.insert(out.surfaces.end(), ours.surfaces.begin(), ours.surfaces.end());
    std::unordered_map<std::string, int> textureAt;
    Lights known(lights);
    for (size_t t = 0; t < ours.textures.size(); ++t) textureAt.emplace(ours.textures[t], int(t));
    // 3.0.27-beta.46: a neighbour's lightmap alike to one of ours its own all the same - where the sun's own shadows
    // are drawn ours' are lit in their painted ones (sun_shadows::sunlessRows): 5 % of the neighbours' cells on the 74
    // rings, wholly in a shadow, were lit with them, holes in their painted shadows
    {  // ours' mean cell where terrain::meanLightCell of ours points (the outskirts' light), as lightmapAtlas makes it
        uint8_t mean[4];
        gnd::meanLight(ours, mean);
        gnd::Lightmap cell;
        for (int k = 0; k < 64; ++k) {
            cell.brightness[k] = mean[0];
            std::copy_n(mean + 1, 3, cell.rgb + k * 3);
        }
        m.meanLight = int(out.lightmaps.size());
        out.lightmaps.push_back(cell);  // not shared: its place is ours.lightmaps.size()
    }
    const bool filed = file && file->width == w && file->height == h && file->cells.size() == ours.cells.size();
    // each piece's pictures and lights by the merged one's numbers, its surfaces there with them
    std::vector<int> surfaceBase(pieces.size());
    std::vector<uint8_t> lit(pieces.size(), 0);  // its cells' lights as its file has them told
    m.hung.resize(pieces.size());
    std::vector<uint64_t> prints;
    for (size_t p = 0; p < pieces.size(); ++p) {
        const gnd::Ground& g = *pieces[p].g;
        std::vector<int> texture(g.textures.size()), lightmap(g.lightmaps.size());
        for (size_t t = 0; t < g.textures.size(); ++t) {
            const auto it = textureAt.emplace(g.textures[t], int(out.textures.size()));
            if (it.second) out.textures.push_back(g.textures[t]);
            texture[t] = it.first->second;
        }
        prints.resize(g.lightmaps.size());
        parallel::inRuns(run, g.lightmaps.size(), 4096, [&](size_t from, size_t to) {
            for (size_t l = from; l < to; ++l) prints[l] = printOf(g.lightmaps[l]);
        });
        for (size_t l = 0; l < g.lightmaps.size(); ++l)
            lightmap[l] = known.of(out.lightmaps, g.lightmaps[l], prints[l]);
        surfaceBase[p] = int(out.surfaces.size());
        out.surfaces.insert(out.surfaces.end(), g.surfaces.begin(), g.surfaces.end());
        gnd::Surface* const its = out.surfaces.data() + surfaceBase[p];
        parallel::inRuns(run, g.surfaces.size(), 16384, [&](size_t from, size_t to) {
            for (size_t k = from; k < to; ++k) {
                gnd::Surface& s = its[k];
                if (s.texture >= 0 && size_t(s.texture) < texture.size())
                    s.texture = int16_t(texture[size_t(s.texture)]);
                if (s.lightmap < lightmap.size()) s.lightmap = uint32_t(lightmap[s.lightmap]);
            }
        });
        lit[p] = pieces[p].light && pieces[p].light->size() == g.cells.size() ? 1 : 0;
    }
    parallel::all(run, pieces.size(), [&](size_t p) { m.hung[p] = hungGround(*pieces[p].g) ? 1 : 0; });  // .27-beta.58
    // the cells row by row: ours, then the pieces' in their order where no one's before lies
    const auto rowOf = [&](int y) {
        const size_t row = size_t(y) * size_t(out.width);
        if (const int j = y - m.oy; j >= 0 && j < h)
            for (int i = 0; i < w; ++i) {
                const size_t at = row + size_t(i + m.ox), from = size_t(j) * size_t(w) + size_t(i);
                out.cells[at] = ours.cells[from];
                taken[at] = 1;
                m.owner[at] = -1;
                if (oursHealed && from < oursHealed->size() && (*oursHealed)[from]) m.theirs[at] = m.healed[at] = 1;
                if (oursLeft && from < oursLeft->size() && (*oursLeft)[from] && !m.theirs[at]) m.left[at] = 1;
                if (oursPits && from < oursPits->size() && (*oursPits)[from]) m.pit[at] = 1;  // .50: a way out laid too
                m.lent[at] = filed && lightOf(*file, file->cells[from]) != lightOf(ours, ours.cells[from]) ? 1 : 0;
            }
        for (size_t p = 0; p < pieces.size(); ++p) {
            const gnd::Ground& g = *pieces[p].g;
            const int j = y - m.oy - py[p];
            if (j < 0 || j >= g.height) continue;
            const auto rebased = [&](int32_t s) { return s >= 0 ? s + surfaceBase[p] : -1; };
            for (int i = 0; i < g.width; ++i) {
                const size_t from = size_t(j) * size_t(g.width) + size_t(i);
                const gnd::Cell& c = g.cells[from];
                const size_t at = row + size_t(px[p] + m.ox + i);
                if (c.top < 0) {
                    if (m.hung[p] && !taken[at])  // its walls go down to its own nothing's height (nothingAtLand)
                        for (int k = 0; k < 4; ++k) out.cells[at].h[k] = c.h[k] + pieces[p].lift;
                    continue;
                }
                if (taken[at]) continue;  // ours, or a neighbour's before it
                if (pieces[p].left && from < pieces[p].left->size() && (*pieces[p].left)[from]) {
                    m.left[at] = 1;
                    continue;
                }
                m.left[at] = 0;
                gnd::Cell n = c;
                for (float& v : n.h) v += pieces[p].lift;
                n.top = rebased(c.top), n.front = rebased(c.front), n.right = rebased(c.right);
                out.cells[at] = n;
                taken[at] = 1;
                m.theirs[at] = 1;
                m.owner[at] = int16_t(p);
                m.lent[at] = lit[p] && (*pieces[p].light)[from] != lightOf(g, c) ? 1 : 0;
                m.pit[at] = pieces[p].pits && from < pieces[p].pits->size() && (*pieces[p].pits)[from] ? 1 : 0;
            }
        }
    };
    parallel::inRuns(run, size_t(out.height), 32, [&](size_t from, size_t to) {
        for (size_t y = from; y < to; ++y) rowOf(int(y));
    });
    return m;
}

bool Merged::covers(int x, int y) const {
    const bool in = x >= 0 && y >= 0 && x < g.width && y < g.height;
    const size_t at = in ? size_t(y) * size_t(g.width) + size_t(x) : 0;
    if (in && at < bare.size() && bare[at]) return false;  // 3.0.27-beta.47: the land's
    for (size_t k = 0; k < rects.size(); ++k) {
        const Rect& r = rects[k];
        if (k < hung.size() && hung[k]) continue;  // 3.0.27-beta.58: over the land
        if (x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1) return true;
    }
    // 3.0.24-beta.62: our healed filler - the ring draws it; 3.0.24-beta.76: and the gaps filled
    return in && ((at < healed.size() && healed[at] != 0) || (at < filled.size() && filled[at] != 0));
}

bool Merged::leftAt(int x, int y) const {
    if (x < 0 || y < 0 || x >= g.width || y >= g.height) return false;
    const size_t at = size_t(y) * size_t(g.width) + size_t(x);
    return at < left.size() && left[at] != 0;
}

landrim::Shown shownOf(const Merged& m, const std::vector<uint8_t>& ourTaken) {
    std::vector<uint8_t> fillers;  // the pictures' names asked once
    for (const std::string& name : m.g.textures) fillers.push_back(outskirts::fillerTexture(name) ? 1 : 0);
    std::vector<int16_t> map(m.owner);  // a gap's cells 0, ours 1, the neighbours' from 2 on
    int maps = 2;
    for (int16_t& of : map) of = int16_t(of + 2), maps = std::max(maps, of + 1);
    return [&m, &ourTaken, fillers = std::move(fillers), cliffs = landrim::cliffPictures(m.g, map, maps),
            pictures = m.g.textures.size()](int x, int y, landrim::Cell& out) {
        const int mx = x + m.ox, my = y + m.oy;
        if (!m.has(mx, my) || m.leftAt(mx, my) || m.hangs(mx, my)) return false;
        const size_t at = size_t(my) * size_t(m.g.width) + size_t(mx);
        const auto marked = [at](const std::vector<uint8_t>& cells) { return at < cells.size() && cells[at] != 0; };
        if (marked(m.pit) || marked(m.bare)) return false;
        if (at < m.owner.size() && m.owner[at] == -1 && !marked(m.healed)) {
            const size_t ours = size_t(y) * size_t(m.ourWidth) + size_t(x);
            if (x < 0 || y < 0 || x >= m.ourWidth || y >= m.ourHeight) return false;
            if (ours < ourTaken.size() && ourTaken[ours]) return false;
        }
        if (!landrim::cellOf(m.g, at, out)) return false;
        const size_t cliff = (at < m.owner.size() ? size_t(m.owner[at] + 2) : 0) * pictures + size_t(out.texture);
        out.cliff = cliff < cliffs.size() && cliffs[cliff];
        return size_t(out.texture) >= fillers.size() || !fillers[size_t(out.texture)];
    };
}

void layPast(Merged& m, const std::vector<uint8_t>& ourTaken, const parallel::For& run) {
    const size_t n = m.g.cells.size();
    const landrim::Shown shown = shownOf(m, ourTaken);
    std::vector<int16_t> whose(n, -1);  // ours 0, the neighbours in their order after it
    std::vector<uint8_t> nobodys(n, 0);
    int maps = 1;
    for (size_t i = 0; i < n; ++i) {
        const int owner = i < m.owner.size() ? m.owner[i] : -1;
        landrim::Cell c;
        maps = std::max(maps, owner + 2);
        if (i < m.filled.size() && m.filled[i])
            nobodys[i] = 1;
        else if (shown(int(i % size_t(m.g.width)) - m.ox, int(i / size_t(m.g.width)) - m.oy, c))
            whose[i] = int16_t(owner + 1);
    }
    m.past = std::make_shared<const aslaid::Past>(m.g, whose, maps, nobodys, run);
}

landrim::Rim::Laid laidOf(const Merged& m) {
    if (!m.past) return nullptr;
    return [&m](int x, int y, int ex, int ey, landrim::Cell& out) {
        const int32_t laid = m.past->at(m.past->whose(ex + m.ox, ey + m.oy), x + m.ox, y + m.oy);
        if (laid < 0) return false;
        const gnd::Surface& s = m.g.surfaces[size_t(laid)];
        out.texture = s.texture;
        std::copy_n(s.u, 4, out.u), std::copy_n(s.v, 4, out.v);
        return true;
    };
}

size_t openBare(Merged& m, const std::vector<uint8_t>& keepOpen) {
    const int w = m.g.width, h = m.g.height;
    m.bare.clear();
    if (w <= 0 || h <= 0 || m.g.cells.size() < size_t(w) * size_t(h)) return 0;
    std::vector<uint8_t> may(size_t(w) * size_t(h), 0), found(may.size(), 0);
    for (size_t k = 0; k < m.rects.size(); ++k) {
        if (k < keepOpen.size() && keepOpen[k]) continue;
        const Merged::Rect& r = m.rects[k];
        for (int y = std::max(r.y0, 0); y < std::min(r.y1, h); ++y)
            for (int x = std::max(r.x0, 0); x < std::min(r.x1, w); ++x)
                may[size_t(y) * size_t(w) + size_t(x)] = m.has(x, y) ? 0 : 1;
    }
    // nothing of the ring's nor of ours: the land past them is there already
    const auto outside = [&](int x, int y) { return !m.covers(x, y) && !m.has(x, y); };
    std::vector<std::pair<int, int>> todo;
    const auto take = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        const size_t at = size_t(y) * size_t(w) + size_t(x);
        if (may[at] && !found[at]) found[at] = 1, todo.emplace_back(x, y);
    };
    static const int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (m.leftAt(x, y) && !(m.has(x, y) && m.theirs[size_t(y) * size_t(w) + size_t(x)]))
                found[size_t(y) * size_t(w) + size_t(x)] = 1, todo.emplace_back(x, y);  // 3.0.27-beta.48
            for (const auto& d : kWays)
                if (may[size_t(y) * size_t(w) + size_t(x)] && outside(x + d[0], y + d[1])) take(x, y);
        }
    for (size_t k = 0; k < todo.size(); ++k) {
        const auto [x, y] = todo[k];
        for (const auto& d : kWays) take(x + d[0], y + d[1]);
    }
    if (!todo.empty()) m.bare = std::move(found);
    return todo.size();
}

size_t closeSteps(gnd::Ground& g, float least, const std::vector<uint8_t>* prefer,
                  const std::vector<uint8_t>* leave) {
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return 0;
    size_t made = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Cell& c = g.cells[size_t(y) * size_t(w) + size_t(x)];
            for (int side = 0; side < 2; ++side) {  // 0 its right side, 1 its far one (terrain::build's walls)
                const int nx = x + (side == 0 ? 1 : 0), ny = y + (side == 1 ? 1 : 0);
                if (nx >= w || ny >= h) continue;
                const gnd::Cell& o = g.cells[size_t(ny) * size_t(w) + size_t(nx)];
                int32_t& wall = side == 0 ? c.right : c.front;
                if (wall >= 0 || (c.top < 0 && o.top < 0)) continue;
                const size_t ci = size_t(y) * size_t(w) + size_t(x), oi = size_t(ny) * size_t(w) + size_t(nx);
                if (leave && ci < leave->size() && oi < leave->size() && (c.top < 0 || o.top < 0) &&
                    (*leave)[c.top >= 0 ? ci : oi])
                    continue;
                // the shared edge's two corners on each side (up along -y)
                const float a0 = side == 0 ? c.h[1] : c.h[2], a1 = c.h[3];
                const float b0 = o.h[0], b1 = side == 0 ? o.h[2] : o.h[1];
                if (std::max(std::fabs(a0 - b0), std::fabs(a1 - b1)) <= least) continue;
                wall = c.top >= 0 ? c.top : o.top;
                // 3.0.27-beta.42: beside a preferred cell (with a top) its picture
                const auto preferred = [prefer](size_t i) { return prefer && i < prefer->size() && (*prefer)[i]; };
                if (preferred(oi) && !preferred(ci) && o.top >= 0) wall = o.top;
                ++made;
            }
        }
    return made;
}

terrain::Mesh bandWaterOf(const gnd::Ground& file, const gnd::Ground& healed, const std::vector<uint8_t>& band,
                          float level, float waveHeight) {
    const int w = file.width, h = file.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || file.cells.size() < n || healed.cells.size() < n || band.size() < n) return {};
    const float highest = level - waveHeight;  // up along -y: under it greater
    const auto wetIn = [highest](const gnd::Cell& c) {
        return c.h[0] > highest || c.h[1] > highest || c.h[2] > highest || c.h[3] > highest;
    };
    gnd::Ground only;  // the lids under the water whose file's cell is dry, alone (terrain::water's cells)
    only.width = w, only.height = h, only.zoom = file.zoom, only.cells = file.cells;
    for (size_t i = 0; i < n; ++i) {
        gnd::Cell& c = only.cells[i];
        const bool lid = band[i] && healed.cells[i].top >= 0 && wetIn(healed.cells[i]) &&
                         !(file.cells[i].top >= 0 && wetIn(file.cells[i]));
        if (lid) {
            c = healed.cells[i];
            c.top = std::max(c.top, int32_t(0));
        } else {
            c.top = -1;
        }
    }
    return terrain::water(only, level, waveHeight);
}

float seamCopyHeight(float x, float z, const std::vector<std::pair<float, float>>& places,
                     const std::vector<float>& heights, float own) {
    float best = 1e30f, at = own;
    for (size_t i = 0; i < places.size() && i < heights.size(); ++i) {
        const float d = std::hypot(places[i].first - x, places[i].second - z);
        if (d < best) best = d, at = heights[i];
    }
    return at;
}

float ringHeightAt(const Merged& m, int x, int y, const std::vector<float>& surface) {
    if (x < 0 || y < 0 || x >= m.g.width || y >= m.g.height) return std::nanf("");
    const size_t at = size_t(y) * size_t(m.g.width) + size_t(x);
    if (at >= m.g.cells.size() || at >= m.theirs.size() || !m.theirs[at]) return std::nanf("");
    const gnd::Cell& c = m.g.cells[at];
    if (c.top < 0) return std::nanf("");
    const float mean = (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f;
    float water = 0.0f;
    for (size_t k = 0; k < 4; ++k) water += at * 4 + k < surface.size() ? surface[at * 4 + k] * 0.25f : std::nanf("");
    return std::isfinite(water) && mean > water ? water : mean;  // up along -y: under it its surface
}

float ringBedAt(const Merged& m, int x, int y, const std::vector<float>& surface) {
    const float shown = ringHeightAt(m, x, y, surface);
    if (!std::isfinite(shown)) return shown;
    const gnd::Cell& c = m.g.cells[size_t(y) * size_t(m.g.width) + size_t(x)];
    const float mean = (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f;
    return mean > shown ? mean : std::nanf("");
}

float ringWaterAt(const Merged& m, int x, int y, const std::vector<float>& surface) {
    float water = std::nanf("");
    for (int k = 0; k < 4; ++k) {  // the cells round it: it is their corner k
        const int cx = x - (k & 1), cy = y - (k >> 1);
        if (cx < 0 || cy < 0 || cx >= m.g.width || cy >= m.g.height) continue;
        const size_t at = (size_t(cy) * size_t(m.g.width) + size_t(cx)) * 4 + size_t(k);
        if (at < surface.size() && std::isfinite(surface[at]) && !(water <= surface[at])) water = surface[at];
    }
    return water;
}

float ringEdgeAt(const Merged& m, int x, int y, const std::vector<float>& surface) {
    const float none = std::nanf("");
    float ground = 0.0f, water = none;
    int cells = 0;
    for (int k = 0; k < 4; ++k) {  // the cells round it: it is their corner k
        const int cx = x - (k & 1), cy = y - (k >> 1);
        if (!m.covers(cx, cy) || !std::isfinite(ringHeightAt(m, cx, cy, {}))) continue;
        const size_t at = size_t(cy) * size_t(m.g.width) + size_t(cx);
        ground += m.g.cells[at].h[k], ++cells;
        const float level = at * 4 + size_t(k) < surface.size() ? surface[at * 4 + size_t(k)] : none;
        if (std::isfinite(level) && !(water <= level)) water = level;  // up along -y
    }
    if (!cells) return none;
    ground /= float(cells);
    return ground > water ? water : ground;
}

Merged shapeOf(const Merged& m) {
    Merged s;
    s.g.width = m.g.width, s.g.height = m.g.height, s.g.zoom = m.g.zoom;
    s.g.cells = m.g.cells;
    s.ox = m.ox, s.oy = m.oy;
    s.ourWidth = m.ourWidth, s.ourHeight = m.ourHeight;
    s.theirs = m.theirs, s.healed = m.healed, s.rects = m.rects;
    s.bare = m.bare, s.left = m.left, s.pit = m.pit;
    s.filled = m.filled, s.gapWater = m.gapWater, s.lake = m.lake;
    s.owner = m.owner, s.hung = m.hung;
    return s;
}

bool Merged::has(int x, int y) const {
    if (x < 0 || y < 0 || x >= g.width || y >= g.height) return false;
    const size_t at = size_t(y) * size_t(g.width) + size_t(x);
    return at < g.cells.size() && g.cells[at].top >= 0;
}

bool Merged::hangs(int x, int y) const {
    if (x < 0 || y < 0 || x >= g.width || y >= g.height) return false;
    const size_t at = size_t(y) * size_t(g.width) + size_t(x);
    const int whose = at < owner.size() ? int(owner[at]) : -2;
    if (whose >= 0) return size_t(whose) < hung.size() && hung[size_t(whose)] != 0;
    if (whose == -1) return false;  // ours
    bool in = false;
    for (size_t k = 0; k < rects.size() && k < hung.size(); ++k) {
        const Rect& r = rects[k];
        if (x < r.x0 || y < r.y0 || x >= r.x1 || y >= r.y1) continue;
        if (!hung[k]) return false;
        in = true;
    }
    return in;
}

std::vector<uint8_t> hangingCells(const Merged& m) {
    std::vector<uint8_t> out;
    if (std::none_of(m.hung.begin(), m.hung.end(), [](uint8_t is) { return is != 0; })) return out;
    out.assign(m.g.cells.size(), 0);
    for (size_t at = 0; at < out.size(); ++at)
        out[at] = m.hangs(int(at % size_t(m.g.width)), int(at / size_t(m.g.width))) ? 1 : 0;
    return out;
}

bool hungGround(const gnd::Ground& g) {
    const size_t all = g.width > 0 && g.height > 0 ? size_t(g.width) * size_t(g.height) : 0;
    if (!all || g.cells.size() < all) return false;
    size_t open = 0;
    for (size_t i = 0; i < all; ++i) open += g.cells[i].top < 0 ? 1 : 0;
    if (open * 5 < all) return false;  // a fifth at least (yuno 29.8 %, gonryun 65.1 %; Prontera's margin 6.8 %)
    // 3.0.27-beta.28 (pay_arche 23.6 % open - its makers' bands by its west and east edges, its ground whole between
    // them): the columns and rows by the edges nine tenths open or more taken away, a tenth of the box left open at least
    const int w = g.width, h = g.height;
    const auto isOpen = [&](int x, int y) { return g.cells[size_t(y) * size_t(w) + size_t(x)].top < 0; };
    int x0 = 0, x1 = w - 1, y0 = 0, y1 = h - 1;
    const auto columnOpen = [&](int x) {
        int n = 0;
        for (int y = y0; y <= y1; ++y) n += isOpen(x, y) ? 1 : 0;
        return n * 10 >= (y1 - y0 + 1) * 9;
    };
    const auto rowOpen = [&](int y) {
        int n = 0;
        for (int x = x0; x <= x1; ++x) n += isOpen(x, y) ? 1 : 0;
        return n * 10 >= (x1 - x0 + 1) * 9;
    };
    for (bool more = true; more;) {
        more = false;
        if (x0 < x1 && columnOpen(x0)) ++x0, more = true;
        if (x1 > x0 && columnOpen(x1)) --x1, more = true;
        if (y0 < y1 && rowOpen(y0)) ++y0, more = true;
        if (y1 > y0 && rowOpen(y1)) --y1, more = true;
    }
    size_t inside = 0;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) inside += isOpen(x, y) ? 1 : 0;
    return inside * 10 >= size_t(x1 - x0 + 1) * size_t(y1 - y0 + 1);  // yuno 19.4 %, gonryun 56.3 %; pay_arche 0
}

size_t fillGaps(Merged& m, int most, const std::vector<uint8_t>& keepOpen,
                const std::function<float(int x, int y)>& waterAt) {
    gnd::Ground& g = m.g;
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || g.cells.size() < n || most < 1) return 0;
    const auto at = [w](int x, int y) { return size_t(y) * size_t(w) + size_t(x); };
    const auto ground = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && g.cells[at(x, y)].top >= 0; };
    const auto mayFill = [&](int x, int y) {
        if (x >= m.ox && y >= m.oy && x < m.ox + m.ourWidth && y < m.oy + m.ourHeight) return false;  // ours
        for (size_t k = 0; k < m.rects.size(); ++k) {
            const Merged::Rect& r = m.rects[k];
            if (x < r.x0 || y < r.y0 || x >= r.x1 || y >= r.y1) continue;
            if (k < keepOpen.size() && keepOpen[k]) return false;
            if (std::min({x - r.x0, y - r.y0, r.x1 - 1 - x, r.y1 - 1 - y}) >= kGapMargin) return false;
        }
        return true;
    };
    struct Fill {
        size_t cell;
        gnd::Cell c;
        float water[4];  // 3.0.24-beta.87: its corners' water surface, NaN none
        uint8_t pit;     // 3.0.27-beta.49: its picture a pit's (Merged::pit)
    };
    const auto pitAt = [&m](size_t cell) { return uint8_t(cell < m.pit.size() ? m.pit[cell] : 0); };
    const float none = std::nanf("");
    std::vector<Fill> fills;  // worked out from the ground as it was, then put in
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (ground(x, y) || !mayFill(x, y)) continue;
            int left = -1, right = -1, down = -1, up = -1;  // the nearest ground each way within `most`
            for (int d = 1; d <= most && left < 0; ++d) left = ground(x - d, y) ? x - d : -1;
            for (int d = 1; d <= most && right < 0; ++d) right = ground(x + d, y) ? x + d : -1;
            for (int d = 1; d <= most && down < 0; ++d) down = ground(x, y - d) ? y - d : -1;
            for (int d = 1; d <= most && up < 0; ++d) up = ground(x, y + d) ? y + d : -1;
            const int across = left >= 0 && right >= 0 ? right - left - 1 : INT32_MAX;
            const int along = down >= 0 && up >= 0 ? up - down - 1 : INT32_MAX;
            if (across > most && along > most) continue;
            gnd::Cell c;
            c.front = c.right = -1;
            float water[4] = {none, none, none, none};
            uint8_t pit = 0;
            if (along <= across) {  // between the rows: corner rows down + 1 .. up eased
                const gnd::Cell &a = g.cells[at(x, down)], &b = g.cells[at(x, up)];
                const auto share = [&](int row) { return float(row - (down + 1)) / float(up - (down + 1)); };
                const auto ease = [&](int row, int side) {
                    return a.h[2 + side] + (b.h[side] - a.h[2 + side]) * share(row);
                };
                c.h[0] = ease(y, 0), c.h[1] = ease(y, 1), c.h[2] = ease(y + 1, 0), c.h[3] = ease(y + 1, 1);
                c.top = y - down <= up - y ? a.top : b.top;
                pit = pitAt(at(x, y - down <= up - y ? down : up));
                const float wa = waterAt ? waterAt(x, down) : none, wb = waterAt ? waterAt(x, up) : none;
                if (std::isfinite(wa) && std::isfinite(wb))
                    for (int k = 0; k < 4; ++k) water[k] = wa + (wb - wa) * share(y + (k >> 1));
            } else {  // between the columns
                const gnd::Cell &a = g.cells[at(left, y)], &b = g.cells[at(right, y)];
                const auto share = [&](int col) { return float(col - (left + 1)) / float(right - (left + 1)); };
                const auto ease = [&](int col, int side) {
                    return a.h[1 + 2 * side] + (b.h[2 * side] - a.h[1 + 2 * side]) * share(col);
                };
                c.h[0] = ease(x, 0), c.h[1] = ease(x + 1, 0), c.h[2] = ease(x, 1), c.h[3] = ease(x + 1, 1);
                c.top = x - left <= right - x ? a.top : b.top;
                pit = pitAt(at(x - left <= right - x ? left : right, y));
                const float wa = waterAt ? waterAt(left, y) : none, wb = waterAt ? waterAt(right, y) : none;
                if (std::isfinite(wa) && std::isfinite(wb))
                    for (int k = 0; k < 4; ++k) water[k] = wa + (wb - wa) * share(x + (k & 1));
            }
            // 3.0.24-beta.99 (a lime patch floating on payon's river: the banks' edges eased across stood 31 over the
            // water laid across): under water across - its ground under that water
            for (int k = 0; k < 4; ++k)
                if (std::isfinite(water[k])) c.h[k] = std::max(c.h[k], water[k] + kGapUnder);  // up along -y
            fills.push_back({at(x, y), c, {water[0], water[1], water[2], water[3]}, pit});
        }
    if (fills.empty()) return 0;
    int cx0 = w, cy0 = h, cx1 = -1, cy1 = -1;  // the cells filled lie within
    for (const Fill& f : fills) {
        const int x = int(f.cell % size_t(w)), y = int(f.cell / size_t(w));
        cx0 = std::min(cx0, x), cy0 = std::min(cy0, y), cx1 = std::max(cx1, x), cy1 = std::max(cy1, y);
    }
    const int bw = cx1 - cx0 + 1, bh = cy1 - cy0 + 1;
    std::vector<int32_t> fillOf(size_t(bw) * size_t(bh), -1);
    for (size_t i = 0; i < fills.size(); ++i) {
        const int x = int(fills[i].cell % size_t(w)), y = int(fills[i].cell / size_t(w));
        fillOf[size_t(y - cy0) * size_t(bw) + size_t(x - cx0)] = int32_t(i);
    }
    const auto fillAt = [&](int x, int y) {  // a cell's fill, -1 none
        if (x < cx0 || y < cy0 || x > cx1 || y > cy1) return int32_t(-1);
        return fillOf[size_t(y - cy0) * size_t(bw) + size_t(x - cx0)];
    };
    // 3.0.27-beta.31: the membrane over the filled cells' corners - held where ground not filled has a corner too, the
    // eases above its first guess (held at that by nothing - the outskirts' or the grid's edge: gef_fild08's strip by a
    // lake, nothing on its other side, sunk to the lake's bed free); each other corner the mean of the four round it,
    // over-relaxed (30 .. 60 passes for a gap of 16), kept under the water laid across
    const int pw = bw + 1, ph = bh + 1;
    const size_t pn = size_t(pw) * size_t(ph);
    std::vector<float> value(pn, 0.0f), floorAt(pn, -std::numeric_limits<float>::infinity());
    std::vector<uint8_t> kind(pn, 0);  // 0 no cell at it, 1 the filled cells' alone, 2 held
    for (int py = 0; py < ph; ++py)
        for (int px = 0; px < pw; ++px) {
            const int x = cx0 + px, y = cy0 + py;
            float held = 0.0f, guess = 0.0f, under = -std::numeric_limits<float>::infinity();
            int heldCount = 0, guessCount = 0;
            bool open = false;
            for (int k = 0; k < 4; ++k) {  // the cells round the corner, the corner theirs 3 - k
                const int cx = x - 1 + (k & 1), cy = y - 1 + (k >> 1);
                const int32_t fi = fillAt(cx, cy);
                if (fi >= 0) {
                    const Fill& f = fills[size_t(fi)];
                    guess += f.c.h[3 - k], ++guessCount;
                    if (std::isfinite(f.water[3 - k])) under = std::max(under, f.water[3 - k] + kGapUnder);
                } else if (ground(cx, cy)) {
                    held += g.cells[at(cx, cy)].h[3 - k], ++heldCount;
                } else {
                    open = true;
                }
            }
            const size_t p = size_t(py) * size_t(pw) + size_t(px);
            if (heldCount)
                kind[p] = 2, value[p] = held / float(heldCount);
            else if (guessCount)
                kind[p] = open ? 2 : 1, value[p] = std::max(guess / float(guessCount), under), floorAt[p] = under;
        }
    std::vector<size_t> eased;
    for (size_t p = 0; p < pn; ++p)
        if (kind[p] == 1) eased.push_back(p);
    for (int pass = 0; pass < 400 && !eased.empty(); ++pass) {
        float most = 0.0f;
        for (const size_t p : eased) {
            const int px = int(p % size_t(pw)), py = int(p / size_t(pw));
            float sum = 0.0f;
            int round = 0;
            if (px > 0 && kind[p - 1]) sum += value[p - 1], ++round;
            if (px + 1 < pw && kind[p + 1]) sum += value[p + 1], ++round;
            if (py > 0 && kind[p - size_t(pw)]) sum += value[p - size_t(pw)], ++round;
            if (py + 1 < ph && kind[p + size_t(pw)]) sum += value[p + size_t(pw)], ++round;
            if (!round) continue;
            const float next = std::max(value[p] + 1.7f * (sum / float(round) - value[p]), floorAt[p]);
            most = std::max(most, std::fabs(next - value[p]));
            value[p] = next;
        }
        if (most < 0.01f) break;
    }
    for (Fill& f : fills) {
        const int x = int(f.cell % size_t(w)) - cx0, y = int(f.cell / size_t(w)) - cy0;
        for (int k = 0; k < 4; ++k) {
            f.c.h[k] = value[size_t(y + (k >> 1)) * size_t(pw) + size_t(x + (k & 1))];
            if (std::isfinite(f.water[k])) f.c.h[k] = std::max(f.c.h[k], f.water[k] + kGapUnder);  // up along -y
        }
    }
    // 3.0.27-beta.31: a lake beside the filled cells over those dipping under it - where the walls it takes away (their
    // sides under it by that water or one kApartWall from it, each as deep as its corners there under it) stand higher,
    // all told, than those it makes (by dry land, nothing - the outskirts', the grid's edge, another water); a side out
    // of it its shore, whatever is by it
    std::vector<float> lakeLevel(fills.size(), none);
    if (waterAt) {
        const auto dry = [&](size_t i) { return !std::isfinite(fills[i].water[0]); };  // laid across: all four
        const auto across = [&](size_t i) {
            const float* s = fills[i].water;
            return (s[0] + s[1] + s[2] + s[3]) * 0.25f;
        };
        const auto dips = [&](size_t i, float level) {
            for (const float v : fills[i].c.h)
                if (v > level) return true;  // up is -y: a corner under it
            return false;
        };
        const int stepX[4] = {-1, 1, 0, 0}, stepY[4] = {0, 0, -1, 1};
        const int ownA[4] = {0, 1, 0, 2}, ownB[4] = {2, 3, 1, 3};  // a cell's corners on that side
        std::vector<uint32_t> regionOf(fills.size(), 0);
        uint32_t regions = 0;
        std::vector<size_t> region;
        for (size_t i = 0; i < fills.size(); ++i) {
            if (regionOf[i] || !dry(i)) continue;
            const int x = int(fills[i].cell % size_t(w)), y = int(fills[i].cell / size_t(w));
            float level = none;
            for (int d = 0; d < 4 && !std::isfinite(level); ++d) {
                const int nx = x + stepX[d], ny = y + stepY[d];
                const int32_t fi = fillAt(nx, ny);
                if (fi >= 0)
                    level = dry(size_t(fi)) ? none : across(size_t(fi));
                else if (ground(nx, ny))
                    level = waterAt(nx, ny);
            }
            if (!std::isfinite(level) || !dips(i, level)) continue;
            const uint32_t id = ++regions;
            regionOf[i] = id;
            region.assign(1, i);
            float away = 0.0f, made = 0.0f;  // the walls' heights, all told
            for (size_t r = 0; r < region.size(); ++r) {
                const int rx = int(fills[region[r]].cell % size_t(w)), ry = int(fills[region[r]].cell / size_t(w));
                const gnd::Cell& rc = fills[region[r]].c;
                for (int d = 0; d < 4; ++d) {
                    const float deep = std::max(rc.h[ownA[d]], rc.h[ownB[d]]) - level;  // up is -y
                    if (deep <= 0.0f) continue;  // that side out of it
                    const int nx = rx + stepX[d], ny = ry + stepY[d];
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) {
                        made += deep;
                        continue;
                    }
                    const int32_t fi = fillAt(nx, ny);
                    if (fi >= 0) {
                        const size_t b = size_t(fi);
                        if (regionOf[b] == id) continue;
                        if (!dry(b)) {
                            (std::fabs(across(b) - level) <= kApartWall ? away : made) += deep;
                        } else if (std::isfinite(lakeLevel[b])) {
                            (std::fabs(lakeLevel[b] - level) <= kApartWall ? away : made) += deep;
                        } else if (dips(b, level)) {
                            if (regionOf[b]) {
                                made += deep;  // a dip another water left dry
                            } else {
                                regionOf[b] = id;
                                region.push_back(b);
                            }
                        }
                        continue;
                    }
                    if (!ground(nx, ny)) {
                        made += deep;
                        continue;
                    }
                    const float there = waterAt(nx, ny);
                    (std::isfinite(there) && std::fabs(there - level) <= kApartWall ? away : made) += deep;
                }
            }
            if (made < away)
                for (const size_t r : region) lakeLevel[r] = level;
        }
    }
    if (m.theirs.size() < n) m.theirs.resize(n, 0);
    if (m.filled.size() < n) m.filled.resize(n, 0);
    if (m.lent.size() < n) m.lent.resize(n, 0);  // 3.0.27-beta.46: lit by the side's cell
    if (waterAt && m.gapWater.size() < n * 4) m.gapWater.resize(n * 4, none);
    if (waterAt && m.lake.size() < n) m.lake.resize(n, 0);
    for (size_t i = 0; i < fills.size(); ++i) {
        const Fill& f = fills[i];
        g.cells[f.cell] = f.c;
        m.theirs[f.cell] = 1;
        m.filled[f.cell] = 1;
        if (f.cell < m.pit.size()) m.pit[f.cell] = f.pit;
        m.lent[f.cell] = 1;
        if (!waterAt) continue;
        const bool reached = std::isfinite(lakeLevel[i]);
        m.lake[f.cell] = reached ? 1 : 0;
        for (int k = 0; k < 4; ++k) m.gapWater[f.cell * 4 + size_t(k)] = reached ? lakeLevel[i] : f.water[k];
    }
    return fills.size();
}

size_t paintRisenFiller(Merged& m, const std::vector<float>& levels, const std::vector<float>& surface) {
    gnd::Ground& g = m.g;
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || g.cells.size() < n || surface.size() < n * 4) return 0;
    std::vector<uint8_t> fillerPicture(g.textures.size(), 0);
    for (size_t t = 0; t < g.textures.size(); ++t) fillerPicture[t] = outskirts::fillerTexture(g.textures[t]) ? 1 : 0;
    const auto filler = [&](const gnd::Cell& c) {
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return false;
        const int t = g.surfaces[size_t(c.top)].texture;
        return t >= 0 && size_t(t) < fillerPicture.size() && fillerPicture[size_t(t)] != 0;
    };
    std::vector<uint8_t> risen(n, 0), reached(n, 0);
    std::vector<int32_t> from(n, -1);  // the surface each cell would take: its nearest real picture's
    std::vector<size_t> queue;
    size_t risenCount = 0;
    for (size_t i = 0; i < n; ++i) {
        const gnd::Cell& c = g.cells[i];
        if (c.top < 0) continue;
        if (!filler(c)) {  // a real picture's: where the waves start
            reached[i] = 1, from[i] = c.top;
            queue.push_back(i);
            continue;
        }
        if (i >= m.theirs.size() || !m.theirs[i] || (i < m.healed.size() && m.healed[i])) continue;  // ours
        if (i < m.pit.size() && m.pit[i]) continue;  // 3.0.27-beta.49: a chasm, never a water's floor
        const int owner = i < m.owner.size() ? m.owner[i] : -2;
        if (owner >= 0 && !(size_t(owner) < levels.size() && std::isfinite(levels[size_t(owner)]))) continue;
        bool out = false;
        for (size_t k = 0; k < 4 && !out; ++k) {
            const float water = surface[i * 4 + k];
            out = !std::isfinite(water) || g.cells[i].h[k] < water;  // up is -y: over it
        }
        if (out) risen[i] = 1, ++risenCount;
    }
    if (!risenCount) return 0;
    for (size_t q = 0; q < queue.size(); ++q) {  // through any cell with a top - the filler under water too
        const size_t i = queue[q];
        const int x = int(i % size_t(w)), y = int(i / size_t(w));
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = x + dx, ny = y + dy;
                if ((!dx && !dy) || nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                const size_t a = size_t(ny) * size_t(w) + size_t(nx);
                if (reached[a] || g.cells[a].top < 0) continue;
                reached[a] = 1, from[a] = from[i];
                queue.push_back(a);
            }
    }
    size_t painted = 0;
    if (m.lent.size() < n) m.lent.resize(n, 0);
    for (size_t i = 0; i < n; ++i)
        if (risen[i] && from[i] >= 0) g.cells[i].top = from[i], m.lent[i] = 1, ++painted;
    return painted;
}

namespace {

// a corner under its own water as merged (bedCorners)
bool wasBed(const std::vector<uint8_t>* beds, size_t at, int k) {
    return beds && at < beds->size() && ((*beds)[at] >> k & 1) != 0;
}

// 3.0.27-beta.44 (stitch): the merged grid's points' way in cells (chamfer 1 and 1.414) to the nearest corner of a
// held piece's land - over its water at `levels`, no bed of its (`beds`); empty with no held piece in water
std::vector<float> heldShore(const Merged& m, const std::vector<uint8_t>& held, const std::vector<float>& levels,
                             const std::vector<uint8_t>* beds) {
    const int w = m.g.width, h = m.g.height;
    const size_t cells = size_t(w) * size_t(h), stride = size_t(w) + 1;
    std::vector<float> way;
    if (m.owner.size() < cells) return way;
    for (size_t at = 0; at < cells; ++at) {
        const int p = m.owner[at];
        if (p < 0 || size_t(p) >= held.size() || !held[size_t(p)] || size_t(p) >= levels.size()) continue;
        const float level = levels[size_t(p)];
        if (!std::isfinite(level)) continue;
        if (way.empty()) way.assign(stride * (size_t(h) + 1), 1e9f);
        const size_t x = at % size_t(w), y = at / size_t(w);
        for (size_t k = 0; k < 4; ++k)
            if (m.g.cells[at].top >= 0 && !(m.g.cells[at].h[k] > level) && !wasBed(beds, at, int(k)))
                way[(y + (k >> 1)) * stride + x + (k & 1)] = 0;
    }
    if (way.empty()) return way;
    constexpr float kDiag = 1.41421356f;
    const auto step = [&](int x, int y, int dx, int dy) {
        if (x + dx < 0 || y + dy < 0 || x + dx > w || y + dy > h) return;
        float& mine = way[size_t(y) * stride + size_t(x)];
        mine = std::min(mine, way[size_t(y + dy) * stride + size_t(x + dx)] + (dx && dy ? kDiag : 1.0f));
    };
    for (int y = 0; y <= h; ++y)
        for (int x = 0; x <= w; ++x) step(x, y, -1, 0), step(x, y, 0, -1), step(x, y, -1, -1), step(x, y, 1, -1);
    for (int y = h; y >= 0; --y)
        for (int x = w; x >= 0; --x) step(x, y, 1, 0), step(x, y, 0, 1), step(x, y, 1, 1), step(x, y, -1, 1);
    return way;
}

}  // namespace

std::vector<uint8_t> bedCorners(const Merged& m, const std::vector<float>& levels) {
    std::vector<uint8_t> out(m.g.cells.size(), 0);
    for (size_t at = 0; at < out.size() && at < m.owner.size(); ++at) {
        const int p = m.owner[at];
        if (p < 0 || size_t(p) >= levels.size() || m.g.cells[at].top < 0) continue;
        for (size_t k = 0; k < 4; ++k)  // up is -y; NaN: no water
            if (m.g.cells[at].h[k] > levels[size_t(p)]) out[at] |= uint8_t(1u << k);
    }
    return out;
}

void stitch(Merged& m, int cells, std::vector<float>* moved, const std::vector<uint8_t>* held,
            const std::vector<float>* levels, const std::vector<uint8_t>* beds) {
    gnd::Ground& g = m.g;
    if (moved) moved->assign(g.cells.size(), 0.0f);
    const int w0 = m.ox, h0 = m.oy;  // our place in the merged grid: cells [w0, w1) x [h0, h1)
    // ours: this map's cells - our healed filler too (3.0.24-beta.62: the ring draws it, the seam eased to it)
    const auto ours = [&m](size_t at) { return !m.theirs[at] || (at < m.healed.size() && m.healed[at]); };
    int w1 = w0, h1 = h0;
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i) {
            const size_t at = size_t(j) * size_t(g.width) + size_t(i);
            if (ours(at) && g.cells[at].top >= 0) w1 = std::max(w1, i + 1), h1 = std::max(h1, j + 1);
        }
    if (w1 <= w0 || h1 <= h0 || cells <= 0) return;
    // our height at a grid point of our border: the mean of our cells' corners there
    const auto ourAt = [&](int gx, int gy) {
        float sum = 0;
        int n = 0;
        for (int dy = -1; dy <= 0; ++dy)
            for (int dx = -1; dx <= 0; ++dx) {
                const int ci = gx + dx, cj = gy + dy;
                if (ci < w0 || cj < h0 || ci >= w1 || cj >= h1) continue;
                const size_t at = size_t(cj) * size_t(g.width) + size_t(ci);
                if (!ours(at) || g.cells[at].top < 0) continue;
                sum += g.cells[at].h[(dx == -1 ? 1 : 0) | (dy == -1 ? 2 : 0)];
                ++n;
            }
        return n ? sum / float(n) : std::nanf("");
    };
    // 3.0.27-beta.42: a held piece's cells as placed; 3.0.27-beta.44: but its bed under its water (toShore known)
    const auto isHeld = [&m, held](size_t at) {
        if (!held || at >= m.owner.size()) return false;
        const int p = m.owner[at];
        return p >= 0 && size_t(p) < held->size() && (*held)[size_t(p)] != 0;
    };
    const std::vector<float> toShore = held && levels ? heldShore(m, *held, *levels, beds) : std::vector<float>();
    const auto levelOf = [&](size_t at) {
        const size_t p = size_t(m.owner[at]);  // a held one's
        return toShore.empty() || p >= levels->size() ? std::nanf("") : (*levels)[p];
    };
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i) {
            const size_t at = size_t(j) * size_t(g.width) + size_t(i);
            if (ours(at)) continue;
            const bool placed = isHeld(at);
            const float level = placed ? levelOf(at) : 0.0f;
            if (!std::isfinite(level)) continue;
            gnd::Cell& c = g.cells[at];
            for (int k = 0; k < 4; ++k) {
                const int gx = i + (k & 1), gy = j + (k >> 1);
                const int ex = std::clamp(gx, w0, w1), ey = std::clamp(gy, h0, h1);
                const int d = std::max(std::abs(gx - ex), std::abs(gy - ey));
                if (d >= cells) continue;
                const float edge = ourAt(ex, ey);
                if (std::isnan(edge)) continue;
                const float was = c.h[k];
                if (placed) {  // up is -y: its land as it is, its bed under its water still, its models not told
                    if (!(was > level) && !wasBed(beds, at, k)) continue;
                    const float shore = toShore[size_t(gy) * (size_t(g.width) + 1) + size_t(gx)];
                    c.h[k] += (std::max(edge, level + kKeepWet) - was) * (1.0f - smooth(float(d) / float(cells))) *
                              smooth(shore / float(kHeldShore));
                    continue;
                }
                c.h[k] = edge + (c.h[k] - edge) * smooth(float(d) / float(cells));
                if (moved) (*moved)[at] += (c.h[k] - was) * 0.25f;
            }
        }
    // 3.0.24-beta.99 (a lime patch on payon's river: a gap's ground stitched up over the water laid across it): a gap
    // filled under water across keeps its ground under that water
    const size_t all = size_t(g.width) * size_t(g.height);
    if (m.filled.size() >= all && m.gapWater.size() >= all * 4)
        for (size_t at = 0; at < all; ++at) {
            if (!m.filled[at] || (at < m.lake.size() && m.lake[at])) continue;  // 3.0.27-beta.31: a lake's reach as it is
            for (int k = 0; k < 4; ++k) {
                const float s = m.gapWater[at * 4 + size_t(k)];
                if (std::isfinite(s)) g.cells[at].h[k] = std::max(g.cells[at].h[k], s + kGapUnder);
            }
        }
}

size_t easeBetween(Merged& m, int cells, const std::vector<float>& levels, const std::vector<uint8_t>& fixed,
                   std::vector<float>* moved) {
    gnd::Ground& g = m.g;
    const int W = g.width, H = g.height;
    const size_t pieces = m.rects.size();
    if (W <= 0 || H <= 0 || cells <= 0 || pieces < 2 || m.owner.size() != g.cells.size() ||
        g.cells.size() < size_t(W) * size_t(H))
        return 0;
    const float none = std::nanf("");
    const auto cellAt = [&](int x, int y) -> long {
        return x < 0 || y < 0 || x >= W || y >= H ? -1L : long(y) * long(W) + long(x);
    };
    const auto takes = [&](int p) { return p >= 0 && size_t(p) < pieces && !(size_t(p) < fixed.size() && fixed[p]); };
    // each piece's points: its rectangle's, (x1 - x0 + 1) x (y1 - y0 + 1); its change at its seam points (NaN none)
    std::vector<std::vector<float>> delta(pieces);
    // 3.0.27-beta.28: the height a point's sides meet at where their waters keep none between them (NaN elsewhere)
    std::vector<std::vector<float>> apartAt(pieces);
    std::vector<int> rx(pieces), ry(pieces), rw(pieces), rh(pieces);
    for (size_t p = 0; p < pieces; ++p) {
        const Merged::Rect& r = m.rects[p];
        rx[p] = r.x0, ry[p] = r.y0, rw[p] = std::max(r.x1 - r.x0 + 1, 0), rh[p] = std::max(r.y1 - r.y0 + 1, 0);
        if (takes(int(p))) {
            delta[p].assign(size_t(rw[p]) * size_t(rh[p]), none);
            apartAt[p].assign(size_t(rw[p]) * size_t(rh[p]), none);
        }
    }
    // a grid point's cells: (X - 1, Y - 1) its corner 3, (X, Y - 1) its 2, (X - 1, Y) its 1, (X, Y) its 0
    const int offX[4] = {-1, 0, -1, 0}, offY[4] = {-1, -1, 0, 0}, cornerOf[4] = {3, 2, 1, 0};
    bool any = false;
    for (int Y = 0; Y <= H; ++Y)
        for (int X = 0; X <= W; ++X) {
            int who[4] = {0, 0, 0, 0}, count[4] = {0, 0, 0, 0}, n = 0;
            float sum[4] = {0, 0, 0, 0};
            bool oursThere = false;
            for (int q = 0; q < 4 && !oursThere; ++q) {
                const long at = cellAt(X + offX[q], Y + offY[q]);
                if (at < 0 || g.cells[size_t(at)].top < 0) continue;
                const int o = m.owner[size_t(at)];
                if (o == -1) oursThere = true;
                if (!takes(o)) continue;
                int k = 0;
                while (k < n && who[k] != o) ++k;
                if (k == n) who[n++] = o;
                sum[k] += g.cells[size_t(at)].h[cornerOf[q]], ++count[k];
            }
            if (oursThere || n < 2) continue;  // ours: the stitch eases them to it
            float target = 0.0f;
            for (int k = 0; k < n; ++k) target += sum[k] / float(count[k]);
            target /= float(n);
            const float middle = target;
            // 3.0.27-beta.21 (gef_fild09|10 58 apart in gef_fild03's ring: the middle over the sea's water, its side
            // held under it, the dry one only halfway down): the middle moved to where each one's water lets it be -
            // a side under its water no higher than kKeepWet under it, one over it no lower than kKeepWet over it
            float lo = -std::numeric_limits<float>::infinity(), hi = std::numeric_limits<float>::infinity();
            // 3.0.27-beta.29 (the census 17.12, Geffen's ring: gef_fild13's shore by the seam at its water's edge,
            // gef_fild09's lake bed 20 deep - the middle pulled gef_fild13's corners a little under its water 10 down,
            // those a little over it stayed: teeth along the seam): all of them under their waters - they meet at the
            // shallowest one's (a shore at its water's edge kept, the deeper beds up to it)
            bool allWet = true;
            float shallowest = std::numeric_limits<float>::infinity();
            // 3.0.27-beta.57: the highest water one of them lies under, the lowest any of them has (up is -y)
            float highest = std::numeric_limits<float>::infinity(), lowest = -highest;
            for (int k = 0; k < n; ++k) {
                const float level = size_t(who[k]) < levels.size() ? levels[size_t(who[k])] : none;
                const float mean = sum[k] / float(count[k]);
                if (!std::isfinite(level)) {
                    allWet = false;
                    continue;
                }
                lowest = std::max(lowest, level);
                if (mean > level) {  // up is -y: under it
                    highest = std::min(highest, level);
                    lo = std::max(lo, level + kKeepWet);
                    shallowest = std::min(shallowest, mean);
                } else {
                    hi = std::min(hi, level - kKeepWet);
                    allWet = false;
                }
            }
            if (allWet) target = shallowest;
            // 3.0.27-beta.28 (TestHD 17.12 on .27: south of Geffen gef_fild07's and gef_fild00's corners 52 over
            // gef_fild09's lake - their land over their water at 10, the lake's bed under its own at 60: each side as far
            // as its own water let it, a straight wall between): no height both keep to, more than kApartWall between
            // - they meet at the dry side's water's edge (hi), the wet one's bed up out of its water there (its shore;
            // its water stays under it). 3.0.27-beta.29 (the census 17.12: kApartWall or less, each one as far as its
            // own water let it - gef_fild13's land 25 over gef_fild09's lake, a straight bank along the seam): they
            // meet halfway between their waters, each side that little past its own
            const bool across = lo > hi, apart = lo > hi + kApartWall;
            // 3.0.27-beta.57 (F106, yuno_fild07's ring on TestHD 22.12: ein_fild07's river bed drawn 185 down under
            // yuno_fild11's lake, its water led down over it - a wave 200 high): two waters further than kWatersApart
            // apart - a bank over the higher one, all along where it comes to the seam, the lower map's shore too
            const bool parted = lowest - highest > kWatersApart;
            if (parted) target = std::min({highest - kBankOver, hi, middle});
            else if (apart) target = hi;
            else if (across) target = (lo + hi) * 0.5f;
            else target = std::clamp(target, lo, hi);
            for (int k = 0; k < n; ++k) {
                const size_t p = size_t(who[k]);
                const int lx = X - rx[p], ly = Y - ry[p];
                if (lx < 0 || ly < 0 || lx >= rw[p] || ly >= rh[p]) continue;
                const size_t o = size_t(ly) * size_t(rw[p]) + size_t(lx);
                delta[p][o] = target - sum[k] / float(count[k]);
                apartAt[p][o] = across || parted ? target : none;
                any = true;
            }
        }
    if (!any) return 0;
    size_t movedCorners = 0;
    for (size_t p = 0; p < pieces; ++p) {
        if (!takes(int(p))) continue;
        const int w = rw[p], h = rh[p];
        const size_t n = size_t(w) * size_t(h);
        const std::vector<float>& dl = delta[p];
        const auto ownCell = [&](int x, int y) -> long {  // its rectangle's cell (x, y) when it is its own
            const long at = cellAt(rx[p] + x, ry[p] + y);
            return at >= 0 && m.owner[size_t(at)] == int(p) && g.cells[size_t(at)].top >= 0 ? at : -1L;
        };
        std::vector<uint8_t> mine(n, 0);  // the points its own cells touch: the way its change goes
        for (int y = 0; y + 1 < h; ++y)
            for (int x = 0; x + 1 < w; ++x)
                if (ownCell(x, y) >= 0)
                    for (int k = 0; k < 4; ++k) mine[size_t(y + (k >> 1)) * size_t(w) + size_t(x + (k & 1))] = 1;
        // 3.0.27-beta.29 (the census 17.12: 2066 cells of the 74 maps' rings with their corners pulled 20 apart or more
        // - gef_fild13's land by gef_fild07 down 13, by gef_fild09's lake 45, a straight cliff 50 high along the line
        // halfway between the two seams, where the nearest seam point gave its change alone): the change at a point
        // the seam points' within reach, weighed by their nearness (core/seam_carry)
        const Carried carriedOver = carry(dl, mine, w, h, cells);
        const std::vector<float>& carried = carriedOver.change;
        const std::vector<float>& d = carriedOver.distance;
        const std::vector<int32_t>& src = carriedOver.nearest;
        if (carried.size() < n || std::none_of(dl.begin(), dl.end(), [](float v) { return std::isfinite(v); }))
            continue;
        const float reach = float(cells);
        const float level = p < levels.size() ? levels[p] : none;
        // 3.0.27-beta.29 (the census 17.12: gef_fild09's edge column at 80 by its shore at 60, its level - one grid
        // point's corners a little under and a little over its water, one held under it, one carried 40 up: a crack in
        // the piece): a point's corners kept to one side of the water - under it or over it by their mean
        std::vector<float> pointMean(n, none);
        if (std::isfinite(level)) {
            std::vector<float> pointSum(n, 0.0f);
            std::vector<uint8_t> pointCount(n, 0);
            for (int y = 0; y + 1 < h; ++y)
                for (int x = 0; x + 1 < w; ++x) {
                    const long at = ownCell(x, y);
                    if (at < 0) continue;
                    for (int k = 0; k < 4; ++k) {
                        const size_t o = size_t(y + (k >> 1)) * size_t(w) + size_t(x + (k & 1));
                        pointSum[o] += g.cells[size_t(at)].h[k], ++pointCount[o];
                    }
                }
            for (size_t o = 0; o < n; ++o)
                if (pointCount[o]) pointMean[o] = pointSum[o] / float(pointCount[o]);
        }
        for (int y = 0; y + 1 < h; ++y)
            for (int x = 0; x + 1 < w; ++x) {
                const long at = ownCell(x, y);
                if (at < 0) continue;
                gnd::Cell& c = g.cells[size_t(at)];
                float change = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    const size_t o = size_t(y + (k >> 1)) * size_t(w) + size_t(x + (k & 1));
                    if (src[o] < 0 || !(d[o] < reach) || !std::isfinite(carried[o])) continue;
                    const float was = c.h[k];
                    float now = was + carried[o] * (1.0f - smooth(d[o] / reach));
                    // 3.0.27-beta.28 (prt_gld's ring: prt_fild06's edge row its sea's bed, its shore behind lifted
                    // over the seam by the bed's change): where the waters keep no height between them no corner
                    // carried past the height they meet at - nor kept to its own water's side there (.29: the dry
                    // one's too, halfway between the waters)
                    const float meet = apartAt[p][size_t(src[o])];
                    if (std::isfinite(meet))
                        now = now < was ? std::max(now, std::min(was, meet)) : std::min(now, std::max(was, meet));
                    else if (std::isfinite(level)) {  // up is -y: under its water a corner deeper than its level
                        const bool under = std::isfinite(pointMean[o]) ? pointMean[o] > level : was > level;
                        if (under) now = std::max(now, std::min(was, level + kKeepWet));
                        else now = std::min(now, std::max(was, level - kKeepWet));
                    }
                    if (!(std::fabs(now - was) > 1e-6f)) continue;
                    c.h[k] = now;
                    change += now - was;
                    ++movedCorners;
                }
                if (moved && size_t(at) < moved->size()) (*moved)[size_t(at)] += change * 0.25f;
            }
    }
    return movedCorners;
}

gnd::Ground ringOnly(const Merged& m) {
    gnd::Ground g;
    g.width = m.g.width, g.height = m.g.height, g.zoom = m.g.zoom;
    g.textures = m.g.textures, g.surfaces = m.g.surfaces, g.cells = m.g.cells;
    for (size_t at = 0; at < g.cells.size(); ++at)
        if (!m.theirs[at]) g.cells[at].top = g.cells[at].front = g.cells[at].right = -1;
    return g;
}

void nothingAtLand(gnd::Ground& ring, const Merged& m, const std::vector<float>& corners) {
    const int w = ring.width, h = ring.height;
    if (w <= 0 || h <= 0 || ring.cells.size() < size_t(w) * size_t(h) ||
        corners.size() < size_t(w + 1) * size_t(h + 1))
        return;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Cell& c = ring.cells[size_t(y) * size_t(w) + size_t(x)];
            if (c.top >= 0 || m.hangs(x, y)) continue;  // 3.0.27-beta.58: a hung map's at its own file's
            // ours with ground: the game draws it there (3.0.24-beta.97: ours with none - the land past the ring takes
            // it, at its height: no wall up to the editor's 0 over the sea)
            const size_t at = size_t(y) * size_t(w) + size_t(x);
            // (3.0.27-beta.48: nor our filler past the lids, the land's: a wall over it by the makers' height else)
            if (x >= m.ox && y >= m.oy && x < m.ox + m.ourWidth && y < m.oy + m.ourHeight && at < m.g.cells.size() &&
                m.g.cells[at].top >= 0 && !m.leftAt(x, y))
                continue;
            for (int k = 0; k < 4; ++k) {
                const float v = corners[size_t(y + (k >> 1)) * size_t(w + 1) + size_t(x + (k & 1))];
                if (std::isfinite(v)) c.h[k] = v;
            }
        }
}

void moveToOurs(terrain::Mesh& mesh, const Merged& m, const gnd::Ground& ours) {
    const float sx = -(float(m.ox) + float(ours.width) * 0.5f - float(m.g.width) * 0.5f) * m.g.zoom;
    const float sz = -(float(m.oy) + float(ours.height) * 0.5f - float(m.g.height) * 0.5f) * m.g.zoom;
    for (terrain::Vertex& v : mesh.vertices) v.pos[0] += sx, v.pos[2] += sz;
    for (terrain::Chunk& c : mesh.chunks) c.lo[0] += sx, c.hi[0] += sx, c.lo[2] += sz, c.hi[2] += sz;
}

void appendMesh(terrain::Mesh& to, const terrain::Mesh& from, const std::vector<int>& textures, float dx, float lift,
                float dz, const parallel::For& run) {
    const uint32_t vertexBase = uint32_t(to.vertices.size()), indexBase = uint32_t(to.indices.size());
    const uint32_t batchBase = uint32_t(to.batches.size());
    to.vertices.resize(vertexBase + from.vertices.size());  // (terrain::Mesh's are left as they are till written)
    parallel::inRuns(run, from.vertices.size(), 16384, [&](size_t k, size_t end) {
        for (; k < end; ++k) {
            terrain::Vertex& v = to.vertices[vertexBase + k];
            v = from.vertices[k];
            v.pos[0] += dx, v.pos[1] += lift, v.pos[2] += dz;
            v.plain += lift;
        }
    });
    to.indices.resize(indexBase + from.indices.size());
    parallel::inRuns(run, from.indices.size(), 131072, [&](size_t k, size_t end) {  // each its batch's own
        std::copy(from.indices.begin() + ptrdiff_t(k), from.indices.begin() + ptrdiff_t(end),
                  to.indices.begin() + ptrdiff_t(indexBase + k));
    });
    for (terrain::Batch b : from.batches) {
        b.firstVertex += vertexBase, b.firstIndex += indexBase;
        if (!textures.empty())
            b.texture = b.texture >= 0 && size_t(b.texture) < textures.size() ? textures[size_t(b.texture)] : -1;
        to.batches.push_back(b);
    }
    for (terrain::Chunk c : from.chunks) {
        c.firstVertex += vertexBase, c.firstBatch += batchBase;
        c.lo[0] += dx, c.hi[0] += dx, c.lo[1] += lift, c.hi[1] += lift, c.lo[2] += dz, c.hi[2] += dz;
        to.chunks.push_back(c);
    }
}

size_t softenBorder(gnd::Ground& g, const std::vector<uint8_t>& walk, bool water, float waterLevel,
                    const std::function<float(int x, int y)>& acrossAt, std::vector<float>* moved) {
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (moved) moved->assign(n, 0.0f);
    if (!n || g.cells.size() < n || walk.size() < n || !acrossAt) return 0;
    // the cells kept as they are: walked on, under the water (up is -y); one of no top (the makers' nothing round the
    // edge) let through - its height no one's, nothing drawn there
    // 3.0.27-beta.22: moat - one under its water no one walks on (kept, the seam's way let through it near the edge)
    std::vector<uint8_t> keep(n, 0), moat(n, 0);
    for (size_t i = 0; i < n; ++i) {
        const gnd::Cell& c = g.cells[i];
        bool wet = false;
        if (water && c.top >= 0)
            for (const float v : c.h) wet = wet || v > waterLevel;
        keep[i] = (walk[i] && c.top >= 0) || wet ? 1 : 0;
        moat[i] = wet && !walk[i] ? 1 : 0;
    }
    const int cw = w + 1, ch = h + 1;
    const size_t corners = size_t(cw) * size_t(ch);
    const auto cellAt = [w, h](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h; };
    // a corner free: all its cells eased-able; its old height their corners' mean; walked: one of its cells walked on.
    // 3.0.27-beta.22: by a moat - its cells eased-able or a moat's, one of them eased-able at least (its height theirs
    // alone: the moat's corners as they were); wet - all of them a moat's (the seam's way only)
    std::vector<uint8_t> free(corners, 0), walked(corners, 0), byMoat(corners, 0), wetOnly(corners, 0);
    std::vector<float> old(corners, 0.0f);
    std::vector<int32_t> walkCell(corners, -1);
    for (int cy = 0; cy < ch; ++cy)
        for (int cx = 0; cx < cw; ++cx) {
            const size_t c = size_t(cy) * size_t(cw) + size_t(cx);
            bool any = false, allFree = true, allPass = true, anyFree = false;
            float sum = 0.0f, sumFree = 0.0f;
            int count = 0, countFree = 0;
            for (int dy = -1; dy <= 0; ++dy)
                for (int dx = -1; dx <= 0; ++dx) {
                    const int x = cx + dx, y = cy + dy;
                    if (!cellAt(x, y)) continue;
                    const size_t i = size_t(y) * size_t(w) + size_t(x);
                    any = true;
                    allFree = allFree && !keep[i];
                    allPass = allPass && (!keep[i] || moat[i]);
                    anyFree = anyFree || !keep[i];
                    if (walk[i] && g.cells[i].top >= 0) walked[c] = 1, walkCell[c] = int32_t(i);
                    if (g.cells[i].top < 0) continue;  // no top: its height no one's
                    const float v = g.cells[i].h[(cx - x) | ((cy - y) << 1)];
                    sum += v, ++count;
                    if (!keep[i]) sumFree += v, ++countFree;
                }
            free[c] = any && allFree ? 1 : 0;
            byMoat[c] = any && !allFree && allPass && anyFree ? 1 : 0;
            wetOnly[c] = any && !allFree && allPass && !anyFree ? 1 : 0;
            old[c] = byMoat[c] ? (countFree ? sumFree / float(countFree) : std::nanf(""))
                               : count ? sum / float(count) : std::nanf("");
        }
    // the walked land's distance (corners, chamfer 1 and 1.414, two passes) and its nearest walked cell
    const float kFar = 1e9f, kDiag = 1.41421356f;
    std::vector<float> toWalk(corners, kFar);
    std::vector<int32_t> nearWalk(corners, -1);
    for (size_t c = 0; c < corners; ++c)
        if (walked[c]) toWalk[c] = 0.0f, nearWalk[c] = walkCell[c];
    const auto relax = [&](size_t c, int x, int y, float step) {
        if (x < 0 || y < 0 || x >= cw || y >= ch) return;
        const size_t o = size_t(y) * size_t(cw) + size_t(x);
        if (toWalk[o] + step < toWalk[c]) toWalk[c] = toWalk[o] + step, nearWalk[c] = nearWalk[o];
    };
    for (int cy = 0; cy < ch; ++cy)
        for (int cx = 0; cx < cw; ++cx) {
            const size_t c = size_t(cy) * size_t(cw) + size_t(cx);
            relax(c, cx - 1, cy, 1.0f), relax(c, cx, cy - 1, 1.0f);
            relax(c, cx - 1, cy - 1, kDiag), relax(c, cx + 1, cy - 1, kDiag);
        }
    for (int cy = ch - 1; cy >= 0; --cy)
        for (int cx = cw - 1; cx >= 0; --cx) {
            const size_t c = size_t(cy) * size_t(cw) + size_t(cx);
            relax(c, cx + 1, cy, 1.0f), relax(c, cx, cy + 1, 1.0f);
            relax(c, cx + 1, cy + 1, kDiag), relax(c, cx - 1, cy + 1, kDiag);
        }
    // the seam's distance over free corners alone (Dijkstra from the free corners of a side with a map across)
    // 3.0.27-beta.23: past a moat (the way out of its water) - the distance from its edge: the land there up from the
    // water's edge, not from the height across (moc_fild17: its first dry corner the slope's 3 cells from the seam, 70
    // over the moat's bed within one cell - a straight steep bank along the seam)
    std::vector<float> toSeam(corners, kFar), across(corners, 0.0f), fromWet(corners, 0.0f);
    std::vector<uint8_t> viaWet(corners, 0);
    using Item = std::pair<float, size_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
    // 3.0.27-beta.22: through a moat's corners within kMoatMost of the edge
    const auto passes = [&](size_t c, float d) { return free[c] || ((byMoat[c] || wetOnly[c]) && d <= kMoatMost); };
    const auto seed = [&](int cx, int cy, int ax, int ay) {
        const size_t c = size_t(cy) * size_t(cw) + size_t(cx);
        if (!passes(c, 0.0f) || toSeam[c] == 0.0f) return;
        const float a = acrossAt(ax, ay);
        if (!std::isfinite(a)) return;
        toSeam[c] = 0.0f, across[c] = a, viaWet[c] = wetOnly[c], fromWet[c] = 0.0f;
        queue.push({0.0f, c});
    };
    for (int cy = 0; cy < ch; ++cy) {
        seed(0, cy, -1, std::min(cy, h - 1));
        seed(w, cy, w, std::min(cy, h - 1));
    }
    for (int cx = 0; cx < cw; ++cx) {
        seed(cx, 0, std::min(cx, w - 1), -1);
        seed(cx, h, std::min(cx, w - 1), h);
    }
    while (!queue.empty()) {
        const auto [d, c] = queue.top();
        queue.pop();
        if (d > toSeam[c] || d > float(kBorderMost)) continue;
        const int cx = int(c % size_t(cw)), cy = int(c / size_t(cw));
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int x = cx + dx, y = cy + dy;
                if ((!dx && !dy) || x < 0 || y < 0 || x >= cw || y >= ch) continue;
                const size_t o = size_t(y) * size_t(cw) + size_t(x);
                const float step = dx && dy ? kDiag : 1.0f, nd = d + step;
                if (!passes(o, nd) || nd >= toSeam[o]) continue;
                toSeam[o] = nd, across[o] = across[c];
                const bool wet = wetOnly[o] || wetOnly[c];  // in its water, or the first corner out of it
                viaWet[o] = wet || viaWet[c] ? 1 : 0;
                fromWet[o] = wet ? 0.0f : fromWet[c] + step;
                queue.push({nd, o});
            }
    }
    const auto smooth = [](float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    std::vector<float> eased(corners, std::nanf(""));
    for (size_t c = 0; c < corners; ++c) {
        const float dE = toSeam[c], dW = toWalk[c];
        if (!(free[c] || byMoat[c]) || dE > float(kBorderMost) || nearWalk[c] < 0) continue;
        const gnd::Cell& wc = g.cells[size_t(nearWalk[c])];
        const float edge = (wc.h[0] + wc.h[1] + wc.h[2] + wc.h[3]) * 0.25f;
        const bool shore = water && viaWet[c];  // .23: past a moat - from just over its water by its edge
        const float to = shore ? waterLevel - kDryOverWater : across[c], from = shore ? fromWet[c] : dE;
        const float target = edge + (to - edge) * smooth(dW / std::max(dW + from, 1e-3f));
        const float weight = smooth(1.0f - (dE - float(kBorderFull)) / float(kBorderMost - kBorderFull));
        eased[c] = std::isfinite(old[c]) ? old[c] + (target - old[c]) * weight : target;
        // 3.0.24-beta.83: no lower than just over its own water (up is -y), as low as it was if lower already
        const float lowest = waterLevel - kDryOverWater;
        if (water && eased[c] > lowest)
            eased[c] = std::isfinite(old[c]) ? std::max(lowest, std::min(eased[c], old[c])) : lowest;
    }
    size_t made = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            // 3.0.27-beta.22: a moat's cell - its corners over the water eased with the land's (moc_fild17's last cell
            // of the plateau down into its moat: a fin 121 over the eased land else), its wet ones as they were
            if (keep[i] && !moat[i]) continue;
            gnd::Cell& c = g.cells[i];
            float before = 0.0f, after = 0.0f;
            bool any = false;
            const bool topped = c.top >= 0;
            for (int k = 0; k < 4; ++k) {
                const size_t at = size_t(y + (k >> 1)) * size_t(cw) + size_t(x + (k & 1));
                before += c.h[k];
                if (std::isfinite(eased[at]) && (!keep[i] || c.h[k] <= waterLevel)) c.h[k] = eased[at], any = true;
                after += c.h[k];
            }
            if (!any || !topped) continue;  // no top: nothing drawn (its heights for the gaps' fill)
            ++made;
            if (moved) (*moved)[i] = (after - before) * 0.25f;
        }
    return made;
}

outskirts::FarPoint FarGround::at(int x, int y) const {
    outskirts::FarPoint p;
    const int i = x - x0, j = y - y0;
    const size_t n = size_t(w) * size_t(h);
    if (i < 0 || j < 0 || i >= w || j >= h || share.size() < n || height.size() < n || light.size() < n) return p;
    const size_t k = size_t(j) * size_t(w) + size_t(i);
    p.height = height[k], p.share = share[k], p.light = light[k];
    if (bright.size() >= n) p.bright = bright[k];
    if (water.size() >= n) p.water = water[k];
    if (sea.size() >= n) p.sea = sea[k] != 0;
    if (moved.size() >= n) p.moved = moved[k];
    if (dried.size() >= n) p.dried = dried[k] != 0;
    if (sunk.size() >= n) p.sunk = sunk[k] != 0;
    if (whose.size() >= n && whose[k] < boxes.size()) p.box = boxes[whose[k]];
    if (albedo.size() >= n * 3)
        for (int c = 0; c < 3; ++c) p.albedo[c] = albedo[k * 3 + size_t(c)];
    return p;
}

namespace {
bool cornerOf(const FarGround& f, const std::vector<uint8_t>& told, int x, int y) {  // whether told at one of a cell's
    if (told.empty()) return false;
    for (int k = 0; k < 4; ++k) {
        const int i = x - f.x0 + (k & 1), j = y - f.y0 + (k >> 1);
        if (i >= 0 && j >= 0 && i < f.w && j < f.h && told[size_t(j) * size_t(f.w) + size_t(i)]) return true;
    }
    return false;
}
}  // namespace

bool FarGround::leftDry(int x, int y) const { return cornerOf(*this, dried, x, y); }

bool FarGround::underRing(int x, int y) const { return cornerOf(*this, sunk, x, y) && !leftDry(x, y); }

namespace {
// farGroundOf's waters by the ring's edge (kFarTilt): `laid` how far down each corner's ground goes there, `ring` the
// ring's height at it (NaN off it); `quads` how wide the land is drawn in there (outskirts::quadStepOf)
void endWaters(FarGround& f, const std::vector<uint16_t>& count, const std::vector<float>& laid,
               const std::vector<float>& ring, const std::function<float(int x, int y)>& landWater,
               const std::function<int(int x, int y)>& quads) {
    const size_t n = f.height.size();
    const auto round = [&f](size_t o, const auto& each) {
        const int x = int(o % size_t(f.w)), y = int(o / size_t(f.w));
        for (int k = 0; k < 9; ++k) {
            const int X = x - 1 + k % 3, Y = y - 1 + k / 3;
            if (k != 4 && X >= 0 && Y >= 0 && X < f.w && Y < f.h) each(size_t(Y) * size_t(f.w) + size_t(X));
        }
    };
    const auto low = [&](size_t o) { return laid[o] > kFarTilt && std::isfinite(f.water[o]) && !f.sea[o]; };
    // from the ring's water at its edge on by theirs, and over their land laid down under it
    std::vector<size_t> on;
    enum : uint8_t { kNot, kComes, kUnder, kDryEdge };  // kUnder: the ring there, no way; its dry land by its edge
    std::vector<uint8_t> flows(n, kNot);
    std::vector<float> level(n, 0.0f);  // the ring's water's that comes there
    const auto comes = [&](size_t o, float by) {
        const auto sunk = [&] {  // up is -y
            return count[o] && std::isnan(f.water[o]) && laid[o] > kFarTilt && f.height[o] + laid[o] > by + 1.0f;
        };
        if (!low(o) && (flows[o] == kDryEdge || !sunk())) return;
        flows[o] = kComes, level[o] = by;
        on.push_back(o);
    };
    for (size_t o = 0; o < n; ++o) {
        if (!std::isfinite(ring[o]) || !count[o]) continue;
        bool edge = false;
        round(o, [&](size_t q) { edge = edge || !std::isfinite(ring[q]); });
        const int x = int(o % size_t(f.w)) + f.x0, y = int(o / size_t(f.w)) + f.y0;
        const float by = edge && landWater ? landWater(x, y) : std::nanf("");
        if (std::isfinite(by)) comes(o, by);
        if (flows[o] != kComes) flows[o] = !edge ? kUnder : std::isfinite(by) ? kNot : kDryEdge;
    }
    for (size_t from = 0; from < on.size(); ++from)
        round(on[from], [&](size_t q) {
            if (flows[q] == kNot || flows[q] == kDryEdge) comes(q, level[on[from]]);
        });
    for (const size_t o : on)
        if (std::isnan(f.water[o])) {
            if (f.sunk.empty()) f.sunk.assign(n, 0);
            f.sunk[o] = 1;
        }
    std::vector<size_t> out;
    for (size_t o = 0; o < n; ++o)
        if ((flows[o] == kNot || flows[o] == kDryEdge) && low(o)) out.push_back(o);
    if (out.empty()) return;
    f.dried.assign(n, 0);
    for (const size_t o : out) f.dried[o] = 1;
    // what is left of it behind a bank: twice as wide as the quads the land is drawn in there - on the first half none
    // of the water, on the other it ends under the land
    std::vector<size_t> bank = out;  // from them outwards, `off` each
    std::vector<int> off(n, -1);
    for (const size_t o : bank) off[o] = 0;
    for (size_t from = 0; from < bank.size(); ++from) {
        const int wide = quads(int(bank[from] % size_t(f.w)) + f.x0, int(bank[from] / size_t(f.w)) + f.y0);
        if (off[bank[from]] >= 2 * wide) continue;
        round(bank[from], [&](size_t q) {
            if (off[q] >= 0 || std::isnan(f.water[q]) || !count[q]) return;
            off[q] = off[bank[from]] + 1;
            f.height[q] = std::min(f.height[q], f.water[q] - kBankOver);  // up is -y
            if (off[q] <= wide) f.dried[q] = 1;
            bank.push_back(q);
        });
    }
    std::vector<uint8_t> told(n, 0);  // 1 the ground known there, 2 its light and colour too
    for (size_t o = 0; o < n; ++o)
        if (count[o] && off[o]) told[o] = std::isfinite(f.water[o]) ? 1 : 3;
    // from the ground round them inwards, then smooth
    const auto fill = [&](const std::vector<size_t>& of, uint8_t bit, const auto& take) {
        std::vector<size_t> left = of;
        while (!left.empty()) {
            std::vector<size_t> known, after;
            for (const size_t o : left) (take(o, bit) ? known : after).push_back(o);
            if (known.empty()) break;
            for (const size_t o : known) told[o] = uint8_t(told[o] | bit);
            left.swap(after);
        }
        for (int sweep = 0; sweep < kFarSmooth; ++sweep) {
            for (const size_t o : of) take(o, bit);
            for (auto it = of.rbegin(); it != of.rend(); ++it) take(*it, bit);
        }
    };
    fill(out, 1, [&](size_t o, uint8_t bit) {
        float sum = 0.0f;
        int k = 0;
        round(o, [&](size_t q) {
            if (told[q] & bit) sum += f.height[q], ++k;
        });
        if (k) f.height[o] = sum / float(k);
        return k > 0;
    });
    fill(bank, 2, [&](size_t o, uint8_t bit) {
        float sum[4] = {};
        int k = 0, coloured = 0;
        round(o, [&](size_t q) {
            if (!(told[q] & bit)) return;
            sum[3] += f.light[q], ++k;
            if (f.albedo[q * 3] < 0.0f) return;
            for (size_t ch = 0; ch < 3; ++ch) sum[ch] += f.albedo[q * 3 + ch];
            ++coloured;
        });
        if (k) f.light[o] = sum[3] / float(k);
        if (coloured)
            for (size_t ch = 0; ch < 3; ++ch) f.albedo[o * 3 + ch] = sum[ch] / float(coloured);
        return k > 0;
    });
    for (const size_t o : bank)
        if (f.dried[o]) f.water[o] = std::nanf("");
}
}  // namespace

FarGround farGroundOf(const gnd::Ground& ours, const std::vector<Piece>& pieces, int margin,
                      const std::function<bool(int x, int y)>& alsoLand,
                      const std::function<float(int x, int y)>& landHeight,
                      const std::function<float(int x, int y)>& landWater, const parallel::For& run) {
    FarGround f;
    f.x0 = -margin, f.y0 = -margin;
    f.w = ours.width + 2 * margin + 1, f.h = ours.height + 2 * margin + 1;
    if (f.w <= 0 || f.h <= 0) return f;
    const size_t n = size_t(f.w) * size_t(f.h);
    // each corner's heights and lights of the pieces lying on it, all of them (two side by side: one land)
    std::vector<float> sum(n, 0.0f), lit(n, 0.0f), drawn(n, 0.0f);
    std::vector<uint16_t> count(n, 0);
    f.water.assign(n, std::nanf(""));  // 3.0.24-beta.83: their water's level where their cells are wet
    f.sea.assign(n, 0);
    f.whose.assign(n, 255);
    std::vector<float> colourSum(n * 3, 0.0f);  // 3.0.24-beta.92: their pictures' colours round each corner
    std::vector<uint16_t> colourCount(n, 0);
    for (const Piece& p : pieces) {
        if (!p.g || p.g->width <= 0 || p.g->height <= 0 ||
            p.g->cells.size() < size_t(p.g->width) * size_t(p.g->height))
            continue;
        const gnd::Ground& g = *p.g;
        int fx = 0, fy = 0;
        firstCell(ours, p, fx, fy);
        f.boxes.push_back({fx, fy, fx + g.width, fy + g.height});
        // a cell's light: its top's lightmap's mean brightness, against the piece's mean over its topped cells
        // (3.0.29-beta.46: each lightmap's told once)
        struct Light {
            float mean = 1.0f, drawn = 1.0f;
        };
        std::vector<Light> lights(g.lightmaps.size() + 1);  // the last: none
        for (size_t lm = 0; lm < g.lightmaps.size(); ++lm) {
            int all = 0, inner = 0;
            for (const uint8_t v : g.lightmaps[lm].brightness) all += v;
            lights[lm].mean = float(all) / 64.0f;
            for (int ty = 1; ty < 7; ++ty)
                for (int tx = 1; tx < 7; ++tx) inner += g.lightmaps[lm].brightness[ty * 8 + tx];
            // 3.0.27-beta.62: as it is drawn, 0-1 - none of its outer texels, the makers' black at their map's edge
            lights[lm].drawn = float(inner) / (36.0f * 255.0f);
        }
        const auto lightOf = [&g, &lights](const gnd::Cell& c) -> const Light& {
            if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return lights.back();
            return lights[std::min<size_t>(g.surfaces[size_t(c.top)].lightmap, lights.size() - 1)];
        };
        double litSum = 0.0;
        size_t litCount = 0;
        for (const gnd::Cell& c : g.cells)
            if (c.top >= 0) litSum += lightOf(c).mean, ++litCount;
        const float litMean = litCount ? std::max(float(litSum / double(litCount)), 1.0f) : 1.0f;
        const std::vector<uint8_t> border = outskirts::makersBorderOf(g);  // 3.0.27-beta.44: no colour of the land's
        for (int ly = 0; ly < g.height; ++ly)
            for (int lx = 0; lx < g.width; ++lx) {
                const size_t cellAt = size_t(ly) * size_t(g.width) + size_t(lx);
                const gnd::Cell& c = g.cells[cellAt];
                if (c.top < 0 || (p.left && cellAt < p.left->size() && (*p.left)[cellAt])) continue;  // .48: left
                const Light& light = lightOf(c);
                const float l = std::clamp(light.mean / litMean, 0.3f, 2.0f), its = light.drawn;
                bool wet = false;  // up is -y: a corner under its water
                if (p.water)
                    for (const float v : c.h) wet = wet || v > p.waterLevel;
                // 3.0.24-beta.92: its colour - its picture's mean times its surface's (the black edge none)
                float colour[3] = {-1.0f, -1.0f, -1.0f};
                if (p.means && size_t(c.top) < g.surfaces.size() && !border[cellAt]) {
                    const gnd::Surface& s = g.surfaces[size_t(c.top)];
                    const size_t t = size_t(s.texture);
                    if (s.texture >= 0 && t * 3 + 2 < p.means->size() && (*p.means)[t * 3] >= 0.0f) {
                        float sum = 0.0f;
                        for (int ch = 0; ch < 3; ++ch) {
                            const float tint = float((s.color >> (16 - 8 * ch)) & 255u) / 255.0f;
                            colour[ch] = (*p.means)[t * 3 + size_t(ch)] * tint;
                            sum += colour[ch];
                        }
                        if (sum < 0.03f) colour[0] = -1.0f;
                    }
                }
                for (int k = 0; k < 4; ++k) {
                    const int X = fx + lx + (k & 1) - f.x0, Y = fy + ly + (k >> 1) - f.y0;
                    if (X < 0 || Y < 0 || X >= f.w || Y >= f.h) continue;
                    const size_t o = size_t(Y) * size_t(f.w) + size_t(X);
                    sum[o] += c.h[k] + p.lift;
                    lit[o] += l, drawn[o] += its;
                    if (count[o] < 0xFFFF) ++count[o];
                    if (wet && std::isnan(f.water[o]))
                        f.water[o] = p.waterLevel + p.lift, f.sea[o] = p.sea ? 1 : 0,
                        f.whose[o] = uint8_t(std::min<size_t>(f.boxes.size() - 1, 255));
                    if (colour[0] >= 0.0f && colourCount[o] < 0xFFFF) {
                        for (int ch = 0; ch < 3; ++ch) colourSum[o * 3 + size_t(ch)] += colour[ch];
                        ++colourCount[o];
                    }
                }
            }
    }
    // distances on the corners (chamfer 1 and 1.414, two passes) from where `from` holds - off the box counts as
    // `offBox`; each its nearest source's corner (src)
    const float kFar = 1e9f, kDiag = 1.41421356f;
    const auto chamfer = [&](const std::function<bool(size_t)>& from, bool offBox, std::vector<float>& d,
                             std::vector<int32_t>* src) {
        d.assign(n, kFar);
        if (src) src->assign(n, -1);
        for (size_t o = 0; o < n; ++o)
            if (from(o)) {
                d[o] = 0.0f;
                if (src) (*src)[o] = int32_t(o);
            }
        const auto nearer = [&](size_t o, size_t q, float by) {
            if (d[q] + by < d[o]) {
                d[o] = d[q] + by;
                if (src) (*src)[o] = (*src)[q];
            }
        };
        const auto step = [&](size_t o, int x, int y, float by) {
            if (x < 0 || y < 0 || x >= f.w || y >= f.h) {
                if (offBox && by < d[o]) d[o] = by;  // the box's edge: a source just past it
                return;
            }
            nearer(o, size_t(y) * size_t(f.w) + size_t(x), by);
        };
        const size_t row = size_t(f.w);
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x) {
                const size_t o = size_t(y) * row + size_t(x);
                if (x > 0 && y > 0 && x + 1 < f.w) {
                    nearer(o, o - 1, 1.0f), nearer(o, o - row, 1.0f);
                    nearer(o, o - row - 1, kDiag), nearer(o, o - row + 1, kDiag);
                    continue;
                }
                step(o, x - 1, y, 1.0f), step(o, x, y - 1, 1.0f);
                step(o, x - 1, y - 1, kDiag), step(o, x + 1, y - 1, kDiag);
            }
        for (int y = f.h - 1; y >= 0; --y)
            for (int x = f.w - 1; x >= 0; --x) {
                const size_t o = size_t(y) * row + size_t(x);
                if (x > 0 && x + 1 < f.w && y + 1 < f.h) {
                    nearer(o, o + 1, 1.0f), nearer(o, o + row, 1.0f);
                    nearer(o, o + row + 1, kDiag), nearer(o, o + row - 1, kDiag);
                    continue;
                }
                step(o, x + 1, y, 1.0f), step(o, x, y + 1, 1.0f);
                step(o, x + 1, y + 1, kDiag), step(o, x - 1, y + 1, kDiag);
            }
    };
    const auto byRows = [&run, &f](const std::function<void(int y)>& body) {
        parallel::inRuns(run, size_t(f.h), 32, [&](size_t from, size_t to) {
            for (size_t y = from; y < to; ++y) body(int(y));
        });
    };
    std::vector<uint8_t> land(n, 0);  // theirs or the ring's: no edge between them
    byRows([&](int y) {
        for (int x = 0; x < f.w; ++x) {
            const size_t o = size_t(y) * size_t(f.w) + size_t(x);
            land[o] = count[o] || (alsoLand && alsoLand(x + f.x0, y + f.y0)) ? 1 : 0;
        }
    });
    // the gaps closed (land grown by kFarGap, then shrunk by it): theirs - the nearest of theirs' height and light
    {
        std::vector<float> grown, shrunk, toTheirs;
        std::vector<int32_t> nearest;
        parallel::all(run, 2, [&](size_t k) {
            if (k) return chamfer([&](size_t o) { return count[o] != 0; }, false, toTheirs, &nearest);
            chamfer([&](size_t o) { return land[o] != 0; }, false, grown, nullptr);
            chamfer([&](size_t o) { return grown[o] > float(kFarGap); }, true, shrunk, nullptr);
        });
        for (size_t o = 0; o < n; ++o) {
            if (land[o] || !(grown[o] <= float(kFarGap)) || !(shrunk[o] > float(kFarGap)) || nearest[o] < 0) continue;
            // 3.0.24-beta.90 (R-B5URTU's left: a hole where payon, pay_fild01 and pay_fild07 meet given a far map's
            // -91 - a dark fin in the river): from theirs within kFarGap alone - a gap by the ring's land is not theirs
            if (!(toTheirs[o] <= float(kFarGap))) continue;
            const size_t s = size_t(nearest[o]);
            // 3.0.27-beta.63 (prt_fild03 looking south: an isle of 60 cells with ruled shores beside izlude): by a
            // sea's water the sea, no strip of its bed with no water over it - the land banked it up as lower ground
            if (f.sea[s]) continue;
            sum[o] = sum[s] / float(count[s]), lit[o] = lit[s] / float(count[s]);
            drawn[o] = drawn[s] / float(count[s]), count[o] = 1;
            if (colourCount[s]) {  // 3.0.24-beta.92: and its colour
                for (int ch = 0; ch < 3; ++ch)
                    colourSum[o * 3 + size_t(ch)] = colourSum[s * 3 + size_t(ch)] / float(colourCount[s]);
                colourCount[o] = 1;
            }
            land[o] = 1;
        }
    }
    // how far in from where none lies: the outer edge 0, kFarEase cells in whole. 3.0.27-beta.59 (F128): the end of our
    // sheet is none - a map going on past it whole to there (a wall round the world in the last cells of the land else)
    std::vector<float> in(n, kFar);
    for (size_t o = 0; o < n; ++o)
        if (!land[o]) in[o] = 0.0f;
    const auto relax = [&](size_t o, int x, int y, float step) {
        if (x < 0 || y < 0 || x >= f.w || y >= f.h) return;
        in[o] = std::min(in[o], in[size_t(y) * size_t(f.w) + size_t(x)] + step);
    };
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const size_t o = size_t(y) * size_t(f.w) + size_t(x);
            relax(o, x - 1, y, 1.0f), relax(o, x, y - 1, 1.0f);
            relax(o, x - 1, y - 1, kDiag), relax(o, x + 1, y - 1, kDiag);
        }
    for (int y = f.h - 1; y >= 0; --y)
        for (int x = f.w - 1; x >= 0; --x) {
            const size_t o = size_t(y) * size_t(f.w) + size_t(x);
            relax(o, x + 1, y, 1.0f), relax(o, x, y + 1, 1.0f);
            relax(o, x + 1, y + 1, kDiag), relax(o, x - 1, y + 1, kDiag);
        }
    f.height.assign(n, 0.0f);
    f.share.assign(n, 0.0f);
    f.light.assign(n, 1.0f);
    f.bright.assign(n, -1.0f);
    f.albedo.assign(n * 3, -1.0f);
    for (size_t o = 0; o < n; ++o) {
        if (!count[o]) continue;
        f.height[o] = sum[o] / float(count[o]);
        f.light[o] = lit[o] / float(count[o]), f.bright[o] = drawn[o] / float(count[o]);
        if (colourCount[o])
            for (int ch = 0; ch < 3; ++ch)
                f.albedo[o * 3 + size_t(ch)] = colourSum[o * 3 + size_t(ch)] / float(colourCount[o]);
        float s = std::clamp((in[o] - 1.0f) / float(kFarEase), 0.0f, 1.0f);  // its own edge (1 from none) 0
        f.share[o] = s * s * (3.0f - 2.0f * s);
    }
    // 3.0.27-beta.19: on the ring's land or beside it at its height (beside: the mean of its corners round), that
    // change carried in from the nearest such corner, none kFarJoin off; a corner under their water kept under it
    if (landHeight) {
        std::vector<float> ring(n, std::nanf(""));
        byRows([&](int y) {
            for (int x = 0; x < f.w; ++x) ring[size_t(y) * size_t(f.w) + size_t(x)] = landHeight(x + f.x0, y + f.y0);
        });
        std::vector<float> delta(n, std::nanf(""));
        bool any = false;
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x) {
                const size_t o = size_t(y) * size_t(f.w) + size_t(x);
                if (!count[o]) continue;
                float r = ring[o];
                if (!std::isfinite(r)) {
                    float sum = 0.0f;
                    int k = 0;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            const int X = x + dx, Y = y + dy;
                            if ((dx == 0 && dy == 0) || X < 0 || Y < 0 || X >= f.w || Y >= f.h) continue;
                            const float v = ring[size_t(Y) * size_t(f.w) + size_t(X)];
                            if (std::isfinite(v)) sum += v, ++k;
                        }
                    if (!k) continue;
                    r = sum / float(k);
                }
                delta[o] = r - f.height[o];
                any = true;
            }
        if (any) {
            std::vector<float> d;
            std::vector<int32_t> src;
            chamfer([&delta](size_t o) { return std::isfinite(delta[o]); }, false, d, &src);
            // 3.0.27-beta.33 (TestHD 18.12 from above over gef_fild13's ring: a crease up the bisector of the corner
            // where Geffen's south band meets gef_fild09's lake; the census: up to 109 on that ring): the change
            // carried in smooth - from the nearest such corner alone it jumped where two of different changes lie as
            // near; relaxed (Gauss-Seidel, kFarSmooth sweeps each way) between them, theirs kept where they lie
            std::vector<float> carried(n, 0.0f);
            std::vector<uint8_t> joined(n, 0);  // 1 such a corner (kept), 2 carried into
            std::vector<size_t> zone;
            for (size_t o = 0; o < n; ++o) {
                if (!count[o] || src[o] < 0 || !(d[o] < float(kFarJoin))) continue;
                carried[o] = delta[size_t(src[o])];
                joined[o] = d[o] > 0.0f ? 2 : 1;
                if (joined[o] == 2) zone.push_back(o);
            }
            slant::Sweeps sweeps(f.w, f.h);
            sweeps.reserve(zone.size());
            for (const size_t o : zone) {
                const int x = int(o % size_t(f.w)), y = int(o / size_t(f.w));
                const auto near = [&](int X, int Y, uint32_t which) {
                    if (X < 0 || Y < 0 || X >= f.w || Y >= f.h) return 0u;
                    return joined[size_t(Y) * size_t(f.w) + size_t(X)] ? which : 0u;
                };
                sweeps.take(x, y, near(x - 1, y, slant::kWest) | near(x + 1, y, slant::kEast) |
                                      near(x, y - 1, slant::kNorth) | near(x, y + 1, slant::kSouth));
            }
            sweeps.toMeans(carried, kFarSmooth);
            for (size_t o = 0; o < n; ++o)  // from here on how far each goes down
                carried[o] = joined[o] ? carried[o] * (1.0f - smooth(d[o] / float(kFarJoin))) : 0.0f;
            const auto quads = [&ours](int x, int y) {
                constexpr int kChunk = outskirts::kChunkCells;
                const auto first = [](int v) { return (v >= 0 ? v / kChunk : -((kChunk - 1 - v) / kChunk)) * kChunk; };
                const int q = outskirts::quadStepOf(ours.width, ours.height, outskirts::kRing, first(x), first(y));
                return q ? q : outskirts::kQuadMost;
            };
            endWaters(f, count, carried, ring, landWater, quads);
            f.moved.assign(n, 0.0f);
            for (size_t o = 0; o < n; ++o) {
                if (!joined[o]) continue;
                const float was = f.height[o];
                float now = was + carried[o];
                if (std::isfinite(f.water[o])) now = std::max(now, std::min(was, f.water[o] + 1.0f));  // up is -y
                f.height[o] = now, f.moved[o] = now - was;
            }
        }
    }
    return f;
}

size_t softenBorders(const gnd::Ground& ours, std::vector<Border>& maps, const parallel::For& run) {
    const auto mean = [](const gnd::Cell& c) { return (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f; };
    const auto inside = [](const gnd::Ground& g, int x, int y) {
        return x >= 0 && y >= 0 && x < g.width && y < g.height &&
               g.cells.size() >= size_t(g.width) * size_t(g.height);
    };
    // each one's cells' heights before any is eased (NaN: no top) - the two sides of a seam meet at their middle
    std::vector<std::vector<float>> before(maps.size());
    for (size_t k = 0; k < maps.size(); ++k) {
        const gnd::Ground* g = maps[k].g;
        if (!g) continue;
        before[k].resize(g->cells.size());
        for (size_t i = 0; i < g->cells.size(); ++i)
            before[k][i] = g->cells[i].top >= 0 ? mean(g->cells[i]) : std::nanf("");
    }
    std::vector<size_t> made(maps.size(), 0);  // each map's
    parallel::all(run, maps.size(), [&](size_t k) {
        Border& m = maps[k];
        if (!m.g || m.walk.size() < size_t(m.g->width) * size_t(m.g->height)) return;
        const int w = m.g->width, h = m.g->height;
        const auto acrossAt = [&](int x, int y) {
            const int gx = m.x0 + x, gy = m.y0 + y;
            if (inside(ours, gx, gy)) {
                const gnd::Cell& c = ours.cells[size_t(gy) * size_t(ours.width) + size_t(gx)];
                return c.top >= 0 ? mean(c) - m.lift : std::nanf("");
            }
            for (size_t j = 0; j < maps.size(); ++j) {
                const Border& o = maps[j];
                if (j == k || !o.g || !inside(*o.g, gx - o.x0, gy - o.y0)) continue;
                const float theirs = before[j][size_t(gy - o.y0) * size_t(o.g->width) + size_t(gx - o.x0)];
                if (!std::isfinite(theirs)) return std::nanf("");
                const int ex = std::clamp(x, 0, w - 1), ey = std::clamp(y, 0, h - 1);
                const float mine = before[k][size_t(ey) * size_t(w) + size_t(ex)];
                const float meet = std::isfinite(mine) ? ((theirs + o.lift) + (mine + m.lift)) * 0.5f : theirs + o.lift;
                return meet - m.lift;
            }
            return std::nanf("");
        };
        // 3.0.27-beta.48: no lower than over its waves' crests (ringwater::wetCells' rule, the game's)
        made[k] = softenBorder(*m.g, m.walk, m.water, m.waterLevel - m.waves, acrossAt, &m.moved);
    });
    return std::accumulate(made.begin(), made.end(), size_t(0));
}

namespace {

// 3.0.25-beta.43: whether a cell's top is of the makers' filler's pictures (BLACK.BMP, BACKSIDE.BMP), wet or dry
bool fillerTop(const gnd::Ground& g, size_t at) {
    const int32_t top = at < g.cells.size() ? g.cells[at].top : -1;
    if (top < 0 || size_t(top) >= g.surfaces.size()) return false;
    const int t = g.surfaces[size_t(top)].texture;
    return t >= 0 && size_t(t) < g.textures.size() && outskirts::fillerTexture(g.textures[size_t(t)]);
}

}  // namespace

size_t lightMouths(Merged& m, const std::vector<float>& surface) {
    gnd::Ground& g = m.g;
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || g.cells.size() < n || m.pit.size() < n || m.owner.size() < n || m.theirs.size() < n) return 0;
    const auto lit = [&](size_t i) {
        const int x = int(i % size_t(w)), y = int(i / size_t(w)), top = g.cells[i].top;
        return top >= 0 && size_t(top) < g.surfaces.size() && !fillerTop(g, i) && !outskirts::blackCell(g, x, y);
    };
    const auto mouth = [&](size_t i) {
        return m.theirs[i] && m.pit[i] && fillerTop(g, i) &&
               !(i * 4 < surface.size() && std::isfinite(surface[i * 4]));
    };
    // from a cell on to one beside it: the chasms' and all between, but never from a map's ground into its own chasm
    const auto on = [&](size_t from, size_t to) {
        if (!m.theirs[to] || g.cells[to].top < 0) return false;
        return !mouth(to) || !m.theirs[from] || mouth(from) || m.owner[from] < 0 || m.owner[from] != m.owner[to];
    };
    struct Reached {
        float off;
        int32_t from;  // our ground's cell the nearest
    };
    using Way = std::tuple<float, int32_t, int32_t>;  // how far, the cell, that one
    std::priority_queue<Way, std::vector<Way>, std::greater<Way>> open;
    std::unordered_map<int32_t, Reached> reached;
    const auto inOurs = [&](int x, int y) {
        return x >= m.ox && y >= m.oy && x < m.ox + m.ourWidth && y < m.oy + m.ourHeight;
    };
    const auto reach = [&](int32_t by, int x, int y, float off, int32_t from) {
        if (x < 0 || y < 0 || x >= w || y >= h || inOurs(x, y) || !(off < float(kMouthReach))) return;
        const int32_t to = int32_t(y * w + x);
        const auto known = reached.find(to);
        if ((known != reached.end() && !(off < known->second.off)) || !on(size_t(by), size_t(to))) return;
        reached[to] = {off, from};
        open.push({off, to, from});
    };
    for (int y = std::max(m.oy, 0); y < std::min(m.oy + m.ourHeight, h); ++y)
        for (int x = std::max(m.ox, 0); x < std::min(m.ox + m.ourWidth, w); ++x) {
            const bool edge = x == m.ox || y == m.oy || x == m.ox + m.ourWidth - 1 || y == m.oy + m.ourHeight - 1;
            const int32_t at = int32_t(y * w + x);
            if (!edge || m.owner[size_t(at)] != -1 || !lit(size_t(at))) continue;
            reach(at, x - 1, y, 0.0f, at), reach(at, x + 1, y, 0.0f, at);
            reach(at, x, y - 1, 0.0f, at), reach(at, x, y + 1, 0.0f, at);
        }
    while (!open.empty()) {
        const auto [off, cell, from] = open.top();
        open.pop();
        if (off > reached[cell].off) continue;
        const int x = cell % w, y = cell / w;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (dx || dy) reach(cell, x + dx, y + dy, off + (dx && dy ? 1.41421356f : 1.0f), from);
    }
    std::vector<std::pair<int32_t, int32_t>> mouths;  // in the cells' order: the same surfaces made each time
    for (const auto& [cell, at] : reached)
        if (mouth(size_t(cell))) mouths.push_back({cell, at.from});
    std::sort(mouths.begin(), mouths.end());
    if (!mouths.empty()) m.mouth.assign(n, 0);
    std::map<std::pair<int32_t, int32_t>, int32_t> made;  // our surface, theirs -> the one of both
    for (const auto& [cell, at] : mouths) {
        const int32_t from = g.cells[size_t(at)].top, has = g.cells[size_t(cell)].top;
        const auto it = made.emplace(std::make_pair(from, has), int32_t(g.surfaces.size()));
        if (it.second) {
            gnd::Surface s = g.surfaces[size_t(from)];
            s.lightmap = g.surfaces[size_t(has)].lightmap;
            s.color = 0xFF000000u;
            g.surfaces.push_back(s);
        }
        g.cells[size_t(cell)].top = it.first->second, m.mouth[size_t(cell)] = 1;
    }
    return mouths.size();
}

void recolour(gnd::Ground& g, size_t cell, uint32_t colour, Recoloured& made) {
    int32_t& top = g.cells[cell].top;
    const auto it = made.emplace(std::make_pair(top, colour), int32_t(g.surfaces.size()));
    if (it.second) {
        gnd::Surface s = g.surfaces[size_t(top)];
        s.color = colour;
        g.surfaces.push_back(s);
    }
    top = it.first->second;
}

namespace {

// The healed cells' heights (`state`'s: 0 the real ground, 2 a healed one), a wave a cell at a time from the ground
// beside them. A corner: the real and laid ground's round it; with none, the mean of what the ground beside this
// wave's cells round it has at its own corner nearest to the point - 3.0.27-beta.18 (moc_fild10's east edge in the 3D
// view: spikes along the gully's rims, cracks up to 16 between two healed cells): one cell's alone before, the next
// row's another. One height for every healed cell round a grid point - the next waves' means of it keep it
// 3.0.27-beta.62 (F153): at that ground's corner, the edge's - its middle's before, a crest or a ditch all along the
// edge of a slope. And after the pictures, by all the ground beside them but the pits: a picture comes round a
// blackened one from farther off (odin_tem02's north: the sea's bed by the edge, its picture the bank's 16 cells
// off - at the bank's height too it was a slab over the water)
void layHealed(gnd::Ground& g, const std::vector<int8_t>& state, const outskirts::Options* o) {
    const int w = g.width, h = g.height;
    const size_t n = size_t(w) * size_t(h);
    static const int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    std::vector<uint8_t> lies(n, 0), on(n, 0);  // the ground a wave comes from; the wave's own cells
    std::vector<size_t> left, now, later;
    for (size_t i = 0; i < n; ++i) {
        lies[i] = state[i] == 0 && !(o && outskirts::pitCell(*o, i)) ? 1 : 0;
        if (state[i] == 2) left.push_back(i);
    }
    const auto eachBeside = [&](size_t i, const auto& give) {  // the ground beside a cell
        const int x = int(i % size_t(w)), y = int(i / size_t(w));
        for (const auto& d : kWays) {
            const int sx = x + d[0], sy = y + d[1];
            if (sx < 0 || sy < 0 || sx >= w || sy >= h) continue;
            if (const size_t s = size_t(sy) * size_t(w) + size_t(sx); lies[s]) give(s, sx, sy);
        }
    };
    std::vector<std::array<float, 4>> lids;
    for (bool pits = false; !left.empty(); left.swap(later)) {
        now.clear(), later.clear();
        for (const size_t i : left) {
            bool beside = false;
            eachBeside(i, [&](size_t, int, int) { beside = true; });
            (beside ? now : later).push_back(i);
        }
        if (now.empty()) {  // by a pit alone
            if (pits) break;
            pits = true;
            for (size_t i = 0; i < n; ++i) lies[i] = lies[i] || state[i] == 0 ? 1 : 0;
            continue;
        }
        for (const size_t i : now) on[i] = 1;
        lids.assign(now.size(), {});
        for (size_t e = 0; e < now.size(); ++e) {
            const int x = int(now[e] % size_t(w)), y = int(now[e] / size_t(w));
            for (int k = 0; k < 4; ++k) {
                const int gx = x + (k & 1), gy = y + (k >> 1);
                float sum = 0.0f, waveSum = 0.0f;
                int count = 0, waveCount = 0;
                for (int cy = gy - 1; cy <= gy; ++cy)
                    for (int cx = gx - 1; cx <= gx; ++cx) {
                        if (cx < 0 || cy < 0 || cx >= w || cy >= h) continue;
                        const size_t a = size_t(cy) * size_t(w) + size_t(cx);
                        const float own = g.cells[a].h[(gx - cx) | ((gy - cy) << 1)];
                        if (state[a] == 0 || lies[a]) {
                            sum += own, ++count;
                        } else if (on[a]) {
                            eachBeside(a, [&](size_t s, int sx, int sy) {
                                const int corner = std::clamp(gx - sx, 0, 1) | (std::clamp(gy - sy, 0, 1) << 1);
                                waveSum += g.cells[s].h[corner], ++waveCount;
                            });
                        }
                    }
                // its own cell's at least
                lids[e][size_t(k)] = count ? sum / float(count) : waveSum / float(waveCount);
            }
        }
        for (size_t e = 0; e < now.size(); ++e) {  // the wave's own corners taken from before it alone
            std::copy(lids[e].begin(), lids[e].end(), g.cells[now[e]].h);
            lies[now[e]] = 1, on[now[e]] = 0;
        }
    }
}

// 3.0.27-beta.64 (F157): the lids (`state` 2) in the pictures their makers would have laid there (core/as_laid), each
// in the light it was given. pictured: the cells with a real one; a lid given the makers' black goes on in it
void layPictures(gnd::Ground& g, const std::vector<int8_t>& state, const std::function<bool(size_t)>& pictured) {
    const size_t w = size_t(g.width);
    std::vector<size_t> lids;
    std::vector<aslaid::Ask> asks;
    for (size_t i = 0; i < state.size(); ++i) {
        if (state[i] != 2 || !pictured(i)) continue;
        aslaid::Ask a;
        a.x = int(i % w), a.y = int(i / w);
        std::copy_n(g.cells[i].h, 4, a.h);
        lids.push_back(i), asks.push_back(a);
    }
    if (lids.empty()) return;
    const aslaid::Work work(g, 0, 0, g.width, g.height,
                            [&](size_t cell) { return state[cell] == 0 && pictured(cell); });
    const std::vector<int32_t> laid = work.over(asks);
    for (size_t k = 0; k < lids.size(); ++k) {
        if (laid[k] < 0) continue;  // nothing of theirs says: the one beside it
        gnd::Surface s = g.surfaces[size_t(g.cells[lids[k]].top)];
        const gnd::Surface& t = g.surfaces[size_t(laid[k])];
        if (s.texture == t.texture && std::equal(t.u, t.u + 4, s.u) && std::equal(t.v, t.v + 4, s.v)) continue;
        s.texture = t.texture;
        std::copy_n(t.u, 4, s.u), std::copy_n(t.v, 4, s.v);
        g.cells[lids[k]].top = int32_t(g.surfaces.size()), g.surfaces.push_back(s);
    }
}

// the cells `waiting` takes given the real ground's surface beside them, a wave a cell at a time (healFiller's note)
size_t healCells(gnd::Ground& g, const std::vector<uint8_t>& waiting, std::vector<uint8_t>* healed,
                 const outskirts::Options* o = nullptr) {
    const int w = g.width, h = g.height;
    const size_t n = size_t(w) * size_t(h);
    // a cell's state: -1 no top, 0 the real ground, 1 a filler's waiting, 2 healed
    std::vector<int8_t> state(n, -1);
    for (size_t i = 0; i < n; ++i) state[i] = waiting[i] ? 1 : g.cells[i].top >= 0 ? 0 : -1;
    static const int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    // a real picture's surface to take: not the wet filler's, nor one blackened by its colour
    const auto pictured = [&](size_t s) {
        return !fillerTop(g, s) && !outskirts::blackCell(g, int(s % size_t(w)), int(s / size_t(w)));
    };
    // 3.0.27-beta.47 (cmd_fild08's south, the black rim above its filler healed too: the dry band's cells beside the
    // filler under the water took the black one, a cell farther each row): the cells such a picture comes to within the
    // reach, a step a cell - they wait for it
    std::vector<uint8_t> comes(n, 0);
    std::vector<size_t> open, next;
    const auto spread = [&](size_t s, std::vector<size_t>& to) {
        const int x = int(s % size_t(w)), y = int(s / size_t(w));
        for (const auto& d : kWays) {
            const int nx = x + d[0], ny = y + d[1];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            const size_t i = size_t(ny) * size_t(w) + size_t(nx);
            if (state[i] == 1 && !comes[i]) comes[i] = 1, to.push_back(i);
        }
    };
    for (size_t i = 0; i < n; ++i)
        if (state[i] == 0 && pictured(i)) spread(i, open);
    for (int step = 1; step < kHealReach && !open.empty(); ++step) {
        next.clear();
        for (const size_t s : open) spread(s, next);
        open.swap(next);
    }
    size_t made = 0;
    struct Heal {
        size_t cell, from;
    };
    std::vector<Heal> wave;
    for (int step = 0; step < kHealReach; ++step) {
        wave.clear();
        for (size_t i = 0; i < n; ++i) {
            if (state[i] != 1) continue;
            const int x = int(i % size_t(w)), y = int(i / size_t(w));
            // 3.0.25-beta.43: a real picture's surface first - the wet filler's (BLACK.BMP under the water, the real
            // ground's by the rule) only with none beside it; 3.0.27-beta.47: only with none coming, nor one blackened
            // by its colour before
            size_t from = n, anyFrom = n;
            for (const auto& d : kWays) {
                const int sx = x + d[0], sy = y + d[1];
                if (sx < 0 || sy < 0 || sx >= w || sy >= h) continue;
                const size_t s = size_t(sy) * size_t(w) + size_t(sx);
                if (state[s] == 0 || state[s] == 2) {
                    if (anyFrom == n) anyFrom = s;
                    if (pictured(s)) {
                        from = s;
                        break;
                    }
                }
            }
            if (from == n && !comes[i]) from = anyFrom;
            if (from != n) wave.push_back(Heal{i, from});
        }
        if (wave.empty()) break;
        for (const Heal& e : wave) {
            gnd::Cell& c = g.cells[e.cell];
            c.top = g.cells[e.from].top;
            // 3.0.24-beta.88 (R-B5URTU's left: a dark fin in payon's river): no walls of its own - the filler's stood
            // from its new height to its neighbour's
            c.front = c.right = -1;
            state[e.cell] = 2;
            if (healed) (*healed)[e.cell] = 1;
            ++made;
        }
    }
    layHealed(g, state, o);
    if (o) layPictures(g, state, pictured);
    return made;
}

// 3.0.27-beta.43: the thin frame round the map of the cells `of` takes - from its edge in, past those of `before`
// (kOpenFrame at the most), a run of `most` of them at the most with ground behind it - and those in a corner the
// runs of its two sides begin within twice that of. g's cells, 1 the frame's (none: empty)
std::vector<uint8_t> thinFrameOf(const gnd::Ground& g, const std::vector<uint8_t>& of,
                                 const std::vector<uint8_t>& before, int most = kOpenFrame) {
    const int w = g.width, h = g.height;
    std::vector<uint8_t> frame(of.size(), 0);
    int runs[4][2];  // each side's first and last place with such a run: south, north, west, east
    bool any = false;
    for (int side = 0; side < 4; ++side) {
        const bool alongX = side < 2;
        const int len = alongX ? w : h, deep = alongX ? h : w;
        const auto cellAt = [&](int place, int in) {
            const int d = side & 1 ? deep - 1 - in : in;
            return alongX ? size_t(d) * size_t(w) + size_t(place) : size_t(place) * size_t(w) + size_t(d);
        };
        runs[side][0] = len, runs[side][1] = -1;
        for (int t = 0; t < len; ++t) {
            int from = 0;
            while (from < std::min(kOpenFrame, deep) && before[cellAt(t, from)]) ++from;
            int to = from;
            while (to < deep && to - from <= most && of[cellAt(t, to)]) ++to;
            if (to == from || to - from > most || to >= deep || g.cells[cellAt(t, to)].top < 0) continue;
            for (int d = from; d < to; ++d) frame[cellAt(t, d)] = 1;
            runs[side][0] = std::min(runs[side][0], t), runs[side][1] = t;
            any = true;
        }
    }
    if (!any) return {};
    for (int north = 0; north < 2; ++north)
        for (int east = 0; east < 2; ++east) {
            if (runs[north][1] < 0 || runs[2 + east][1] < 0) continue;
            const int across = east ? w - 1 - runs[north][1] : runs[north][0];
            const int up = north ? h - 1 - runs[2 + east][1] : runs[2 + east][0];
            if (std::max(across, up) > 2 * most) continue;
            for (int y = 0; y < up; ++y)
                for (int x = 0; x < across; ++x) {
                    const size_t i = size_t(north ? h - 1 - y : y) * size_t(w) + size_t(east ? w - 1 - x : x);
                    if (of[i]) frame[i] = 1;
                }
        }
    return frame;
}

bool seaByEdge(const gnd::Ground& g, float level, const std::vector<uint8_t>& without);  // seaMap's, below

// 3.0.27-beta.61: the cells of `dim` (outskirts::kDimmed's; taken from it) lit as the ground beside them that neither
// it nor `waiting` takes, from cell to cell - their own picture and heights, no channel darker. How many
size_t lightDimmed(gnd::Ground& g, std::vector<uint8_t>& dim, const std::vector<uint8_t>& waiting,
                   std::vector<uint8_t>* healed) {
    const int w = g.width, h = g.height;
    std::vector<size_t> open, next;
    for (size_t i = 0; i < dim.size(); ++i)
        if (dim[i]) open.push_back(i);
    Recoloured made;
    std::vector<std::pair<size_t, uint32_t>> lit;
    size_t count = 0;
    do {  // a wave a cell at a time
        next.clear(), lit.clear();
        for (const size_t i : open) {
            const int x = int(i % size_t(w)), y = int(i / size_t(w));
            uint32_t by = 0;
            for (const auto& d : {std::pair<int, int>{-1, 0}, {1, 0}, {0, -1}, {0, 1}}) {
                const int nx = x + d.first, ny = y + d.second;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h || by) continue;
                const size_t s = size_t(ny) * size_t(w) + size_t(nx);
                if (g.cells[s].top < 0 || dim[s] || waiting[s] || fillerTop(g, s)) continue;
                by = g.surfaces[size_t(g.cells[s].top)].color | 0xFF000000u;
            }
            if (by) lit.push_back({i, by});
            else next.push_back(i);
        }
        for (const auto& [i, by] : lit) {
            gnd::Cell& c = g.cells[i];
            const uint32_t own = g.surfaces[size_t(c.top)].color;
            uint32_t colour = own & 0xFF000000u;
            for (int s = 0; s < 24; s += 8) colour |= std::max((own >> s) & 255u, (by >> s) & 255u) << s;
            recolour(g, i, colour, made);
            c.front = c.right = -1, dim[i] = 0;
            if (healed) (*healed)[i] = 1;
            ++count;
        }
        open.swap(next);
    } while (!lit.empty());
    return count;
}

// 3.0.27-beta.59 (F132; hu_fild06 in the 3D view, its own and from hugel and the three fields by it: a dead straight
// yellow bar in the sea along its whole east edge, 190 cells long and 3 over the water, along the sea's half of its
// north too, a light band along its south): the makers' frame stands there at the editor's 0, a hand over the water,
// and they drew the sea's bed up to it, a straight ramp four or five cells wide - the frame laid down to the ground
// beside it, that ramp's top stood out of the sea as it had. The ramp waits with the frame for the bed at its foot.
// By the lines in from the edge: the frame's level cells, dry, kRampOver over the water at the most; from their
// height on cells going down kRampStep at the least each, kRampMost of them at the most, to a bed kRampFoot under the
// water at the least, and kRampPast cells more under it. kRampRun such lines side by side (a rock by the edge, a
// shore's end: a few), on a sea's map. Of the 731 maps this one alone: 1474 cells, none walked on, no model on one.
// On another (Umbala's corner lake) the land goes on past the frame: only the frame waits, at the ground's edge
// (layHealed; laid down to the bed beside it, it was a ditch a cell wide and 42 long between the shore and the land)
constexpr float kRampOver = 5.0f, kRampStep = 1.0f, kRampFoot = 5.0f, kRampLevel = 0.5f;
constexpr int kRampMost = 6, kRampPast = 4, kRampRun = 8;
void takeRamps(const gnd::Ground& g, const outskirts::Options& o, std::vector<uint8_t>& waiting) {
    if (!o.water) return;
    const int w = g.width, h = g.height;
    struct Line {
        int in = 0, past = 0;  // the ramp's first cell and the one past its last (0: no ramp)
    };
    std::vector<uint8_t> taken = waiting;
    size_t ramps = 0;  // their cells
    for (int side = 0; side < 4; ++side) {  // south, north, west, east
        const bool alongX = side < 2, far = (side & 1) != 0;
        const int len = alongX ? w : h, deep = alongX ? h : w;
        const auto cellAt = [&](int line, int in) {
            const int d = far ? deep - 1 - in : in;
            return alongX ? size_t(d) * size_t(w) + size_t(line) : size_t(line) * size_t(w) + size_t(d);
        };
        // the height of a cell's side towards the edge, or of the one away from it; up is -y
        const auto sideOf = [&](size_t i, bool inner) {
            const float* c = g.cells[i].h;
            const bool high = far != inner;  // the side of its greater x or y
            if (alongX) return high ? 0.5f * (c[2] + c[3]) : 0.5f * (c[0] + c[1]);
            return high ? 0.5f * (c[1] + c[3]) : 0.5f * (c[0] + c[2]);
        };
        const auto lineOf = [&](int line) {
            Line l;
            float at = 0.0f;  // the height come to
            for (; l.in < kWetFrame && l.in < deep; ++l.in) {
                const size_t i = cellAt(line, l.in);
                const float outer = sideOf(i, false), inner = sideOf(i, true);
                if (!waiting[i] || g.cells[i].top < 0 || std::fabs(outer - inner) > kRampLevel ||
                    (l.in > 0 && std::fabs(outer - at) > kRampLevel))
                    break;
                at = inner;
            }
            if (l.in == 0 || at >= o.waterLevel || at < o.waterLevel - kRampOver) return l;
            int past = l.in;
            for (; past < deep && past - l.in <= kRampMost; ++past) {
                const size_t i = cellAt(line, past);
                const float outer = sideOf(i, false), inner = sideOf(i, true);
                if (g.cells[i].top < 0 || std::fabs(outer - at) > kRampLevel || inner < outer + kRampStep) break;
                at = inner;
            }
            bool foot = past > l.in && past - l.in <= kRampMost && past + kRampPast <= deep &&
                        at >= o.waterLevel + kRampFoot;
            for (int k = past; k < past + kRampPast && foot; ++k) {
                const gnd::Cell& c = g.cells[cellAt(line, k)];
                foot = c.top >= 0 && std::min({c.h[0], c.h[1], c.h[2], c.h[3]}) > o.waterLevel;
            }
            if (foot) l.past = past;
            return l;
        };
        std::vector<Line> lines;
        for (int line = 0; line < len; ++line) lines.push_back(lineOf(line));
        for (size_t from = 0, to = 0; from < lines.size(); from = to + 1) {
            for (to = from; to < lines.size() && lines[to].past > 0;) ++to;
            if (to < from + size_t(kRampRun)) continue;
            for (size_t k = from; k < to; ++k)
                for (int in = lines[k].in; in < lines[k].past; ++in) taken[cellAt(int(k), in)] = 1, ++ramps;
        }
    }
    if (ramps == 0) return;
    for (int y = 1; y + 1 < h; ++y)  // where two sides' ramps meet: the cell left between them
        for (int x = 1; x + 1 < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (g.cells[i].top >= 0 && taken[i - 1] && taken[i + 1] && taken[i - size_t(w)] && taken[i + size_t(w)])
                taken[i] = 1;
        }
    if (seaByEdge(g, o.waterLevel, taken)) waiting.swap(taken);
}

}  // namespace

size_t healFiller(gnd::Ground& g, const outskirts::Options& o, std::vector<uint8_t>* healed,
                  const std::vector<uint8_t>* frame) {
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (healed) healed->assign(n, 0);
    if (!n || g.cells.size() < n) return 0;
    std::vector<uint8_t> waiting(n, 0);
    size_t off = 0;  // 3.0.27-beta.49: the map's outside - its black paint off, its own picture and heights
    const auto outside = [&](size_t i) { return o.outside && i < o.outside->size() ? (*o.outside)[i] : -1; };
    for (size_t i = 0; i < n; ++i) {
        gnd::Cell& c = g.cells[i];
        if (outside(i) < 0 || size_t(outside(i)) >= g.surfaces.size() || c.top < 0) continue;
        c.top = outside(i), c.front = c.right = -1;  // the steps beside them closed with the lids' (closeSteps)
        if (healed) (*healed)[i] = 1;
        ++off;
    }
    if (o.pits) off += outskirts::openWays(g, *o.pits, healed);  // 3.0.27-beta.50: a chasm's way out shut
    // 3.0.24-beta.85 (R-B5URTU): and the edge's cells blackened by their surface's colour; 3.0.27-beta.44 the makers'
    // dark line along an edge, not black, too (gef_fild10's #323232)
    // 3.0.27-beta.47: and the black rim along the filler, past the edge's few cells
    const std::vector<uint8_t> border = outskirts::makersBorderOf(g), rim = outskirts::blackRimOf(g, o, frame);
    bool any = false;
    std::vector<uint8_t> dim(n, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (outskirts::pitCell(o, i) || outside(i) >= 0) continue;
            // 3.0.27-beta.17: and the frame's given (openFrameOf's: no ground at all; .43 wetFrameOf's)
            const bool framed = (frame && i < frame->size() && (*frame)[i]) || (!rim.empty() && rim[i]);
            waiting[i] = framed || outskirts::fillerCell(g, o, x, y) || border[i] == 1;
            dim[i] = !waiting[i] && border[i];
            any = any || waiting[i];
        }
    off += lightDimmed(g, dim, waiting, healed);
    if (!any) return off;
    takeRamps(g, o, waiting);
    return off + healCells(g, waiting, healed, &o);
}

std::vector<uint8_t> leftFiller(const gnd::Ground& healed, const outskirts::Options& o) {
    const size_t n = healed.width > 0 && healed.height > 0 ? size_t(healed.width) * size_t(healed.height) : 0;
    if (!n || healed.cells.size() < n) return {};
    std::vector<uint8_t> left(n, 0);
    bool any = false;
    for (size_t i = 0; i < n; ++i)
        if (outskirts::fillerCell(healed, o, int(i % size_t(healed.width)), int(i / size_t(healed.width))))
            left[i] = 1, any = true;
    if (!any) left.clear();
    return left;
}

std::vector<uint8_t> openFrameOf(const gnd::Ground& g) {
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || g.cells.size() < n || hungGround(g)) return {};
    std::vector<uint8_t> frame(n, 0);
    std::vector<size_t> todo;
    const auto take = [&](int x, int y) {  // a cell with no ground within the margin, joined to the edge
        const size_t i = size_t(y) * size_t(w) + size_t(x);
        if (frame[i] || g.cells[i].top >= 0 || std::min({x, y, w - 1 - x, h - 1 - y}) >= kOpenFrame) return;
        frame[i] = 1;
        todo.push_back(i);
    };
    for (int x = 0; x < w; ++x) take(x, 0), take(x, h - 1);
    for (int y = 0; y < h; ++y) take(0, y), take(w - 1, y);
    while (!todo.empty()) {
        const size_t i = todo.back();
        todo.pop_back();
        const int x = int(i % size_t(w)), y = int(i / size_t(w));
        if (x > 0) take(x - 1, y);
        if (x + 1 < w) take(x + 1, y);
        if (y > 0) take(x, y - 1);
        if (y + 1 < h) take(x, y + 1);
    }
    return frame;
}

std::vector<uint8_t> wetFrameOf(const gnd::Ground& g, const outskirts::Options& o) {
    const size_t n = g.width > 0 && g.height > 0 ? size_t(g.width) * size_t(g.height) : 0;
    if (!n || g.cells.size() < n || !o.water) return {};
    std::vector<uint8_t> wet(n, 0), open(n, 0);
    bool any = false;
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            const size_t i = size_t(y) * size_t(g.width) + size_t(x);
            open[i] = g.cells[i].top < 0 ? 1 : 0;
            wet[i] = fillerTop(g, i) && !outskirts::fillerCell(g, o, x, y) && !outskirts::pitCell(o, i) ? 1 : 0;
            any = any || wet[i];
        }
    return any ? thinFrameOf(g, wet, open, kWetFrame) : std::vector<uint8_t>{};
}

size_t healOurBand(gnd::Ground& file, gnd::Ground& ours, const outskirts::Options& o, std::vector<uint8_t>& healed,
                   std::vector<uint8_t>& leftOut) {
    // 3.0.25-beta.43 (payon's south river: a thin bright line at the band's inner edge through our one sea - the lid
    // 0.3 over our bed beside it, no wall between, the void under it seen through the slit): at the real ground's
    // height itself - in the 3D view nothing is drawn under it (our faces left out, the game's dropped: dropBand)
    // 3.0.27-beta.17: and the makers' open margin round it (openFrameOf) - nothing of the game's there to drop
    // 3.0.27-beta.43: and their frame under the water (wetFrameOf)
    std::vector<uint8_t> frame = wetFrameOf(ours, o);
    const std::vector<uint8_t> open = openFrameOf(ours);
    if (frame.empty()) frame = open;
    else
        for (size_t i = 0; i < open.size(); ++i) frame[i] |= open[i];
    const size_t made = healFiller(ours, o, &healed, frame.empty() ? nullptr : &frame);
    if (!made) return 0;
    std::vector<int32_t> originalOf;
    const std::vector<uint8_t> split = splitFloor(file, healed, originalOf);
    if (split.empty()) return made;
    if (leftOut.size() < split.size()) leftOut.resize(split.size(), 0);
    for (size_t t = 0; t < split.size(); ++t) leftOut[t] |= split[t];
    ours.textures = file.textures;  // the copies' names too: the merged grid's textures in the pictures' order
    return made;
}

float pastMaps(const std::vector<Box>& maps, int x, int y) {
    int least = INT32_MAX;  // the way out of the lands' maps, west, east, south or north
    for (const auto& d : {std::pair<int, int>{-1, 0}, {1, 0}, {0, -1}, {0, 1}}) {
        int cx = x, cy = y;
        for (bool on = true; on;) {
            on = false;
            for (const Box& b : maps) {
                const Merged::Rect& r = b.r;
                if (b.sea || cx < r.x0 || cx > r.x1 || cy < r.y0 || cy > r.y1) continue;
                const int ex = d.first < 0 ? r.x0 : d.first > 0 ? r.x1 : cx;
                const int ey = d.second < 0 ? r.y0 : d.second > 0 ? r.y1 : cy;
                if (ex != cx || ey != cy) cx = ex, cy = ey, on = true;
            }
        }
        least = std::min(least, std::abs(cx - x) + std::abs(cy - y));
        if (!least) return 1.0f;  // on none
    }
    const float t = std::clamp(float(least - kSeaEdge) / float(kSeaEdge), 0.0f, 1.0f);
    return 1.0f - t * t * (3.0f - 2.0f * t);
}

float seaOfBoth(float painted, float hole) { return 1.0f - (1.0f - painted) * (1.0f - hole); }

void hideCorners(std::vector<Box>& maps, const std::function<bool(int x, int y)>& wet) {
    constexpr int kFar = int(kLandKeep);
    const auto within = [](const Box& b, int x, int y) {
        return x >= b.r.x0 && x < b.r.x1 && y >= b.r.y0 && y < b.r.y1;
    };
    const auto onAny = [&](int x, int y, const Box* but) {
        return std::any_of(maps.begin(), maps.end(), [&](const Box& o) { return &o != but && within(o, x, y); });
    };
    for (Box& b : maps) {
        b.hidden = 0;
        if (b.sea) continue;
        const int across = std::min(kFar, b.r.x1 - b.r.x0 - 1), up = std::min(kFar, b.r.y1 - b.r.y0 - 1);
        for (int k = 0; k < 4; ++k) {
            const int ex = k & 1 ? 1 : -1, ny = k >> 1 ? 1 : -1;  // outwards by its corner
            const int x = ex > 0 ? b.r.x1 - 1 : b.r.x0, y = ny > 0 ? b.r.y1 - 1 : b.r.y0;  // its corner cell
            bool hidden = true;
            for (int i = 0; i <= across && hidden; ++i) hidden = onAny(x - ex * i, y + ny, &b);
            for (int i = 0; i <= up && hidden; ++i) hidden = onAny(x + ex, y - ny * i, &b);
            // the gap past it: whatever of the maps' shows round it within kLandKeep cells
            for (int j = -kFar; j <= kFar && hidden; ++j)
                for (int i = -kFar; i <= kFar && hidden; ++i) {
                    const int cx = x + i, cy = y + j;
                    if (!onAny(cx, cy, nullptr)) continue;
                    const bool shows = !onAny(cx - 1, cy, nullptr) || !onAny(cx + 1, cy, nullptr) ||
                                       !onAny(cx, cy - 1, nullptr) || !onAny(cx, cy + 1, nullptr);
                    if (shows) hidden = wet(cx, cy);
                }
            if (hidden) b.hidden = uint8_t(b.hidden | 1u << k);
        }
    }
}

float holeSea(const std::vector<Box>& maps, int x, int y) {
    float sea = 1e9f, land = 1e9f;
    const float px = float(x) + 0.5f, py = float(y) + 0.5f;
    for (const Box& b : maps) {
        const float dx = std::max({float(b.r.x0) - px, 0.0f, px - float(b.r.x1)});
        const float dy = std::max({float(b.r.y0) - py, 0.0f, py - float(b.r.y1)});
        if (b.hidden) {  // 3.0.27-beta.58: by a corner of it no one sees
            const bool west = px < float(b.r.x0) + kLandKeep, east = px > float(b.r.x1) - kLandKeep;
            const bool south = py < float(b.r.y0) + kLandKeep, north = py > float(b.r.y1) - kLandKeep;
            const auto by = [&](int k, bool x, bool y) { return x && y && (b.hidden >> k & 1u); };
            if (by(0, west, south) || by(1, east, south) || by(2, west, north) || by(3, east, north)) continue;
        }
        float& nearest = b.sea ? sea : land;
        nearest = std::min(nearest, std::sqrt(dx * dx + dy * dy));
    }
    if (sea >= 1e8f) return 0.0f;
    const auto ease = [](float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    return ease((land - sea) / kHoleEase) * ease((land - (kLandKeep - kHoleEase)) / kHoleEase);
}

float holeSeaLevel(const std::vector<Box>& maps, const std::vector<float>& levels, int x, int y, float painted,
                   float alone) {
    if (holeSea(maps, x, y) < 0.5f && !(painted > 0.0f && painted * pastMaps(maps, x, y) >= 0.5f))
        return std::numeric_limits<float>::quiet_NaN();
    float level = alone;
    float nearest = 1e9f;
    const float px = float(x) + 0.5f, py = float(y) + 0.5f;
    for (size_t k = 0; k < maps.size() && k < levels.size(); ++k) {
        const Merged::Rect& r = maps[k].r;
        const float dx = std::max({float(r.x0) - px, 0.0f, px - float(r.x1)});
        const float dy = std::max({float(r.y0) - py, 0.0f, py - float(r.y1)});
        const float off = std::sqrt(dx * dx + dy * dy);
        if (maps[k].sea && off < nearest) nearest = off, level = levels[k];
    }
    return level;
}

float seaMeetLift(const gnd::Ground& ours, const Piece& next, const std::function<float(int x, int y)>& seaAt,
                  size_t* meets) {
    if (meets) *meets = 0;
    const float none = std::numeric_limits<float>::quiet_NaN();
    if (!next.g || !next.water || !seaAt) return none;
    const gnd::Ground& g = *next.g;
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return none;
    int fx = 0, fy = 0;
    firstCell(ours, next, fx, fy);
    std::vector<float> met;
    const auto side = [&](int x, int y, int px, int py) {  // a cell of its outer row, the one past it
        const gnd::Cell& c = g.cells[size_t(y) * size_t(w) + size_t(x)];
        if (c.top < 0 || !(std::max({c.h[0], c.h[1], c.h[2], c.h[3]}) > next.waterLevel)) return;  // up is -y
        const float level = seaAt(fx + px, fy + py);
        if (std::isfinite(level)) met.push_back(level);
    };
    for (int x = 0; x < w; ++x) side(x, 0, x, -1), side(x, h - 1, x, h);
    for (int y = 0; y < h; ++y) side(0, y, -1, y), side(w - 1, y, w, y);
    if (meets) *meets = met.size();
    if (met.size() < kWaterMeets || float(met.size()) < kSeaSides * float(2 * (w + h))) return none;
    std::nth_element(met.begin(), met.begin() + std::ptrdiff_t(met.size() / 2), met.end());
    return met[met.size() / 2] - next.waterLevel;
}

bool seamGoesOn(float x, float z, float axisX, float axisZ, float length, float width,
                const std::vector<std::pair<float, float>>& ours) {
    if (!(length >= 1.5f * width) || length <= 0.0f || ours.empty()) return false;  // no long way: a copy
    const float axis = std::sqrt(axisX * axisX + axisZ * axisZ);
    if (axis <= 0.0f) return false;
    float best = 1e30f, bx = 0.0f, bz = 0.0f;
    for (const auto& p : ours) {
        const float d = std::hypot(x - p.first, z - p.second);
        if (d < best) best = d, bx = x - p.first, bz = z - p.second;
    }
    if (best > 1.5f * length + 1.0f) return false;  // too far on to be its next span
    // 3.0.27-beta.21: over that one still - less than half its length off (a field's copy on its twin, the town placed
    // onto the copy): the same piece, a copy
    if (best < kSpanLeast * length) return false;
    const float along = std::fabs(bx * axisX + bz * axisZ) / axis;
    return along >= 0.9f * best;  // within some 25 degrees of its long way: end to end
}

bool spanInsideOurs(float x, float z, float length, float ourHalfX, float ourHalfZ) {
    if (!(length > 0.0f)) return false;
    const float depth = std::min(std::min(x + ourHalfX, ourHalfX - x), std::min(z + ourHalfZ, ourHalfZ - z));
    return depth > kSpanInside * length;
}

bool seamCopy(const std::string& ourMap, const std::string& theirMap, const std::string& file) {
    if (fieldMap(ourMap) && fieldMap(theirMap)) return false;
    static const char* const kCommon[] = {
        "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9",  // 나무잡초꽃: trees, weeds, flowers
        "\xBF\xDC\xBA\xCE\xBC\xD2\xC7\xB0",            // 외부소품: outdoor props
        "\xB3\xBB\xBA\xCE\xBC\xD2\xC7\xB0"};           // 내부소품: indoor props
    const std::string folder = file.substr(0, file.find('\\'));
    for (const char* c : kCommon)
        if (folder == c) return false;
    static const char* const kNature[] = {"\xB3\xAA\xB9\xAB",   // 나무: a tree (소나무 a pine)
                                          "\xBE\xCF\xC3\xCA"};  // 암초: a reef
    std::string stem = file.substr(0, file.rfind('.'));
    while (!stem.empty() && stem.back() >= '0' && stem.back() <= '9') stem.pop_back();
    for (const std::string c : kNature)
        if (stem.size() >= c.size() && stem.compare(stem.size() - c.size(), c.size(), c) == 0) return false;
    return true;
}

bool copyOfOurs(float x, float z, const std::vector<std::pair<float, float>>& ours,
                const std::vector<std::pair<float, float>>& painted) {
    return nearAny(ours, x, z, kCopyPlace) || nearAny(painted, x, z, kCopyPart);
}

std::vector<uint8_t> walkOf(const std::vector<uint8_t>& gat, int width, int height) {
    std::vector<uint8_t> out;
    if (gat.size() < 14 || std::memcmp(gat.data(), "GRAT", 4) != 0 || width <= 0 || height <= 0) return out;
    int32_t w = 0, h = 0;
    std::memcpy(&w, gat.data() + 6, 4);
    std::memcpy(&h, gat.data() + 10, 4);
    if (w != width * 2 || h != height * 2 || gat.size() < 14 + size_t(w) * size_t(h) * 20) return out;
    out.assign(size_t(width) * size_t(height), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            // 3.0.24-beta.160: the last column and row the editors' zeros - the one before them read
            const int sx = std::min(x, w - 2), sy = std::min(y, h - 2);
            uint32_t type = 0;
            std::memcpy(&type, gat.data() + 14 + (size_t(sy) * size_t(w) + size_t(sx)) * 20 + 16, 4);
            if (type != 1 && type != 5) out[size_t(y / 2) * size_t(width) + size_t(x / 2)] = 1;
        }
    return out;
}

std::string fileKey(const std::string& file) {
    std::string k(file);
    for (char& c : k)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return k;
}

float fromBox(float x, float z, float x0, float z0, float x1, float z1) {
    const float dx = std::max(std::max(x0 - x, 0.0f), x - x1);
    const float dz = std::max(std::max(z0 - z, 0.0f), z - z1);
    return std::hypot(dx, dz);
}

std::vector<uint8_t> decksOf(const std::vector<uint8_t>& gat, const gnd::Ground& g) {
    std::vector<uint8_t> out;
    if (gat.size() < 14 || std::memcmp(gat.data(), "GRAT", 4) != 0 || g.width <= 0 || g.height <= 0) return out;
    int32_t w = 0, h = 0;
    std::memcpy(&w, gat.data() + 6, 4);
    std::memcpy(&h, gat.data() + 10, 4);
    if (w != g.width * 2 || h != g.height * 2 || gat.size() < 14 + size_t(w) * size_t(h) * 20 ||
        g.cells.size() < size_t(g.width) * size_t(g.height))
        return out;
    out.assign(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const gnd::Cell& c = g.cells[size_t(y / 2) * size_t(g.width) + size_t(x / 2)];
            if (c.top < 0) continue;  // no ground there to be over
            float corners[4];
            std::memcpy(corners, gat.data() + 14 + (size_t(y) * size_t(w) + size_t(x)) * 20, sizeof corners);
            const float walk = 0.25f * (corners[0] + corners[1] + corners[2] + corners[3]);
            const float ground = 0.25f * (c.h[0] + c.h[1] + c.h[2] + c.h[3]);
            if (std::isfinite(walk) && walk < ground - kDeck) out[size_t(y) * size_t(w) + size_t(x)] = 1;
        }
    return out;
}

std::vector<size_t> backdropOf(const std::string& field, const std::string& town, const std::vector<FieldModel>& models,
                               float fieldHalfX, float fieldHalfZ,
                               const std::map<std::string, std::vector<std::pair<float, float>>>& townAt, float x0,
                               float z0, float x1, float z1) {
    std::vector<size_t> out;
    if (!fieldMap(field) || fieldMap(town)) return out;
    // each file's twin by the seam: one of the town's within kTwinReach of the field's ground
    std::map<std::string, bool> twin;
    for (const auto& [key, places] : townAt)
        for (const auto& p : places)
            if (fromBox(p.first, p.second, -fieldHalfX, -fieldHalfZ, fieldHalfX, fieldHalfZ) <= kTwinReach)
                twin[key] = true;
    // the ends a span may go on from: the town's places of its file and the field's decks of it
    std::map<std::string, std::vector<std::pair<float, float>>> ends;
    for (const FieldModel& m : models)
        if (m.deck) ends[fileKey(m.file)].push_back({m.x, m.z});
    std::vector<size_t> copies;
    for (size_t i = 0; i < models.size(); ++i) {
        const FieldModel& m = models[i];
        const std::string key = fileKey(m.file);
        if (m.deck || !townAt.count(key) || !twin.count(key) || !seamCopy(field, town, m.file)) continue;
        if (fromBox(m.x, m.z, x0, z0, x1, z1) > kBackdropReach) continue;
        copies.push_back(i);
    }
    std::vector<char> kept(models.size(), 0);
    for (bool more = !copies.empty(); more;) {  // a bridge's spans one after another
        more = false;
        for (const size_t i : copies) {
            if (kept[i]) continue;
            const FieldModel& m = models[i];
            const std::string key = fileKey(m.file);
            std::vector<std::pair<float, float>> from = townAt.at(key);
            const auto own = ends.find(key);
            if (own != ends.end()) from.insert(from.end(), own->second.begin(), own->second.end());
            if (!seamGoesOn(m.x, m.z, m.axisX, m.axisZ, m.length, m.width, from)) continue;
            kept[i] = 1;
            ends[key].push_back({m.x, m.z});
            more = true;
        }
    }
    for (const size_t i : copies)
        if (!kept[i]) out.push_back(i);
    return out;
}

namespace {

// the hull of points (Andrew's monotone chain), anticlockwise; fewer than 3 apart: as they are
std::vector<std::pair<float, float>> hullOf(std::vector<std::pair<float, float>> p) {
    std::sort(p.begin(), p.end());
    p.erase(std::unique(p.begin(), p.end()), p.end());
    if (p.size() < 3) return p;
    const auto cross = [](const std::pair<float, float>& o, const std::pair<float, float>& a,
                          const std::pair<float, float>& b) {
        return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first);
    };
    std::vector<std::pair<float, float>> h(2 * p.size());
    size_t k = 0;
    for (size_t i = 0; i < p.size(); ++i) {
        while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 0.0f) --k;
        h[k++] = p[i];
    }
    for (size_t i = p.size() - 1, t = k + 1; i > 0; --i) {
        while (k >= t && cross(h[k - 2], h[k - 1], p[i - 1]) <= 0.0f) --k;
        h[k++] = p[i - 1];
    }
    h.resize(k - 1);
    return h;
}

// how far (x, y) is from the hull's outline: < 0 inside it (anticlockwise: every edge's left)
float fromHull(const std::vector<std::pair<float, float>>& h, float x, float y) {
    bool inside = h.size() >= 3;
    float best = 1e30f;
    for (size_t i = 0; i < h.size(); ++i) {
        const auto& a = h[i];
        const auto& b = h[(i + 1) % h.size()];
        const float dx = b.first - a.first, dy = b.second - a.second;
        if (dx * (y - a.second) - dy * (x - a.first) < 0.0f) inside = false;
        const float l2 = dx * dx + dy * dy;
        const float t = l2 > 0.0f ? std::clamp(((x - a.first) * dx + (y - a.second) * dy) / l2, 0.0f, 1.0f) : 0.0f;
        best = std::min(best, std::hypot(x - a.first - t * dx, y - a.second - t * dy));
    }
    return inside ? -best : best;
}

float meanOf(const gnd::Cell& c) { return (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f; }

}  // namespace

std::vector<uint8_t> copyFloorOf(const gnd::Ground& g, const std::vector<uint8_t>& walk, bool water, float waterLevel,
                                 const std::vector<std::pair<float, float>>& copyAt) {
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || g.cells.size() < n || walk.size() != n || copyAt.size() < 3) return {};
    std::vector<std::pair<float, float>> places;
    for (const auto& p : copyAt)
        places.push_back({p.first / g.zoom + float(w) * 0.5f, p.second / g.zoom + float(h) * 0.5f});
    const std::vector<std::pair<float, float>> hull = hullOf(std::move(places));
    if (hull.size() < 3) return {};
    std::vector<float> from(n);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            from[size_t(y) * size_t(w) + size_t(x)] = fromHull(hull, float(x) + 0.5f, float(y) + 0.5f);
    // the walked land round it
    double sum = 0.0;
    size_t round = 0;
    for (size_t i = 0; i < n; ++i)
        if (walk[i] && g.cells[i].top >= 0 && from[i] > 0.0f && from[i] <= float(kFloorRing))
            sum += meanOf(g.cells[i]), ++round;
    if (!round) return {};
    const float land = float(sum / double(round));
    const auto sunk = [&](size_t i, float drop) {
        const gnd::Cell& c = g.cells[i];
        if (c.top < 0 || walk[i] || meanOf(c) < land + drop) return false;
        if (water)
            for (const float v : c.h)
                if (v > waterLevel) return false;  // a corner under its water (up is -y)
        return true;
    };
    std::vector<uint8_t> out(n, 0), seen(n, 0);
    std::vector<size_t> part, queue;
    bool any = false;
    for (size_t start = 0; start < n; ++start) {
        if (seen[start] || from[start] > 0.5f || !sunk(start, kFloorDrop)) continue;
        part.clear(), queue.assign(1, start);
        seen[start] = 1;
        bool edge = false;
        while (!queue.empty()) {
            const size_t i = queue.back();
            queue.pop_back();
            part.push_back(i);
            const int x = int(i % size_t(w)), y = int(i / size_t(w));
            edge = edge || x == 0 || y == 0 || x == w - 1 || y == h - 1;
            static const int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (const auto& d : kWays) {
                const int nx = x + d[0], ny = y + d[1];
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                const size_t o = size_t(ny) * size_t(w) + size_t(nx);
                if (seen[o] || from[o] > float(kFloorGrow) || !sunk(o, kFloorJoin)) continue;
                seen[o] = 1;
                queue.push_back(o);
            }
        }
        if (!edge) continue;  // a pit off the edge: the field's own
        for (const size_t i : part) out[i] = 1;
        any = true;
    }
    return any ? out : std::vector<uint8_t>{};
}

size_t levelFloor(gnd::Ground& g, const std::vector<uint8_t>& floor, std::vector<float>* moved) {
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (moved) moved->assign(n, 0.0f);
    if (!n || g.cells.size() < n || floor.size() != n) return 0;
    const int cw = w + 1, ch = h + 1;
    const size_t corners = size_t(cw) * size_t(ch);
    // a corner's state: 0 not the floor's, 1 free (its cells the floor's alone), 2 held at its value
    std::vector<uint8_t> state(corners, 0);
    std::vector<float> value(corners, 0.0f);
    double floorSum = 0.0;
    size_t floorCorners = 0;
    for (int cy = 0; cy < ch; ++cy)
        for (int cx = 0; cx < cw; ++cx) {
            const size_t c = size_t(cy) * size_t(cw) + size_t(cx);
            bool ofFloor = false;
            float held = 0.0f, mine = 0.0f;
            int heldCount = 0, mineCount = 0;
            for (int y = cy - 1; y <= cy; ++y)
                for (int x = cx - 1; x <= cx; ++x) {
                    if (x < 0 || y < 0 || x >= w || y >= h) continue;
                    const size_t i = size_t(y) * size_t(w) + size_t(x);
                    const gnd::Cell& cell = g.cells[i];
                    if (cell.top < 0) continue;  // no top: its height no one's
                    const float v = cell.h[(cx - x) | ((cy - y) << 1)];
                    if (floor[i])
                        ofFloor = true, mine += v, ++mineCount;
                    else
                        held += v, ++heldCount;
                }
            if (!ofFloor) continue;
            floorSum += mine / float(mineCount), ++floorCorners;
            if (heldCount)  // by a cell of the land round it: at that cell's (their mean)
                state[c] = 2, value[c] = held / float(heldCount);
            else
                state[c] = 1;  // the floor's alone (at the map's edge too): free
        }
    if (!floorCorners) return 0;
    double heldSum = 0.0;
    size_t heldCount = 0;
    for (size_t c = 0; c < corners; ++c)
        if (state[c] == 2) heldSum += value[c], ++heldCount;
    const float start = heldCount ? float(heldSum / double(heldCount)) : float(floorSum / double(floorCorners));
    std::vector<size_t> free;  // the free corners in rows' order (the passes go over them alone)
    for (size_t c = 0; c < corners; ++c)
        if (state[c] == 1) value[c] = start, free.push_back(c);
    // each free corner the mean of the corners beside it (over-relaxed: a few hundred passes for a pit 20 x 60)
    constexpr float kOver = 1.85f;
    for (int pass = 0; pass < 4000 && !free.empty(); ++pass) {
        float most = 0.0f;
        for (const size_t c : free) {
            const int cx = int(c % size_t(cw)), cy = int(c / size_t(cw));
            float sum = 0.0f;
            int count = 0;
            static const int kWays[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (const auto& d : kWays) {
                const int x = cx + d[0], y = cy + d[1];
                if (x < 0 || y < 0 || x >= cw || y >= ch) continue;
                const size_t o = size_t(y) * size_t(cw) + size_t(x);
                if (!state[o]) continue;
                sum += value[o], ++count;
            }
            if (!count) continue;
            const float next = value[c] + kOver * (sum / float(count) - value[c]);
            most = std::max(most, std::fabs(next - value[c]));
            value[c] = next;
        }
        if (most < 0.001f) break;
    }
    size_t made = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            gnd::Cell& c = g.cells[i];
            if (!floor[i] || c.top < 0) continue;
            const float before = meanOf(c);
            for (int k = 0; k < 4; ++k) c.h[k] = value[size_t(y + (k >> 1)) * size_t(cw) + size_t(x + (k & 1))];
            if (moved) (*moved)[i] = meanOf(c) - before;
            ++made;
        }
    return made;
}

std::vector<uint8_t> splitFloor(gnd::Ground& g, const std::vector<uint8_t>& floor, std::vector<int32_t>& originalOf) {
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    const size_t textures = g.textures.size(), surfaces = g.surfaces.size();
    originalOf.resize(surfaces);
    for (size_t s = 0; s < surfaces; ++s) originalOf[s] = int32_t(s);
    if (!n || g.cells.size() < n || floor.size() != n) return {};
    std::map<int32_t, int32_t> copies;  // a surface -> its copy
    std::map<int, int> again;           // a texture -> its own named again
    const auto split = [&](int32_t& s) {
        if (s < 0 || size_t(s) >= surfaces) return;  // none, or a copy already
        auto copy = copies.find(s);
        if (copy == copies.end()) {
            gnd::Surface made = g.surfaces[size_t(s)];
            if (made.texture >= 0 && size_t(made.texture) < textures) {
                auto t = again.find(made.texture);
                if (t == again.end()) {
                    g.textures.push_back(g.textures[size_t(made.texture)]);
                    t = again.emplace(int(made.texture), int(g.textures.size() - 1)).first;
                }
                made.texture = int16_t(t->second);
            }
            g.surfaces.push_back(made);
            originalOf.push_back(s);
            copy = copies.emplace(s, int32_t(g.surfaces.size() - 1)).first;
        }
        s = copy->second;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!floor[size_t(y) * size_t(w) + size_t(x)]) continue;
            gnd::Cell& c = g.cells[size_t(y) * size_t(w) + size_t(x)];
            split(c.top), split(c.front), split(c.right);
            if (x > 0) split(g.cells[size_t(y) * size_t(w) + size_t(x - 1)].right);  // the west one's wall to it
            if (y > 0) split(g.cells[size_t(y - 1) * size_t(w) + size_t(x)].front);  // the south one's
        }
    if (g.textures.size() == textures) return {};
    std::vector<uint8_t> own(g.textures.size(), 0);
    for (size_t t = textures; t < g.textures.size(); ++t) own[t] = 1;
    return own;
}

void unsplit(gnd::Ground& g, const std::vector<int32_t>& originalOf) {
    const auto back = [&originalOf](int32_t& s) {
        if (s >= 0 && size_t(s) < originalOf.size()) s = originalOf[size_t(s)];
    };
    for (gnd::Cell& c : g.cells) back(c.top), back(c.front), back(c.right);
}

std::vector<size_t> onFloor(const gnd::Ground& g, const std::vector<uint8_t>& floor,
                            const std::vector<std::pair<float, float>>& places) {
    std::vector<size_t> out;
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || floor.size() != size_t(w) * size_t(h)) return out;
    for (size_t k = 0; k < places.size(); ++k) {
        const int x = int(std::floor(places[k].first / g.zoom + float(w) * 0.5f));
        const int y = int(std::floor(places[k].second / g.zoom + float(h) * 0.5f));
        if (x >= 0 && y >= 0 && x < w && y < h && floor[size_t(y) * size_t(w) + size_t(x)]) out.push_back(k);
    }
    return out;
}

void firstCellOf(const gnd::Ground& ours, const Piece& p, int& x, int& y) { firstCell(ours, p, x, y); }

namespace {
// 1 a cell within `reach` cells (each way) of one of `of`
std::vector<uint8_t> within(const std::vector<uint8_t>& of, int w, int h, int reach) {
    std::vector<uint8_t> along(of.size(), 0), out(of.size(), 0);
    const auto sweep = [reach](const std::vector<uint8_t>& from, std::vector<uint8_t>& to, int lines, int count,
                               size_t line, size_t step) {
        for (int l = 0; l < lines; ++l) {
            const size_t first = size_t(l) * line;
            int last = -reach - 1;
            for (int k = 0; k < count; ++k) {
                if (from[first + size_t(k) * step]) last = k;
                if (k - last <= reach) to[first + size_t(k) * step] = 1;
            }
            last = count + reach + 1;
            for (int k = count - 1; k >= 0; --k) {
                if (from[first + size_t(k) * step]) last = k;
                if (last - k <= reach) to[first + size_t(k) * step] = 1;
            }
        }
    };
    sweep(of, along, h, w, size_t(w), 1);
    sweep(along, out, w, h, 1, size_t(w));
    return out;
}
}  // namespace

bool pavingTexture(const std::string& name) {  // cp949: "city", "village's floor"
    return name.find("\xB5\xB5\xBD\xC3") != std::string::npos ||
           name.find("\xB8\xB6\xC0\xBB\xB9\xD9\xB4\xDA") != std::string::npos;
}

size_t sinkBackdrop(gnd::Ground& g, float level, const std::vector<uint8_t>& walk,
                    const std::function<int(int x, int y)>& mapWaterPast, std::vector<uint8_t>* laidDown) {
    if (laidDown) laidDown->clear();
    const int w = g.width, h = g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || g.cells.size() < n || walk.size() != n || !mapWaterPast) return 0;
    // 3.0.27-beta.26: the makers' frame; .60: a town's paving
    std::vector<uint8_t> fillerPicture(g.textures.size(), 0), pavedPicture(g.textures.size(), 0);
    for (size_t t = 0; t < g.textures.size(); ++t) {
        fillerPicture[t] = outskirts::fillerTexture(g.textures[t]) ? 1 : 0;
        pavedPicture[t] = pavingTexture(g.textures[t]) ? 1 : 0;
    }
    const auto wears = [&](const gnd::Cell& c, const std::vector<uint8_t>& pictures) {
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return false;
        const int t = g.surfaces[size_t(c.top)].texture;
        return t >= 0 && size_t(t) < pictures.size() && pictures[size_t(t)] != 0;
    };
    const auto frame = [&](const gnd::Cell& c) { return wears(c, fillerPicture); };
    std::vector<uint8_t> nearWalk(n, 0);  // within kWalkKeep of a cell walked on
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!walk[size_t(y) * size_t(w) + size_t(x)]) continue;
            for (int sy = std::max(0, y - kWalkKeep); sy <= std::min(h - 1, y + kWalkKeep); ++sy)
                for (int sx = std::max(0, x - kWalkKeep); sx <= std::min(w - 1, x + kWalkKeep); ++sx)
                    nearWalk[size_t(sy) * size_t(w) + size_t(sx)] = 1;
        }
    size_t sunk = 0;
    std::vector<uint8_t> down(n, 0);  // the cells laid down
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            gnd::Cell& c = g.cells[i];
            const bool land = c.top >= 0 && (c.h[0] < level || c.h[1] < level || c.h[2] < level || c.h[3] < level);
            const int d = std::min({x, y, w - 1 - x, h - 1 - y});
            if (!land || nearWalk[i] || d > kBackdropEdge) continue;
            int px = x, py = y;  // past its nearest edge
            if (d == x) px = -kBackdropPast;
            else if (d == w - 1 - x) px = w - 1 + kBackdropPast;
            else if (d == y) py = -kBackdropPast;
            else py = h - 1 + kBackdropPast;
            const int past = mapWaterPast(px, py);
            if (past == kPastLand || (past == kPastSheetSea && !frame(c))) continue;
            down[i] = 1;
            ++sunk;
        }
    if (!sunk) return 0;
    const auto wetAll = [&](const gnd::Cell& c) {  // up is -y: the bed all four corners under the water
        return c.top >= 0 && c.h[0] > level && c.h[1] > level && c.h[2] > level && c.h[3] > level;
    };
    // 3.0.27-beta.59 (Geffen looking south: gef_fild00's corner by the lake a pale square with straight edges in it -
    // its hill laid on the nearest bed, its own bank's foot a unit under the water, the lake's 23; 40 % of the 28 508
    // cells the 180 rings lay down so less than 4 under): the bank of a land laid down goes with it onto the bed past
    // it; the bank of what stays stands, and is no bed for them (the makers' frame stands in the sea with no bank)
    std::vector<uint8_t> stays(n, 0), laid(n, 0);
    for (size_t i = 0; i < n; ++i)
        if (down[i]) laid[i] = frame(g.cells[i]) ? 0 : 1;
        else stays[i] = nearWalk[i] || (g.cells[i].top >= 0 && !wetAll(g.cells[i])) ? 1 : 0;
    const std::vector<uint8_t> byLaid = within(laid, w, h, kBankOff), byLand = within(stays, w, h, kBankOff);
    std::vector<uint8_t> bank(n, 0);
    for (size_t i = 0; i < n; ++i)
        if (byLaid[i] && !byLand[i] && !down[i] && wetAll(g.cells[i]) && !frame(g.cells[i])) down[i] = bank[i] = 1;
    // 3.0.27-beta.39 (F21, alb2trea's ring from above: light lines round tur_dun01 - its makers' frame, 2 cells round
    // it, laid kSeaBed under its water: a ridge 45 over its bed 65 under, its filler picture through the sea): each
    // laid down on the sea's bed beside it - its corners at the nearest corners of the map's cells under the water (all
    // four under it, none laid down, none the makers' filler: their black frame under the water by the edge no bed),
    // its picture the nearest such cell's; no such cell: kSeaBed under as before
    const int cw = w + 1, chh = h + 1;
    const size_t corners = size_t(cw) * size_t(chh);
    const float kFar = 1e9f, kDiag = 1.41421356f;
    std::vector<float> bedSum(corners, 0.0f), cornerD(corners, kFar), cellD(n, kFar);
    std::vector<uint16_t> bedCount(corners, 0);
    std::vector<int32_t> cornerFrom(corners, -1), cellFrom(n, -1);
    std::vector<uint8_t> bed(n, 0), shallows(n, 0);  // the bed to lay them on; the bank of what stays
    bool any = false;
    for (size_t i = 0; i < n; ++i)
        if (!down[i] && wetAll(g.cells[i]) && !frame(g.cells[i]))
            (byLand[i] ? shallows : bed)[i] = 1, any |= !byLand[i];
    if (!any) bed = shallows;  // no other
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            const gnd::Cell& c = g.cells[i];
            if (!bed[i] && !shallows[i]) continue;
            if (bed[i]) cellD[i] = 0.0f, cellFrom[i] = int32_t(i);
            for (int k = 0; k < 4; ++k) {
                const size_t o = size_t(y + (k >> 1)) * size_t(cw) + size_t(x + (k & 1));
                bedSum[o] += c.h[k];
                if (bedCount[o] < 0xFFFF) ++bedCount[o];
                if (bed[i]) cornerD[o] = 0.0f, cornerFrom[o] = int32_t(o);
            }
        }
    // each its nearest source (chamfer 1 and 1.414, two passes)
    const auto nearest = [kDiag](int gw, int gh, std::vector<float>& d, std::vector<int32_t>& from) {
        const auto step = [&](size_t o, int x, int y, float by) {
            if (x < 0 || y < 0 || x >= gw || y >= gh) return;
            const size_t q = size_t(y) * size_t(gw) + size_t(x);
            if (d[q] + by < d[o]) d[o] = d[q] + by, from[o] = from[q];
        };
        for (int y = 0; y < gh; ++y)
            for (int x = 0; x < gw; ++x) {
                const size_t o = size_t(y) * size_t(gw) + size_t(x);
                step(o, x - 1, y, 1.0f), step(o, x, y - 1, 1.0f), step(o, x - 1, y - 1, kDiag),
                    step(o, x + 1, y - 1, kDiag);
            }
        for (int y = gh - 1; y >= 0; --y)
            for (int x = gw - 1; x >= 0; --x) {
                const size_t o = size_t(y) * size_t(gw) + size_t(x);
                step(o, x + 1, y, 1.0f), step(o, x, y + 1, 1.0f), step(o, x + 1, y + 1, kDiag),
                    step(o, x - 1, y + 1, kDiag);
            }
    };
    nearest(cw, chh, cornerD, cornerFrom);
    nearest(w, h, cellD, cellFrom);
    // 3.0.27-beta.60 (F146, gef_fild04 looking east: a grey wall 120 high straight up out of the lake - gef_fild00's
    // hill, its part by the edge laid down, the rest kept; 4921 sides so on 66 of 180 rings): the land kept goes down
    // to the bed by a slope over what is laid by it, no higher than that stood; a town's quay ends upright (prt_gld
    // looking east: prt_fild06's paved way, its towers)
    std::vector<float> keptSum(corners, 0.0f), keptD(corners, kFar), landD(n, kFar);
    std::vector<uint16_t> keptCount(corners, 0);
    std::vector<uint8_t> quay(corners, 0);
    std::vector<int32_t> keptFrom(corners, -1), landFrom(n, -1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            const gnd::Cell& c = g.cells[i];
            if (down[i] || c.top < 0 || wetAll(c)) continue;
            if (!frame(c)) landD[i] = 0.0f, landFrom[i] = int32_t(i);
            const uint8_t paved = wears(c, pavedPicture) ? 1 : 0;
            for (int k = 0; k < 4; ++k) {
                const size_t o = size_t(y + (k >> 1)) * size_t(cw) + size_t(x + (k & 1));
                keptSum[o] += c.h[k], keptD[o] = 0.0f, keptFrom[o] = int32_t(o);
                if (keptCount[o] < 0xFFFF) ++keptCount[o];
                quay[o] |= paved;
            }
        }
    nearest(cw, chh, keptD, keptFrom);
    nearest(w, h, landD, landFrom);
    const auto mean = [](const gnd::Cell& c) { return 0.25f * (c.h[0] + c.h[1] + c.h[2] + c.h[3]); };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (!down[i]) continue;
            gnd::Cell& c = g.cells[i];
            const float was = mean(c);
            for (int k = 0; k < 4; ++k) {
                const size_t o = size_t(y + (k >> 1)) * size_t(cw) + size_t(x + (k & 1));
                // beside a bank that stays that bank's own height: no step under the water
                const int32_t from = bedCount[o] ? int32_t(o) : cornerFrom[o];
                const float to = from >= 0 && bedCount[size_t(from)]
                                     ? bedSum[size_t(from)] / float(bedCount[size_t(from)])
                                     : level + kSeaBed;  // up is -y
                float slope = to;  // from the nearest land kept, down on the bed kSlopeOff before the edge
                if (const int32_t kept = keptFrom[o]; kept >= 0 && !quay[size_t(kept)]) {
                    const int kx = int(kept % cw), ky = int(kept / cw), inland = std::min({kx, ky, w - kx, h - ky});
                    const float top = keptSum[size_t(kept)] / float(keptCount[size_t(kept)]);
                    float wide = std::min((to - top) / (kSlopeSteep * g.zoom), kSlopeMost);
                    if (inland > kSlopeOff) wide = std::min(wide, float(inland - kSlopeOff));
                    slope = top + (to - top) * smooth(std::min(keptD[o] / std::max(wide, 1.0f), 1.0f));
                }
                if (bank[i])
                    c.h[k] = std::max(c.h[k], slope);
                else
                    c.h[k] = slope < to ? std::clamp(c.h[k], slope, to) : slope;
            }
            // its own picture as far as it stands out of the water, a frame's the land's by it
            const int32_t like = wetAll(c) ? cellFrom[i] : frame(c) ? landFrom[i] : -1;
            if (like >= 0 && !bank[i]) c.top = g.cells[size_t(like)].top;
            down[i] = mean(c) > level || mean(c) - was > kSlopeStays;  // else what stands there stays
        }
    if (laidDown) *laidDown = std::move(down);
    return sunk;
}

int waterPast(const std::vector<Box>& maps, int x, int y, const std::vector<Box>* holeMaps,
              const std::function<bool(size_t k, int lx, int ly)>& wetIn) {
    for (size_t k = 0; k < maps.size(); ++k) {
        const Merged::Rect& r = maps[k].r;
        if (x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1)
            return wetIn && wetIn(k, x - r.x0, y - r.y0) ? kPastMapWater : kPastLand;
    }
    return holeMaps && holeSea(*holeMaps, x, y) >= 0.5f ? kPastSheetSea : kPastLand;
}

namespace {

// seaMap's edge; `without` (g's cells, 1 each; empty: none) - as cells with no ground
bool seaByEdge(const gnd::Ground& g, float level, const std::vector<uint8_t>& without) {
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return false;
    const auto ground = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return false;
        const size_t at = size_t(y) * size_t(w) + size_t(x);
        return g.cells[at].top >= 0 && !(at < without.size() && without[at]);
    };
    size_t wet = 0, all = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!ground(x, y) || (ground(x - 1, y) && ground(x + 1, y) && ground(x, y - 1) && ground(x, y + 1)))
                continue;
            for (const float v : g.cells[size_t(y) * size_t(w) + size_t(x)].h) wet += v > level ? 1 : 0, ++all;
        }
    return all > 0 && wet * 4 >= all;
}

}  // namespace

bool seaMap(const gnd::Ground& g, float level) { return seaByEdge(g, level, {}); }

bool seaMap(const gnd::Ground& g, const outskirts::Options& o) {
    if (!o.water || !seaByEdge(g, o.waterLevel, {})) return false;
    const std::vector<uint8_t> frame = wetFrameOf(g, o);
    return frame.empty() || seaByEdge(g, o.waterLevel, frame);
}

std::vector<uint8_t> wetOf(const gnd::Ground& g, float level, float waveHeight,
                           const std::function<bool(int x, int y)>& mine) {
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return {};
    const float highest = level - waveHeight;  // up is -y
    std::vector<uint8_t> wet(size_t(w) * size_t(h), 0);
    for (size_t i = 0; i < wet.size(); ++i) {
        const gnd::Cell& c = g.cells[i];
        wet[i] = c.top >= 0 && (c.h[0] > highest || c.h[1] > highest || c.h[2] > highest || c.h[3] > highest);
        // 3.0.24-beta.94: another's in the merged grid (ours, or a neighbour placed before) - its water there
        if (wet[i] && mine && !mine(int(i % size_t(w)), int(i / size_t(w)))) wet[i] = 0;
    }
    return wet;
}

terrain::Mesh waterOf(const gnd::Ground& ours, const Piece& p, float level, float waveHeight,
                      const std::function<bool(int x, int y)>& mine) {
    if (!p.g) return {};
    return waterOf(ours, p, level, wetOf(*p.g, level, waveHeight, mine));
}

terrain::Mesh waterOf(const gnd::Ground& ours, const Piece& p, float level, std::vector<uint8_t> wet,
                      const std::vector<float>& top) {
    terrain::Mesh out;
    if (!p.g) return out;
    const gnd::Ground& g = *p.g;
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || wet.size() != size_t(w) * size_t(h)) return out;
    const auto at = [w](int x, int y) { return size_t(y) * size_t(w) + size_t(x); };
    // 3.0.24-beta.99 (a dashed slit along payon's river seam): its cells touching our map a quad each - a corner at
    // every cell's on the seam, for the renderer to wave as the game waves its own water there
    std::vector<uint8_t> byOurs(size_t(w) * size_t(h), 0);
    int fx = 0, fy = 0;  // its first cell in ours
    firstCell(ours, p, fx, fy);
    {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                if (!wet[at(x, y)]) continue;
                const int X = fx + x, Y = fy + y;
                const bool inside = X >= 0 && Y >= 0 && X < ours.width && Y < ours.height;
                const bool near = X >= -1 && Y >= -1 && X <= ours.width && Y <= ours.height;
                if (inside || !near) continue;
                byOurs[at(x, y)] = 1;
                wet[at(x, y)] = 0;  // out of the merged rectangles
            }
    }
    float ox = 0, oz = 0;
    offsetOf(ours, p, ox, oz);
    const float half[2] = {float(w) / 2.0f, float(h) / 2.0f}, y = level + p.lift;
    const bool runs = top.size() == size_t(w + 1) * size_t(h + 1);  // 3.0.27-beta.59: down to the sea past it
    const auto heightAt = [&](int cx, int cy) { return runs ? top[size_t(cy) * size_t(w + 1) + size_t(cx)] : y; };
    if (runs)
        for (int cy = 0; cy < h; ++cy)
            for (int cx = 0; cx < w; ++cx) {
                bool level = true;
                for (int k = 0; k < 4 && level; ++k)
                    level = std::fabs(heightAt(cx + (k & 1), cy + (k >> 1)) - y) < 0.005f;
                if (!level && wet[at(cx, cy)]) wet[at(cx, cy)] = 0, byOurs[at(cx, cy)] = 1;
            }
    // 3.0.27-beta.27: its chunks' and blocks' lines at the multiples in our cells (as the sea's frame's tiles and cuts:
    // outskirts::kSeaTile, kSeaEdge) - the corners of both on the same places along its edge
    const auto lineAfter = [](int first, int v, int m) {  // its next cell past v on a line of ours
        const int c = first + v;
        return (c >= 0 ? c / m : -((m - 1 - c) / m)) * m + m - first;
    };
    for (int cy0 = 0, cy1 = 0; cy0 < h; cy0 = cy1) {
        cy1 = std::min(lineAfter(fy, cy0, kWaterChunk), h);
        for (int cx0 = 0, cx1 = 0; cx0 < w; cx0 = cx1) {
            cx1 = std::min(lineAfter(fx, cx0, kWaterChunk), w);
            terrain::Chunk ch;
            ch.cellX = cx0, ch.cellY = cy0;
            ch.firstVertex = uint32_t(out.vertices.size());
            ch.firstBatch = uint32_t(out.batches.size());
            terrain::Batch b;
            b.texture = 0;
            b.firstVertex = ch.firstVertex;
            b.firstIndex = uint32_t(out.indices.size());
            for (int y0 = cy0; y0 < cy1; ++y0)  // 3.0.24-beta.99: a quad a cell by our map
                for (int x0 = cx0; x0 < cx1; ++x0) {
                    if (!byOurs[at(x0, y0)]) continue;
                    const uint32_t first = uint32_t(out.vertices.size()) - b.firstVertex;
                    for (int k = 0; k < 4; ++k) {
                        const int cx = x0 + (k & 1), cy = y0 + (k >> 1);
                        terrain::Vertex v{};
                        v.pos[0] = (float(cx) - half[0]) * g.zoom + ox;
                        v.pos[1] = heightAt(cx, cy);
                        v.pos[2] = (float(cy) - half[1]) * g.zoom + oz;
                        v.plain = v.pos[1];
                        v.normal[1] = -1.0f;
                        v.uv[0] = float(fx + cx) * 0.25f;
                        v.uv[1] = float(fy + cy) * 0.25f;
                        v.color = 0x90FFFFFFu;
                        out.vertices.push_back(v);
                    }
                    for (uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) out.indices.push_back(first + k);
                }
            for (int y0 = cy0; y0 < cy1; ++y0)
                for (int x0 = cx0; x0 < cx1; ++x0) {
                    if (!wet[at(x0, y0)]) continue;
                    // 3.0.27-beta.27 (thin dark lines along it under the far bend, k L^2 / 4 by a long edge): within
                    // the block of kWaterRun cells a side it begins in
                    const int bx1 = std::min(cx1, lineAfter(fx, x0, kWaterRun));
                    const int by1 = std::min(cy1, lineAfter(fy, y0, kWaterRun));
                    int x1 = x0 + 1, y1 = y0 + 1;  // the widest run, then as many rows of it as are wet
                    while (x1 < bx1 && wet[at(x1, y0)]) ++x1;
                    for (bool whole = true; whole && y1 < by1;) {
                        for (int x = x0; x < x1 && whole; ++x) whole = wet[at(x, y1)] != 0;
                        if (whole) ++y1;
                    }
                    for (int yy = y0; yy < y1; ++yy)
                        for (int x = x0; x < x1; ++x) wet[at(x, yy)] = 0;
                    const uint32_t first = uint32_t(out.vertices.size()) - b.firstVertex;
                    for (int k = 0; k < 4; ++k) {  // (x0, y0), (x1, y0), (x0, y1), (x1, y1) as terrain::water's
                        const int cx = k & 1 ? x1 : x0, cy = k >> 1 ? y1 : y0;
                        terrain::Vertex v{};
                        v.pos[0] = (float(cx) - half[0]) * g.zoom + ox;
                        v.pos[1] = y;
                        v.pos[2] = (float(cy) - half[1]) * g.zoom + oz;
                        v.plain = y;
                        v.normal[1] = -1.0f;
                        v.uv[0] = float(fx + cx) * 0.25f;
                        v.uv[1] = float(fy + cy) * 0.25f;
                        v.color = 0x90FFFFFFu;
                        out.vertices.push_back(v);
                    }
                    for (uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) out.indices.push_back(first + k);
                }
            b.vertexCount = uint32_t(out.vertices.size()) - b.firstVertex;
            b.indexCount = uint32_t(out.indices.size()) - b.firstIndex;
            if (!b.vertexCount) continue;
            ch.vertexCount = b.vertexCount;
            ch.batchCount = 1;
            for (int a = 0; a < 3; ++a) ch.lo[a] = 1e30f, ch.hi[a] = -1e30f;
            for (uint32_t k = b.firstVertex; k < b.firstVertex + b.vertexCount; ++k)
                for (int a = 0; a < 3; ++a) {
                    ch.lo[a] = std::min(ch.lo[a], out.vertices[k].pos[a]);
                    ch.hi[a] = std::max(ch.hi[a], out.vertices[k].pos[a]);
                }
            out.batches.push_back(b);
            out.chunks.push_back(ch);
        }
    }
    return out;
}

gnd::Ground seaFloor(const gnd::Ground& g, float level) {
    gnd::Ground s = g;
    if (s.surfaces.empty()) return s;
    // 3.0.27-beta.43: its open margin its ground's end first (gef_fild01's last column by gef_fild07's land: a canal a
    // cell wide), the floor under what stays open
    const size_t n = g.width > 0 && g.height > 0 ? size_t(g.width) * size_t(g.height) : 0;
    if (n && g.cells.size() >= n) {
        std::vector<uint8_t> open(n, 0);
        for (size_t i = 0; i < n; ++i) open[i] = g.cells[i].top < 0 ? 1 : 0;
        const std::vector<uint8_t> margin = thinFrameOf(g, open, std::vector<uint8_t>(n, 0));
        if (!margin.empty()) healCells(s, margin, nullptr);
    }
    for (gnd::Cell& c : s.cells) {
        if (c.top >= 0) continue;
        for (float& h : c.h) h = level + kSeaBed;  // up is -y
        c.top = 0;
        c.front = c.right = -1;
    }
    return s;
}

}  // namespace uagfx::nearring
