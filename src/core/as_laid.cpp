#include "core/as_laid.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>
#include <utility>

namespace uagfx::aslaid {
namespace {

constexpr int kWays[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};  // way ^ 2: the one back
constexpr float kSteep = 6.0f;           // a cell with its corners further apart in height: no level ground
constexpr float kFalls[3] = {1.66f, 7.31f, 18.6f};  // a cell's fall along an axis: under the first none
constexpr int kLies = 49;                // three of a kind down and up along either axis
constexpr float kFew = 40.0f;            // what fewer cells say counts little: a tile's, those round a place, a lie's
constexpr float kAny = 0.5f;             // for each of a tile's cells so many more that lie as all the map's do
constexpr int kSquare = 8, kRound = 2;   // near by: a square of so many cells, so many squares round it
constexpr float kTurned = 4.0f;          // what lies beside a tile turned another way counts for so many of its own
constexpr float kIts = 1.0f;             // and what lies beside its picture for so many of these
constexpr float kKeep = 2.0f;            // a picture that lies beside it is so much likelier than a new one
constexpr float kOutOfOrder = 0.01f;     // two parts of one picture side by side as they never laid them
constexpr int kSweeps = 16;              // each cell by all four beside it again, at most
constexpr float kDiesOut = 16.0f;        // cells past the ring its edge's slopes go on, less and less

struct Hash {
    template <class T, size_t N>
    size_t operator()(const std::array<T, N>& key) const {
        uint64_t h = 1469598103934665603ull;  // FNV-1a, a number at a time
        for (const T v : key) h = (h ^ uint32_t(v)) * 1099511628211ull;
        return size_t(h ^ (h >> 29));
    }
};

using Part = std::array<int16_t, 9>;  // a picture and its corners' places in it, in 256ths
Part partOf(const gnd::Surface& s) {
    Part out{};
    out[0] = s.texture;
    for (size_t k = 0; k < 4; ++k) {
        out[1 + k] = int16_t(std::lround(s.u[k] * 256.0f));
        out[5 + k] = int16_t(std::lround(s.v[k] * 256.0f));
    }
    return out;
}

bool levelOf(const float h[4]) {
    const auto [low, high] = std::minmax_element(h, h + 4);
    return *high - *low <= kSteep;
}
int lieOf(const float h[4]) {
    const auto kind = [](float fall) {
        int steps = 0;
        for (const float least : kFalls) steps += std::fabs(fall) >= least ? 1 : 0;
        return 3 + (fall < 0.0f ? -steps : steps);
    };
    return kind(0.5f * (h[2] + h[3] - h[0] - h[1])) * 7 + kind(0.5f * (h[1] + h[3] - h[0] - h[2]));
}

// the eight turns of a square: mirrored along x with q & 1, along y with q & 2, then its axes changed with q & 4
int cornerOf(int q, int corner) {  // where a corner of the turned one was
    const int x = (corner ^ q) & 1, y = ((corner ^ q) >> 1) & 1;
    return q & 4 ? x * 2 + y : y * 2 + x;
}
int wayOf(int q, int way) {  // which way of the turned one its own way is
    const int turned = q & 4 ? way ^ 1 : way;  // east and north, west and south
    return q & (turned & 1 ? 2 : 1) ? turned ^ 2 : turned;
}
int backOf(int q) {  // the turn that undoes it: a quarter of a turn the other way round, any other itself
    return q == 5 || q == 6 ? q ^ 3 : q;
}

}  // namespace

Work::Work(const gnd::Ground& g, int x0, int y0, int x1, int y1, const std::function<bool(size_t cell)>& theirs)
    : x0_(x0), y0_(y0), wide_(x1 - x0), high_(y1 - y0) {
    const size_t n = size_t(wide_) * size_t(high_);
    of_.assign(n, -1), level_.assign(n, 0);
    std::unordered_map<Part, int32_t, Hash> parts;
    std::vector<int32_t> known(g.surfaces.size(), -1);  // a surface's tile
    const auto cellOf = [&](size_t i) {
        return size_t(y0 + int(i) / wide_) * size_t(g.width) + size_t(x0 + int(i) % wide_);
    };
    for (size_t i = 0; i < n; ++i) {
        const size_t cell = cellOf(i);
        const int32_t top = g.cells[cell].top;
        if (top < 0 || size_t(top) >= g.surfaces.size() || !theirs(cell)) continue;
        int32_t& tile = known[size_t(top)];
        if (tile < 0) {
            const auto [it, first] = parts.try_emplace(partOf(g.surfaces[size_t(top)]), int32_t(tiles_.size()));
            if (first) tiles_.push_back(top);
            tile = it->second;
        }
        of_[i] = tile;
    }
    first_.assign(tiles_.size() + 1, 0);
    for (const int32_t tile : of_)
        if (tile >= 0) ++first_[size_t(tile) + 1];
    for (size_t t = 0; t < tiles_.size(); ++t) first_[t + 1] += first_[t];
    cells_.resize(first_.back());

    std::unordered_map<int32_t, int32_t> pictures;  // the ground's numbers
    for (const int32_t top : tiles_)
        pictures_.push_back(
            pictures.try_emplace(g.surfaces[size_t(top)].texture, int32_t(pictures.size())).first->second);
    images_.assign(tiles_.size() * 8, -1);
    for (size_t t = 0; t < tiles_.size(); ++t) {
        const Part own = partOf(g.surfaces[size_t(tiles_[t])]);
        for (int q = 0; q < 8; ++q) {
            Part turned = own;
            for (int k = 0; k < 4; ++k)
                turned[size_t(1 + k)] = own[size_t(1 + cornerOf(q, k))],
                turned[size_t(5 + k)] = own[size_t(5 + cornerOf(q, k))];
            if (const auto it = parts.find(turned); it != parts.end()) images_[t * 8 + size_t(q)] = it->second;
        }
    }
    across_ = (wide_ + kSquare - 1) / kSquare, down_ = (high_ + kSquare - 1) / kSquare;
    all_.assign(pictures.size(), 0), here_.assign(size_t(across_) * size_t(down_) * all_.size(), 0);
    lies_.assign(tiles_.size() * size_t(kLies), 0.0f), lying_.assign(size_t(kLies), 0.0f);
    std::vector<uint32_t> next(first_.begin(), first_.end() - 1);
    for (size_t i = 0; i < n; ++i) {
        if (of_[i] < 0) continue;
        const size_t tile = size_t(of_[i]), picture = size_t(pictures_[tile]);
        const float* h = g.cells[cellOf(i)].h;
        const size_t lie = size_t(lieOf(h));
        cells_[next[tile]++] = uint32_t(i);
        lies_[tile * size_t(kLies) + lie] += 1.0f, lying_[lie] += 1.0f;
        level_[i] = levelOf(h) ? 1 : 0;
        const size_t square = i / size_t(wide_) / kSquare * size_t(across_) + i % size_t(wide_) / kSquare;
        ++here_[square * all_.size() + picture], ++all_[picture];
    }
    beside_.resize(tiles_.size() * 8), turned_.resize(tiles_.size() * 4), besideIts_.resize(all_.size() * 4);
    times_.assign(tiles_.size(), 0.0f);
    round_.resize(size_t(across_) * size_t(down_));
}

int32_t Work::at(int x, int y) const {
    x -= x0_, y -= y0_;
    return x < 0 || y < 0 || x >= wide_ || y >= high_ ? -1 : of_[size_t(y) * size_t(wide_) + size_t(x)];
}

void Work::add(Beside& to, int32_t tile, float times) const {
    if (times_[size_t(tile)] == 0.0f) to.next.push_back({tile, 0.0f});
    times_[size_t(tile)] += times, to.all += times;
}
const Work::Beside& Work::done(Beside& out) const {
    for (Next& n : out.next) std::swap(n.times, times_[size_t(n.tile)]);
    out.told = true;
    return out;
}

const Work::Beside& Work::beside(int32_t tile, int way, bool level) const {
    Beside& out = beside_[size_t(tile) * 8 + size_t(way) * 2 + (level ? 1 : 0)];
    if (out.told) return out;
    for (uint32_t k = first_[size_t(tile)]; k < first_[size_t(tile) + 1]; ++k) {
        const int x = int(cells_[k]) % wide_ + kWays[way][0], y = int(cells_[k]) / wide_ + kWays[way][1];
        if (x < 0 || y < 0 || x >= wide_ || y >= high_) continue;
        const size_t i = size_t(y) * size_t(wide_) + size_t(x);
        if (of_[i] >= 0 && (!level || level_[i])) add(out, of_[i], 1.0f);
    }
    return done(out);
}

const Work::Beside& Work::turned(int32_t tile, int way) const {
    Beside& out = turned_[size_t(tile) * 4 + size_t(way)];
    if (out.told) return out;
    std::array<const Beside*, 8> all{};
    for (int q = 0; q < 8; ++q)
        if (const int32_t image = images_[size_t(tile) * 8 + size_t(q)]; image >= 0)
            all[size_t(q)] = &beside(image, wayOf(q, way), false);
    for (int q = 0; q < 8; ++q)
        for (size_t k = 0; all[size_t(q)] && k < all[size_t(q)]->next.size(); ++k) {
            const Next& n = all[size_t(q)]->next[k];
            const int32_t back = images_[size_t(n.tile) * 8 + size_t(backOf(q))];
            if (back >= 0) add(out, back, n.times);
        }
    return done(out);
}

const Work::Beside& Work::besideIts(int32_t tile, int way) const {
    const int32_t picture = pictures_[size_t(tile)];
    Beside& out = besideIts_[size_t(picture) * 4 + size_t(way)];
    if (out.told) return out;
    std::vector<const Beside*> all;
    for (size_t t = 0; t < tiles_.size(); ++t)
        if (pictures_[t] == picture) all.push_back(&beside(int32_t(t), way, false));
    for (const Beside* b : all)
        for (const Next& n : b->next) add(out, n.tile, n.times);
    return done(out);
}

// one with slopes there and no level ground (a cliff's middle) says nothing of level ground, one with nothing there at
// all (the last by their black) says what it does turned
bool Work::tells(int32_t tile, int way, bool level) const {
    if (!beside(tile, way, level).next.empty()) return true;
    return beside(tile, way, false).next.empty() && !turned(tile, way).next.empty();
}

const std::vector<float>& Work::round(int32_t square) const {
    std::vector<float>& out = round_[size_t(square)];
    if (!out.empty()) return out;
    out.assign(all_.size(), 0.0f);
    float cells = 0.0f;
    const int x = square % across_, y = square / across_;
    for (int r = std::max(y - kRound, 0); r <= std::min(y + kRound, down_ - 1); ++r)
        for (int c = std::max(x - kRound, 0); c <= std::min(x + kRound, across_ - 1); ++c)
            for (size_t p = 0; p < all_.size(); ++p) {
                const float n = float(here_[size_t(r * across_ + c) * all_.size() + p]);
                out[p] += n, cells += n;
            }
    for (size_t p = 0; p < all_.size(); ++p) {
        const float whole = float(all_[p]) / float(cells_.size());
        // its root: what lies beside it tells a part of the same, and must not lose to the most of a town near by
        out[p] = std::sqrt((out[p] + kFew * whole) / (cells + kFew) / whole);
    }
    return out;
}

// the cells asked, laid one after another
class Work::Laying {
public:
    Laying(const Work& work, const std::vector<Ask>& asks);
    std::vector<int32_t> tiles;  // a cell's each, -1 none

private:
    struct Cell {
        // what lies beside it each way: a tile of theirs, -2 - the number of another cell asked, or -1 neither
        std::array<int32_t, 4> by{};
        int32_t square = 0, lie = 0;
        bool level = false;
    };
    struct One {  // a tile that may lie there
        int32_t tile = 0;
        std::array<float, 4> times{};  // it does beside what lies each way
    };
    void layers();
    void sweep();
    int32_t best(const Cell& c);
    int32_t score(const std::array<int32_t, 4>& by, const Cell& c);

