#include "core/ring_colour.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <tuple>
#include <utility>

#include "core/outskirts.hpp"
#include "core/own_ground.hpp"

namespace uagfx::ringcolour {

namespace {

// a cell of the merged grid: with no top; ours; a neighbour's; healed, filled or lit by another's lightmap
enum Kind : uint8_t { kNothing, kOurs, kTheirs, kLent };

constexpr int kLentReach = 24;  // cells into a healed or filled patch the colours round it are weighed

float eased(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// 3.0.27-beta.48: the makers' filler among a ground's pictures, 1 each
std::vector<uint8_t> blackPictures(const gnd::Ground& g) {
    std::vector<uint8_t> black(g.textures.size(), 0);
    for (size_t t = 0; t < black.size(); ++t) black[t] = outskirts::fillerTexture(g.textures[t]) ? 1 : 0;
    return black;
}
// a top in one of them, black whatever its colour: a chasm of the makers' own (outskirts::pitsOf), a black sea's bed
bool blackTop(const gnd::Ground& g, const gnd::Cell& c, const std::vector<uint8_t>& black) {
    if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return false;
    const int t = g.surfaces[size_t(c.top)].texture;
    return t >= 0 && size_t(t) < black.size() && black[size_t(t)] != 0;
}

// a cell of the merged grid that is one of ours of the makers' filler (tintsOf's `filler`)
bool ourFiller(const nearring::Merged& m, int x, int y, const std::vector<uint8_t>* filler) {
    x -= m.ox, y -= m.oy;
    if (!filler || x < 0 || y < 0 || x >= m.ourWidth || y >= m.ourHeight) return false;
    const size_t at = size_t(y) * size_t(m.ourWidth) + size_t(x);
    return at < filler->size() && (*filler)[at] != 0;
}

class Tints {
public:
    Tints(const nearring::Merged& m, const std::vector<uint8_t>* filler, const groundcolours::Corners* ours,
          const landlight::Field* land)
        : m_(m), ours_(ours), land_(land && land->any() ? land : nullptr), w_(m.g.width), h_(m.g.height) {
        const gnd::Ground& g = m.g;
        const size_t n = w_ > 0 && h_ > 0 ? size_t(w_) * size_t(h_) : 0;
        if (!n || g.cells.size() < n || m.theirs.size() < n || m.owner.size() < n) return;
        kind_.assign(n, kNothing);
        colour_.assign(n * 3, 0.0f);
        black_.assign(n, 0);
        chasm_.assign(n, 0);
        const std::vector<uint8_t> black = blackPictures(g);
        for (size_t i = 0; i < n; ++i) {
            const int32_t top = g.cells[i].top;
            if (top < 0 || (!m.theirs[i] && ourFiller(m, int(i % size_t(w_)), int(i / size_t(w_)), filler))) continue;
            const auto marked = [i](const std::vector<uint8_t>& of) { return i < of.size() && of[i] != 0; };
            // 3.0.27-beta.50: our chasm's way out the ring lays (outskirts::openWays) ours all the same, black;
            // 3.0.27-beta.51: a neighbour's its own chasm's, no lid - by another neighbour's ground too
            const bool pit = m.owner[i] >= -1 && marked(m.pit), ourPit = pit && m.owner[i] < 0;
            const bool lent = !pit && (marked(m.lent) || marked(m.healed) || marked(m.filled) ||
                                       (m.theirs[i] && m.owner[i] < 0));
            kind_[i] = lent ? kLent : m.theirs[i] && !ourPit ? kTheirs : kOurs;
            const uint32_t tint = size_t(top) < g.surfaces.size() ? g.surfaces[size_t(top)].color : 0xFFFFFFFFu;
            for (int k = 0; k < 3; ++k) colour_[i * 3 + size_t(k)] = float((tint >> (16 - 8 * k)) & 0xFFu);
            black_[i] = ourPit || (!lent && blackTop(g, g.cells[i], black)) ? 1 : 0;
            chasm_[i] = black_[i] || pit ? 1 : 0;
        }
        slot_.assign(n, -1);
    }

    std::vector<uint32_t> run() {
        lend();
        between();
        toChasms();
        toOurs();
        std::vector<uint32_t> out(kind_.size(), 0u);
        for (size_t i = 0; i < out.size(); ++i) {
            if (kind_[i] == kNothing) continue;
            out[i] = 0xFF000000u;
            for (int k = 0; k < 3; ++k)
                out[i] |= uint32_t(std::clamp(colour_[i * 3 + size_t(k)], 0.0f, 255.0f) + 0.5f) << (16 - 8 * k);
        }
        return out;
    }

private:
    // a cell a colour is given at: what it is to have, and that less what it has
    struct Given {
        int32_t cell = 0;
        int count = 0;
        float want[3] = {}, change[3] = {};
    };
    using Over = std::function<bool(size_t cell)>;
    using Joined = std::function<bool(size_t a, size_t b)>;  // two cells the same colours are carried over

    // a cell's colour as it is seen over a seam: 3.0.27-beta.48 - a chasm's black
    float seen(size_t cell, size_t k) const { return black_[cell] ? 0.0f : colour_[cell * 3 + k]; }

    // the four cells beside one
    template <class Look>
    void beside(size_t cell, const Look& look) const {
        const int x = int(cell % size_t(w_)), y = int(cell / size_t(w_));
        if (x > 0) look(cell - 1);
        if (x + 1 < w_) look(cell + 1);
        if (y > 0) look(cell - size_t(w_));
        if (y + 1 < h_) look(cell + size_t(w_));
    }

    // the given ones carried over the cells `over` takes, as far as `most` steps' way (1 along, 1.414 across): each
    // one's told to `use` - theirs within `reach` weighed by their nearness (core/seam_carry's), else the nearest's -
    // and how far off it is
    template <class Use>
    void carry(std::vector<Given>& given, int reach, float most, const Over& over, const Joined& joined,
               const Use& use) {
        for (Given& g : given)
            for (int k = 0; k < 3; ++k) g.want[k] /= float(g.count), g.change[k] /= float(g.count);
        const int B = std::max(reach / 2, 1), span = (reach + B - 1) / B, bw = w_ / B + 1, bh = h_ / B + 1;
        std::vector<std::vector<int32_t>> bucket(size_t(bw) * size_t(bh));
        using Way = std::tuple<float, int32_t, int32_t>;  // how far, the cell, the given one it comes from
        std::priority_queue<Way, std::vector<Way>, std::greater<Way>> open;
        std::vector<int32_t> cells;
        std::vector<float> distance;
        std::vector<int32_t> nearest;
        const auto reached = [&](int32_t cell, float d, int32_t from) {
            int32_t& s = slot_[size_t(cell)];
            if (s >= 0 && !(d < distance[size_t(s)])) return;
            if (s < 0) s = int32_t(cells.size()), cells.push_back(cell), distance.push_back(d), nearest.push_back(from);
            distance[size_t(s)] = d, nearest[size_t(s)] = from;
            open.push({d, cell, from});
        };
        for (size_t k = 0; k < given.size(); ++k) {
            const int x = given[k].cell % w_, y = given[k].cell / w_;
            bucket[size_t(y / B) * size_t(bw) + size_t(x / B)].push_back(int32_t(k));
            reached(given[k].cell, 0.0f, int32_t(k));
        }
        while (!open.empty()) {
            const auto [d, cell, from] = open.top();
            open.pop();
            if (d > distance[size_t(slot_[size_t(cell)])]) continue;
            const int x = cell % w_, y = cell / w_;
            for (int ny = std::max(y - 1, 0); ny <= std::min(y + 1, h_ - 1); ++ny)
                for (int nx = std::max(x - 1, 0); nx <= std::min(x + 1, w_ - 1); ++nx) {
                    const size_t to = size_t(ny) * size_t(w_) + size_t(nx);
                    const float next = d + (nx != x && ny != y ? 1.41421356f : 1.0f);
                    if (to == size_t(cell) || !(next < most) || !over(to) || !joined(size_t(cell), to)) continue;
                    reached(int32_t(to), next, from);
                }
        }
        const float reach2 = float(reach) * float(reach);
        for (size_t s = 0; s < cells.size(); ++s) {
            const size_t cell = size_t(cells[s]);
            Given at = given[size_t(nearest[s])];
            const int x = cells[s] % w_, y = cells[s] / w_;
            if (distance[s] > 0.0f) {
                float weights = 0.0f;
                Given sum;
                for (int qy = std::max(y / B - span, 0); qy <= std::min(y / B + span, bh - 1); ++qy)
                    for (int qx = std::max(x / B - span, 0); qx <= std::min(x / B + span, bw - 1); ++qx)
                        for (const int32_t k : bucket[size_t(qy) * size_t(bw) + size_t(qx)]) {
                            const Given& g = given[size_t(k)];
                            const float dx = float(g.cell % w_ - x), dy = float(g.cell / w_ - y);
                            const float q = dx * dx + dy * dy;
                            if (!(q < reach2) || !joined(size_t(g.cell), cell)) continue;
                            const float fade = 1.0f - q / reach2, weight = fade * fade / (q + 0.5f);
                            weights += weight;
                            for (int c = 0; c < 3; ++c)
                                sum.want[c] += weight * g.want[c], sum.change[c] += weight * g.change[c];
                        }
                for (int c = 0; c < 3 && weights > 0.0f; ++c)
                    at.want[c] = sum.want[c] / weights, at.change[c] = sum.change[c] / weights;
            }
            use(cell, distance[s], at);
        }
        for (const int32_t cell : cells) slot_[size_t(cell)] = -1;
    }

    // the cells of a kind beside a healed or filled one, each with its colour to give
    std::vector<Given> besideLent(Kind kind) const {
        std::vector<Given> given;
        for (size_t i = 0; i < kind_.size(); ++i) {
            if (kind_[i] != kind || chasm_[i]) continue;
            bool any = false;
            beside(i, [&](size_t o) { any = any || kind_[o] == kLent; });
            if (!any) continue;
            Given g;
            g.cell = int32_t(i), g.count = 1;
            for (int k = 0; k < 3; ++k) g.want[k] = colour_[i * 3 + size_t(k)];
            given.push_back(g);
        }
        return given;
    }

    // each neighbour's land's usual colour: its cells' mean, the dark ones (outskirts::kDarkMost at the most) left out
    // where it has others; 3 a neighbour, by its number
    std::vector<float> usualOf() const {
        std::vector<double> sum;  // 8 a neighbour: the others' red, green, blue and count, the dark ones' the same
        for (size_t i = 0; i < kind_.size(); ++i) {
            if (kind_[i] != kTheirs || black_[i]) continue;
            const float* c = &colour_[i * 3];
            const bool dark = std::max({c[0], c[1], c[2]}) <= float(outskirts::kDarkMost);
            const size_t at = size_t(m_.owner[i]) * 8 + (dark ? 4 : 0);
            if (sum.size() < at + 8) sum.resize((size_t(m_.owner[i]) + 1) * 8 + 8, 0.0);
            for (size_t k = 0; k < 3; ++k) sum[at + k] += double(c[k]);
            sum[at + 3] += 1.0;
        }
        std::vector<float> usual(sum.size() / 8 * 3, 255.0f);
        for (size_t n = 0; n < sum.size() / 8; ++n) {
            const double* of = &sum[n * 8 + (sum[n * 8 + 3] > 0.0 ? 0 : 4)];
            for (size_t k = 0; k < 3 && of[3] > 0.0; ++k) usual[n * 3 + k] = float(of[k] / of[3]);
        }
        return usual;
    }

    // the healed and filled cells' by the neighbours' cells round their patch, along our edge as if the neighbour began
    // there (eased to ours' from it on, toOurs), and by ours'.
    // 3.0.27-beta.48 (ra_fild07's west, ra_fild10's north: the lids over the makers' open pits black as far as they
    // reached, 24 cells and more, by our ground's edge painted black or by one black cell of a neighbour's at their
    // end): each colour goes over to its land's usual one within kTintReach cells of it - ours' to the map's mean, as
    // the land's own past the ground (groundcolours::easedTint) -, a neighbour's to ours' from as far on, by kLentReach
    // 3.0.27-beta.62 (F150): the land's own by the place (land_), under the water the mean as before
    void lend() {
        const float kNever = std::numeric_limits<float>::infinity();
        const Over lent = [this](size_t c) { return kind_[c] == kLent; };
        const Joined any = [](size_t, size_t) { return true; };
        std::vector<float> off(kind_.size(), kNever);  // the nearest of the neighbours' cells
        const std::vector<float> usual = usualOf();
        std::vector<Given> given = besideLent(kTheirs);
        for (Given& g : given)
            for (int k = 0; k < 3; ++k) {
                const float has = g.want[k];
                g.want[k] = usual[size_t(m_.owner[size_t(g.cell)]) * 3 + size_t(k)], g.change[k] = has - g.want[k];
            }
        carry(given, kLentReach, kNever, lent, any, [this, &off](size_t cell, float d, const Given& at) {
            if (!(d > 0.0f)) return;
            off[cell] = d;
            const float left = 1.0f - eased(d / float(kTintReach));
            for (int k = 0; k < 3; ++k) colour_[cell * 3 + size_t(k)] = at.want[k] + at.change[k] * left;
        });
        given = besideLent(kOurs);
        carry(given, kLentReach, kNever, lent, any, [this, &off](size_t cell, float d, const Given& at) {
            const float part = eased((off[cell] - float(kTintReach)) / float(kLentReach - kTintReach));
            if (!(d > 0.0f) || !(part > 0.0f)) return;
            float mean[3] = {};
            if (ours_) {
                const float* h = m_.g.cells[cell].h;  // up is -y: under the water greater; no water (NaN): none
                const bool under = 0.25f * (h[0] + h[1] + h[2] + h[3]) > ours_->waterLevel;
                for (int k = 0; k < 3; ++k)
                    mean[k] = float(((under ? ours_->meanUnder : ours_->mean) >> (16 - 8 * k)) & 0xFFu);
                if (land_ && !under) {
                    const int x = int(cell % size_t(w_)) - m_.ox, y = int(cell / size_t(w_)) - m_.oy;
                    const landlight::Look look = land_->at(float(x) + 0.5f, float(y) + 0.5f);
                    for (int k = 0; k < 3; ++k) mean[k] = look.tint[k] * 255.0f;
                }
            }
            const float gone = ours_ ? eased(d / float(kTintReach)) : 0.0f;
            for (int k = 0; k < 3; ++k) {
                const float to = at.want[k] + (mean[k] - at.want[k]) * gone;
                float& has = colour_[cell * 3 + size_t(k)];
                has += (to - has) * part;
            }
        });
    }

    // each cell's by its seam's within kTintReach, less the farther, never past the colour it is eased to
    void ease(std::vector<Given>& given, const Over& over, const Joined& joined) {
        carry(given, kTintReach, float(kTintReach), over, joined, [this](size_t cell, float off, const Given& at) {
            const float t = 1.0f - eased(off / float(kTintReach));
            for (int k = 0; k < 3; ++k) {
                float& has = colour_[cell * 3 + size_t(k)];
                const float room = at.want[k] - has, by = at.change[k] * t;
                has += by > 0.0f ? std::clamp(room, 0.0f, by) : std::clamp(room, by, 0.0f);
            }
        });
    }

    void between() {  // two neighbours' to the middle of the two
        std::vector<Given> given;
        for (size_t i = 0; i < kind_.size(); ++i) {
            if (kind_[i] != kTheirs || chasm_[i]) continue;
            Given g;
            g.cell = int32_t(i);
            beside(i, [&](size_t o) {
                if (kind_[o] != kTheirs || chasm_[o] || m_.owner[o] == m_.owner[i]) return;
                ++g.count;
                for (size_t k = 0; k < 3; ++k) {
                    const float has = colour_[i * 3 + k], other = colour_[o * 3 + k];
                    g.want[k] += 0.5f * (has + other), g.change[k] += 0.5f * (other - has);
                }
            });
            if (g.count) given.push_back(g);
        }
        ease(given, [this](size_t c) { return kind_[c] == kTheirs && !chasm_[c]; },
             [this](size_t a, size_t b) { return m_.owner[a] == m_.owner[b]; });
    }

    // 3.0.27-beta.49: a neighbour's and the healed ones by another neighbour's chasm: to its black whole - it has no
    // colour to meet halfway with. Those by another's ground stay (a few cells of a chasm do not darken as far as a
    // wide one); over the healed and the gaps between both. 3.0.27-beta.51 (lhz_fild02's by ein_fild03's lids: black,
    // half and white within two cells): a chasm black by its cells' colour alone too
    void toChasms() {
        std::vector<Given> given;
        bool any = false;
        for (size_t i = 0; i < kind_.size(); ++i) {
            if (kind_[i] < kTheirs || chasm_[i]) continue;
            bool seam = false, chasm = false;
            beside(i, [&](size_t o) {
                const bool other = kind_[o] == kTheirs && m_.owner[o] != m_.owner[i];
                seam = seam || other, chasm = chasm || (other && chasm_[o]);
            });
            if (!seam) continue;
            Given g;
            g.cell = int32_t(i), g.count = 1;
            for (size_t k = 0; k < 3; ++k) g.want[k] = colour_[i * 3 + k];
            for (size_t k = 0; k < 3 && chasm; ++k) g.change[k] = -g.want[k], g.want[k] = 0.0f;
            given.push_back(g), any = any || chasm;
        }
        if (!any) return;
        ease(given, [this](size_t c) { return kind_[c] >= kTheirs && !chasm_[c]; }, [this](size_t a, size_t b) {
            return m_.owner[a] == m_.owner[b] || m_.owner[a] < 0 || m_.owner[b] < 0;
        });
    }

    void toOurs() {
        std::vector<Given> given;
        for (size_t i = 0; i < kind_.size(); ++i) {
            if (kind_[i] < kTheirs || black_[i]) continue;
            Given g;
            g.cell = int32_t(i);
            beside(i, [&](size_t o) {
                if (kind_[o] != kOurs) return;
                ++g.count;
                for (size_t k = 0; k < 3; ++k)
                    g.want[k] += seen(o, k), g.change[k] += seen(o, k) - colour_[i * 3 + k];
            });
            if (g.count) given.push_back(g);
        }
        ease(given, [this](size_t c) { return kind_[c] >= kTheirs && !black_[c]; },
             [](size_t, size_t) { return true; });
    }

    const nearring::Merged& m_;
    const groundcolours::Corners* ours_;
    const landlight::Field* land_;
    int w_ = 0, h_ = 0;
    std::vector<uint8_t> kind_, black_;  // black_: ours or theirs in a black picture
    std::vector<uint8_t> chasm_;         // 3.0.27-beta.51: those and a neighbour's pit's cells (black by their colour)
    std::vector<float> colour_;  // red, green, blue a cell
    std::vector<int32_t> slot_;  // a cell's place in carry()'s lists, -1 none
};

}  // namespace

std::vector<uint32_t> tintsOf(const nearring::Merged& m, const std::vector<uint8_t>* filler,
                              const groundcolours::Corners* ours, const landlight::Field* land) {
    return Tints(m, filler, ours, land).run();
}

Ring::Ring(const nearring::Merged& m, const gnd::Ground& ring, const groundcolours::Corners* ours,
           const terrain::Sun& sun, std::function<float(int, int)> seaAt, const std::vector<uint8_t>* filler,
           const landlight::Field* land)
    : Ring(m, ring, ours, sun, std::move(seaAt), tintsOf(m, filler, ours, land)) {}

Ring::Ring(const nearring::Merged& m, const gnd::Ground& ring, const groundcolours::Corners* ours,
           const terrain::Sun& sun, std::function<float(int, int)> seaAt, std::vector<uint32_t> tints)
    : m_(m), ring_(ring), ours_(ours), sun_(sun), seaAt_(std::move(seaAt)), tints_(std::move(tints)) {
    if (ours_ && ours_->land.size() != size_t(m.ourWidth + 1) * size_t(m.ourHeight + 1)) ours_ = nullptr;
    const std::vector<uint8_t> black = blackPictures(m.g);
    black_.assign(tints_.size(), 0);
    for (size_t i = 0; i < black_.size(); ++i) black_[i] = tints_[i] && blackTop(m.g, m.g.cells[i], black) ? 1 : 0;
}

uint32_t Ring::tintAt(int gx, int gy, long mouth) const {
    static const int kRound[4][2] = {{0, 0}, {-1, 0}, {0, -1}, {-1, -1}};  // the cell it is the first corner of first
    const gnd::Ground& g = m_.g;
    size_t round[4];
    int count = 0;
    for (const auto& r : kRound) {
        const int x = gx + r[0], y = gy + r[1];
        if (x < 0 || y < 0 || x >= g.width || y >= g.height) continue;
        const size_t cell = size_t(y) * size_t(g.width) + size_t(x);
        if (cell >= tints_.size() || !tints_[cell]) continue;
        // 3.0.27-beta.49 (yuno_fild04's north): a chasm's cell given our ground's picture by its own map's lit ground -
        // none of that one's light over it (its ground black by colour goes over to ours' as they do: hu_fild02's west)
        const size_t top = size_t(g.cells[cell].top);
        if (mouth >= 0 && m_.owner[cell] == m_.owner[size_t(mouth)] && !m_.pit[cell] &&
            (top >= g.surfaces.size() || (g.surfaces[top].color & 0xFFFFFFu)))
            continue;
        round[count++] = cell;
    }
    if (!count) return 0xFFFFFFFFu;
    // 3.0.27-beta.49: by a chasm in the makers' black picture that black, not its cells' colour (white) - on a seam and
    // where the chasm's own goes on in another picture (black by colour, nearring::lightMouths's); a neighbour's ground
    // by its own chasm as the game has it
    for (int a = 0; a < count; ++a)
        for (int b = 0; b < count && black_[round[a]]; ++b) {
            const size_t other = round[b];
            if (black_[other]) continue;
            if (m_.owner[round[a]] != m_.owner[other] || (other < m_.pit.size() && m_.pit[other])) return 0xFF000000u;
        }
    return tints_[round[0]];
}

// the place's corner of our map where our own ground stands at that height, -1 none
long Ring::ourCorner(const terrain::Place& at) const {
    const int x = at.x - m_.ox, y = at.y - m_.oy;
    if (!ours_ || x < 0 || y < 0 || x > m_.ourWidth || y > m_.ourHeight) return -1;
    const long corner = long(y) * long(m_.ourWidth + 1) + long(x);
    return std::fabs(ours_->at[size_t(corner)] - at.h) <= nearring::kStepLeast ? corner : -1;
}

uint32_t Ring::shaded(uint32_t colour, const terrain::Place& at) const {
    const float level = seaAt_ ? seaAt_(at.x, at.y) : std::nanf("");
    if (!std::isfinite(level) || !(at.h > level)) return colour;  // up is -y: under it
    const float shade = outskirts::bedShade(at.h - level);
    uint32_t out = colour & 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8)
        out |= uint32_t(float((colour >> shift) & 0xFFu) * shade + 0.5f) << shift;
    return out;
}

// the cell at (x, y) if it is one given our ground's picture (Merged::mouth), -1 any other
long Ring::mouthAt(int x, int y) const {
    const size_t cell = size_t(y) * size_t(m_.g.width) + size_t(x);
    return cell < m_.mouth.size() && cell < m_.pit.size() && m_.mouth[cell] ? long(cell) : -1;
}

uint32_t Ring::tint(int x, int y, int corner) const {
    const terrain::Place at = terrain::placeOf(ring_, x, y, terrain::Face::Top, corner);
    const long our = ourCorner(at);
    return our >= 0 ? ours_->tint[size_t(our)] : shaded(tintAt(at.x, at.y, mouthAt(x, y)), at);
}

uint32_t Ring::of(int x, int y, terrain::Face face, int corner) const {
    const terrain::Place at = terrain::placeOf(ring_, x, y, face, corner);
    float into[3];
    if (face == terrain::Face::Top) {
        if (const long our = ourCorner(at); our >= 0) return ours_->land[size_t(our)];
        groundcolours::normalOf(ring_, x, y, corner, nearring::kStepLeast, into);
    } else {  // across it into its higher side (terrain::wallLight)
        const bool right = face == terrain::Face::Right;
        const float own = ring_.cells[size_t(y) * size_t(ring_.width) + size_t(x)].h[2];
        const float next = ring_.cells[size_t(y + (right ? 0 : 1)) * size_t(ring_.width) + size_t(x + (right ? 1 : 0))]
                               .h[0];
        const float way = next <= own ? 1.0f : -1.0f;
        into[0] = right ? way : 0.0f, into[1] = 0.0f, into[2] = right ? 0.0f : way;
    }
    const long mouth = face == terrain::Face::Top ? mouthAt(x, y) : -1;
    return shaded(terrain::lit(tintAt(at.x, at.y, mouth), sun_, into), at);
}

std::vector<float> hillNormals(const nearring::Merged& m, std::vector<float>& own) {
    std::vector<float> all = own_ground::cornerNormals(m.g);
    const size_t row = size_t(std::max(m.ourWidth, 0) + 1), rows = size_t(std::max(m.ourHeight, 0) + 1);
    const size_t wide = size_t(std::max(m.g.width, 0) + 1);
    if (own.size() != row * rows * 3 || (size_t(m.oy) + rows) * wide * 3 > all.size()) return all;
    for (size_t j = 0; j < rows; ++j)
        std::copy_n(&all[((size_t(m.oy) + j) * wide + size_t(m.ox)) * 3], row * 3, &own[j * row * 3]);
    return all;
}

void giveNormals(terrain::Mesh& mesh, const nearring::Merged& m, const std::vector<float>& normals,
                 const parallel::For& run) {
    const int w = m.g.width, h = m.g.height;
    if (w <= 0 || h <= 0 || m.g.zoom <= 0.0f || normals.size() < size_t(w + 1) * size_t(h + 1) * 3) return;
    parallel::inRuns(run, mesh.vertices.size(), 16384, [&](size_t k, size_t end) {
        for (; k < end; ++k) {
            terrain::Vertex& v = mesh.vertices[k];
            if (terrain::isWall(v)) continue;
            const int x = std::clamp(int(std::lround(v.pos[0] / m.g.zoom + 0.5f * float(w))), 0, w);
            const int y = std::clamp(int(std::lround(v.pos[2] / m.g.zoom + 0.5f * float(h))), 0, h);
            std::copy_n(&normals[(size_t(y) * size_t(w + 1) + size_t(x)) * 3], 3, v.normal);
        }
    });
}

Rim::Rim(const nearring::Merged& m, const gnd::Ground& ring, const Ring& colours, const std::vector<float>* normals,
         const std::vector<uint8_t>* filler) {
    const int w = ring.width, h = ring.height;
    if (w <= 0 || h <= 0 || ring.cells.size() < size_t(w) * size_t(h)) return;
    const std::vector<uint8_t> black = blackPictures(ring);
    // the cells the land past the ring lies on, the merged grid and one round it
    std::vector<uint8_t> open(size_t(w + 2) * size_t(h + 2), 0);
    for (int y = -1; y <= h; ++y)
        for (int x = -1; x <= w; ++x) {
            const bool ours = x >= m.ox && y >= m.oy && x < m.ox + m.ourWidth && y < m.oy + m.ourHeight;
            const bool ground = ours && m.has(x, y) && !ourFiller(m, x, y, filler);  // 3.0.27-beta.48: not the filler
            open[size_t(y + 1) * size_t(w + 2) + size_t(x + 1)] = !m.covers(x, y) && !ground ? 1 : 0;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const gnd::Cell& c = ring.cells[size_t(y) * size_t(w) + size_t(x)];
            if (c.top < 0 || m.hangs(x, y)) continue;  // 3.0.27-beta.58: no land begins in a hung map
            for (int k = 0; k < 4; ++k) {
                const int gx = x + (k & 1), gy = y + (k >> 1);  // the four cells at it: from (gx - 1, gy - 1) on
                const uint8_t* cell = &open[size_t(gy) * size_t(w + 2) + size_t(gx)];
                if (!cell[0] && !cell[1] && !cell[w + 2] && !cell[w + 3]) continue;
                Corner at{gx - m.ox, gy - m.oy, c.h[k], {}};
                at.is.tint = colours.tint(x, y, k), at.is.colour = colours.of(x, y, terrain::Face::Top, k);
                if (blackTop(ring, c, black)) at.is.tint = at.is.colour = 0xFF000000u;  // 3.0.27-beta.48
                const size_t normal = (size_t(gy) * size_t(w + 1) + size_t(gx)) * 3;
                if (normals && normal + 3 <= normals->size()) std::copy_n(&(*normals)[normal], 3, at.is.normal);
                corners_.push_back(at);
            }
        }
    std::sort(corners_.begin(), corners_.end(), [](const Corner& a, const Corner& b) {
        return std::tie(a.y, a.x, a.h, a.is.colour) < std::tie(b.y, b.x, b.h, b.is.colour);
    });
}

bool Rim::at(int x, int y, float height, outskirts::RingCorner& out) const {
    const auto before = [](const Corner& c, const std::pair<int, int>& p) {
        return std::tie(c.y, c.x) < std::tie(p.second, p.first);
    };
    float least = kRimReach;
    bool any = false;
    for (auto it = std::lower_bound(corners_.begin(), corners_.end(), std::make_pair(x, y), before);
         it != corners_.end() && it->x == x && it->y == y; ++it) {
        const float off = std::fabs(it->h - height);
        if (any ? !(off < least) : !(off <= least)) continue;
        least = off, any = true;
        out = it->is;
    }
    return any;
}

}  // namespace uagfx::ringcolour