    const Work& work_;
    std::vector<Cell> cells_;
    std::vector<uint32_t> order_;  // as they were laid
    std::unordered_map<std::array<int32_t, 5>, int32_t, Hash> scored_;
    // score's, kept from call to call
    std::vector<int32_t> slot_;
    std::vector<One> ones_;
    std::vector<float> pictures_;
};

Work::Laying::Laying(const Work& work, const std::vector<Ask>& asks)
    : tiles(asks.size(), -1), work_(work), cells_(asks.size()), slot_(work.tiles_.size(), -1) {
    int x0 = asks[0].x, y0 = asks[0].y, x1 = x0, y1 = y0;
    for (const Ask& a : asks)
        x0 = std::min(x0, a.x), y0 = std::min(y0, a.y), x1 = std::max(x1, a.x), y1 = std::max(y1, a.y);
    const size_t wide = size_t(x1 - x0) + 3;  // a cell more round them
    std::vector<int32_t> number(wide * (size_t(y1 - y0) + 3), -1);
    const auto place = [&](int x, int y) { return size_t(y - y0 + 1) * wide + size_t(x - x0 + 1); };
    for (size_t k = 0; k < asks.size(); ++k) number[place(asks[k].x, asks[k].y)] = int32_t(k);
    for (size_t k = 0; k < asks.size(); ++k) {
        const Ask& a = asks[k];
        Cell& c = cells_[k];
        for (size_t way = 0; way < 4; ++way) {
            const int x = a.x + kWays[way][0], y = a.y + kWays[way][1];
            const int32_t tile = work.at(x, y), other = number[place(x, y)];
            c.by[way] = tile >= 0 ? tile : other >= 0 ? -2 - other : -1;
        }
        c.level = levelOf(a.h), c.lie = lieOf(a.h);
        c.square = std::clamp((a.y - work.y0_) / kSquare, 0, work.down_ - 1) * work.across_ +
                   std::clamp((a.x - work.x0_) / kSquare, 0, work.across_ - 1);
    }
    layers();
    for (size_t k = 0; k < cells_.size(); ++k)  // no level ground of theirs beside what they have here: by any of it
        if (tiles[k] < 0) cells_[k].level = false;
    layers();
    sweep();
}

// the cells with none yet out from what lies there already, each layer by the ones before it alone: one laid by the
// next in its own would carry a corner's picture along the whole edge
void Work::Laying::layers() {
    std::vector<uint32_t> layer, next;
    std::vector<uint8_t> listed(cells_.size(), 0);
    const auto laid = [this](int32_t by) { return by >= 0 || (by < -1 && tiles[size_t(-2 - by)] >= 0); };
    for (uint32_t k = 0; k < cells_.size(); ++k)
        if (tiles[k] < 0 && std::any_of(cells_[k].by.begin(), cells_[k].by.end(), laid)) layer.push_back(k);
    std::vector<int32_t> found;
    for (; !layer.empty(); layer.swap(next)) {
        found.clear(), next.clear();
        for (const uint32_t k : layer) found.push_back(best(cells_[k])), listed[k] = 0;
        for (size_t q = 0; q < layer.size(); ++q) tiles[layer[q]] = found[q];
        for (size_t q = 0; q < layer.size(); ++q) {
            if (found[q] < 0) continue;
            order_.push_back(layer[q]);
            for (const int32_t by : cells_[layer[q]].by) {
                const size_t to = by < -1 ? size_t(-2 - by) : cells_.size();
                if (to < cells_.size() && tiles[to] < 0 && !listed[to]) listed[to] = 1, next.push_back(uint32_t(to));
            }
        }
    }
}

// each by all that lies round it now, again where that changed
void Work::Laying::sweep() {
    std::vector<uint8_t> again(cells_.size(), 1);
    for (int sweep = 0; sweep < kSweeps; ++sweep) {
        bool changed = false;
        for (const uint32_t k : order_) {
            if (!again[k]) continue;
            again[k] = 0;
            const int32_t tile = best(cells_[k]);
            if (tile < 0 || tile == tiles[k]) continue;  // none by those come round it since: as it was
            tiles[k] = tile, changed = true;
            for (const int32_t by : cells_[k].by)
                if (by < -1) again[size_t(-2 - by)] = 1;
        }
        if (!changed) break;
    }
}

// the tile that lies best at a cell by what lies beside it: -1 with nothing there that says
int32_t Work::Laying::best(const Cell& c) {
    std::array<int32_t, 5> here{};  // a tile each way; one that does not say: -2 - its picture
    bool any = false;
    for (size_t way = 0; way < 4; ++way) {
        const int32_t tile = c.by[way] < -1 ? tiles[size_t(-2 - c.by[way])] : c.by[way];
        const bool tells = tile >= 0 && work_.tells(tile, int(way) ^ 2, c.level);
        here[way] = tile < 0 || tells ? tile : -2 - work_.pictures_[size_t(tile)];
        any = any || tells;
    }
    if (!any) return -1;
    here[4] = (c.square * kLies + c.lie) * 2 + (c.level ? 1 : 0);
    const auto [it, first] = scored_.try_emplace(here, -1);
    if (first) it->second = score({here[0], here[1], here[2], here[3]}, c);
    return it->second;
}

int32_t Work::Laying::score(const std::array<int32_t, 4>& by, const Cell& c) {
    ones_.clear();
    const auto add = [this](const Beside& b, size_t way, float weight) {
        for (const Next& n : b.next) {
            int32_t& slot = slot_[size_t(n.tile)];
            if (slot < 0) slot = int32_t(ones_.size()), ones_.push_back({n.tile, {}});
            ones_[size_t(slot)].times[way] += n.times * weight;
        }
    };
    for (size_t way = 0; way < 4; ++way) {
        if (by[way] < 0) continue;
        // what they have beside it. A rare one says what the rest of its kind do: kTurned places more, shared as what
        // they have beside it turned another way is; few of these too: one of them as what they have beside any part
        // of its picture
        const Beside& own = work_.beside(by[way], int(way) ^ 2, c.level);
        add(own, way, 1.0f);
        if (own.all >= kFew) continue;
        const Beside& turned = work_.turned(by[way], int(way) ^ 2);
        const float each = kTurned / (turned.all + kIts);
        add(turned, way, each);
        if (turned.all >= kFew) continue;
        const Beside& its = work_.besideIts(by[way], int(way) ^ 2);
        add(its, way, each * kIts / std::max(its.all, 1.0f));
    }
    // how likely it is there: by how many there are, near by too, by how many of them lie so, and by each of these,
    // as if none of that told of the rest - with kFew cells more to each that are as all the map's are, and kAny for
    // each that lie as those do: the slopes here are not all of their making. One that few of the map's cells lie on
    // says little, a new one the same of all
    const float all = float(work_.cells_.size()), lying = work_.lying_[size_t(c.lie)];
    const float told = lying / (lying + kFew), so = kAny * (lying + 1.0f) / (all + float(kLies));
    const std::vector<float>& round = work_.round(c.square);
    float few[4] = {};
    for (size_t way = 0; way < 4; ++way)
        if (by[way] >= 0) few[way] = kFew * float(work_.cellsOf(by[way])) / all;
    const auto likely = [&](const One& o, bool part) {
        const float cells = float(work_.cellsOf(o.tile)), each = 1.0f / (cells + kFew);
        const int32_t picture = work_.pictures_[size_t(o.tile)];
        float out = (told * work_.lies_[size_t(o.tile) * size_t(kLies) + size_t(c.lie)] + so * (cells + kFew)) *
                    round[size_t(picture)];
        for (size_t way = 0; way < 4; ++way) {
            if (by[way] < 0) continue;
            const bool ofOne = part && work_.pictures_[size_t(by[way])] == picture;
            out *= (o.times[way] + (ofOne ? kOutOfOrder * few[way] : few[way])) * each;
        }
        return out;
    };
    // the picture first: one laid in any of its parts would lose to a rarer one that has a single part
    pictures_.assign(work_.all_.size(), 0.0f);
    for (const One& o : ones_)
        slot_[size_t(o.tile)] = -1, pictures_[size_t(work_.pictures_[size_t(o.tile)])] += likely(o, false);
    for (const int32_t b : by)
        if (b != -1) pictures_[size_t(b < 0 ? -2 - b : work_.pictures_[size_t(b)])] *= kKeep;
    const int32_t picture = int32_t(std::max_element(pictures_.begin(), pictures_.end()) - pictures_.begin());
    int32_t found = -1;
    float most = 0.0f;
    for (const One& o : ones_) {
        if (work_.pictures_[size_t(o.tile)] != picture) continue;
        const float part = likely(o, true);
        if (found < 0 || part > most) found = o.tile, most = part;
    }
    return found;
}

std::vector<int32_t> Work::over(const std::vector<Ask>& asks) const {
    std::vector<int32_t> out(asks.size(), -1);
    if (tiles_.empty() || asks.empty()) return out;
    const Laying laying(*this, asks);
    for (size_t k = 0; k < asks.size(); ++k)
        if (laying.tiles[k] >= 0) out[k] = tiles_[size_t(laying.tiles[k])];
    return out;
}

Past::Past(const gnd::Ground& g, const std::vector<int16_t>& whose, int maps, const std::vector<uint8_t>& deep,
           const parallel::For& run)
    : width_(g.width), height_(g.height), whose_(whose), boxes_(size_t(maps)) {
    std::vector<std::array<int, 4>> spans(boxes_.size(), {width_, height_, -1, -1});
    for (int y = 0; y < height_; ++y)
        for (int x = 0; x < width_; ++x) {
            const int map = this->whose(x, y);
            if (map < 0) continue;
            std::array<int, 4>& s = spans[size_t(map)];
            s = {std::min(s[0], x), std::min(s[1], y), std::max(s[2], x), std::max(s[3], y)};
        }
    for (int map = 0; map < maps; ++map) {
        const std::array<int, 4>& s = spans[size_t(map)];
        if (s[2] < 0) continue;  // all of it under others
        Box& b = boxes_[size_t(map)];
        b.x0 = s[0] - kDeep, b.y0 = s[1] - kDeep;
        b.wide = s[2] + kDeep + 1 - b.x0, b.high = s[3] + kDeep + 1 - b.y0;
    }
    parallel::all(run, boxes_.size(), [&](size_t map) {
        if (boxes_[map].wide) lay(g, int(map), deep);
    });
}

void Past::lay(const gnd::Ground& g, int map, const std::vector<uint8_t>& deep) {
    Box& b = boxes_[size_t(map)];
    const size_t n = size_t(b.wide) * size_t(b.high);
    b.surface.assign(n, -1), b.off.assign(n, -1.0f);
    const auto gridOf = [&](int bx, int by) -> const gnd::Cell* {  // the ground's cell there, null with none
        const int x = bx + b.x0, y = by + b.y0;
        if (x < 0 || y < 0 || x >= width_ || y >= height_) return nullptr;
        return &g.cells[size_t(y) * size_t(width_) + size_t(x)];
    };
    const auto isDeep = [&](int bx, int by) {
        const gnd::Cell* c = gridOf(bx, by);
        return c && !deep.empty() && deep[size_t(c - g.cells.data())] != 0;
    };
    // the map's cell nearest to each, a wave out from all of them
    std::vector<int32_t> nearest(n, -1), wave, next;
    for (size_t i = 0; i < n; ++i)
        if (whose(int(i) % b.wide + b.x0, int(i) / b.wide + b.y0) == map)
            nearest[i] = int32_t(i), b.off[i] = 0.0f, wave.push_back(int32_t(i));
    const auto apart = [&](int32_t i, int32_t j) {  // squared
        const int dx = i % b.wide - j % b.wide, dy = i / b.wide - j / b.wide;
        return dx * dx + dy * dy;
    };
    for (; !wave.empty(); wave.swap(next)) {
        next.clear();
        for (const int32_t i : wave)
            for (int k = 0; k < 9; ++k) {
                const int x = i % b.wide + k % 3 - 1, y = i / b.wide + k / 3 - 1;
                if (x < 0 || y < 0 || x >= b.wide || y >= b.high) continue;
                const int32_t to = y * b.wide + x;
                const int far = apart(to, nearest[size_t(i)]);
                if (far > kDeep * kDeep || (far > kReach * kReach && !isDeep(x, y))) continue;
                int32_t& its = nearest[size_t(to)];
                if (its < 0) next.push_back(to);
                if (its < 0 || far < apart(to, its)) its = nearest[size_t(i)];
            }
    }
    std::vector<Ask> asks;
    for (size_t i = 0; i < n; ++i) {
        if (nearest[i] < 0 || nearest[i] == int32_t(i)) continue;
        const int bx = int(i) % b.wide, by = int(i) / b.wide;
        b.off[i] = std::sqrt(float(apart(int32_t(i), nearest[i])));
        if (const int there = whose(bx + b.x0, by + b.y0); there >= 0 && there < map) continue;  // not asked for
        Ask a;
        a.x = bx + b.x0, a.y = by + b.y0;
        if (const gnd::Cell* c = gridOf(bx, by); c && c->top >= 0) {
            std::copy_n(c->h, 4, a.h);
        } else {  // no ground there: as the edge lies along itself, straight across it
            const int ex = nearest[i] % b.wide, ey = nearest[i] / b.wide;
            const int dx = std::abs(bx - ex), dy = std::abs(by - ey);
            const gnd::Cell& e = *gridOf(ex, ey);
            const float t = std::min(b.off[i] / kDiesOut, 1.0f), left = 1.0f - t * t * (3.0f - 2.0f * t);
            const int side = dx > dy ? (bx > ex ? 1 : 0) : (by > ey ? 2 : 0);
            if (dx > dy) a.h[2] = a.h[3] = (e.h[side + 2] - e.h[side]) * left;
            if (dy > dx) a.h[1] = a.h[3] = (e.h[side + 1] - e.h[side]) * left;
        }
        asks.push_back(a);
    }
    const Work work(g, b.x0 + kDeep, b.y0 + kDeep, b.x0 + b.wide - kDeep, b.y0 + b.high - kDeep,
                    [&](size_t cell) { return whose_[cell] == map; });
    const std::vector<int32_t> laid = work.over(asks);
    for (size_t k = 0; k < asks.size(); ++k)
        b.surface[size_t(asks[k].y - b.y0) * size_t(b.wide) + size_t(asks[k].x - b.x0)] = laid[k];
}

int32_t Past::at(int map, int x, int y, float* off) const {
    if (off) *off = -1.0f;
    if (map < 0 || size_t(map) >= boxes_.size()) return -1;
    const Box& b = boxes_[size_t(map)];
    x -= b.x0, y -= b.y0;
    if (x < 0 || y < 0 || x >= b.wide || y >= b.high) return -1;
    const size_t i = size_t(y) * size_t(b.wide) + size_t(x);
    if (off) *off = b.off[i];
    return b.surface[i];
}

int Past::whose(int x, int y) const {
    return x < 0 || y < 0 || x >= width_ || y >= height_ ? -1 : whose_[size_t(y) * size_t(width_) + size_t(x)];
}

}  // namespace uagfx::aslaid
