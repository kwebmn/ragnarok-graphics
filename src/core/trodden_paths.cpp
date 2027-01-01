#include "core/trodden_paths.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/config.hpp"
#include "core/seasons.hpp"

namespace uagfx::trodden {

CellUse cellUse(const EffectSettings& drawn) {
    CellUse use;
    use.paths = drawn.troddenPaths || drawn.troddenGrass;
    use.drifts = drawn.seasonSnowdrifts || drawn.seasonDriftPosts || drawn.seasonRoadSnow != 0;
    use.winter = drawn.seasons && drawn.seasonSnow &&
                 (drawn.seasonRoads || drawn.seasonPaths || drawn.seasonRoofs || use.drifts ||
                  seasons::snowTone(drawn.seasonSnowTone, drawn.anime) != 0);
    use.meadow = drawn.seasons && drawn.seasonGrass;
    return use;
}

namespace {

// A step's cost, in hundredths of a cell's: kStep (times kRoad onto a painted road), times kDiagonal across a corner,
// times kTrod onto a cell a way crossed before (people keep to a path that is there)
constexpr uint32_t kStep = 100, kDiagonal = 141;  // hundredths
constexpr float kRoad = 0.6f, kTrod = 0.7f;
constexpr uint32_t kFar = UINT32_MAX;
constexpr int kBuckets = 160;          // a step costs at most kStep * kDiagonal / 100 = 141
constexpr float kTreadPerWay = 0.8f;   // a cell's tread 1 - e^(-kTreadPerWay * ways): 0.55 one way, 0.8 two
constexpr float kLeastWeight = 0.35f;  // a way counts by its length against the longest's, this at the least
constexpr float kReach = 2.5f;         // the tread's spread to the sides: 1 - (d / kReach)^2, d in cells
constexpr float kOffWalk = 0.5f;       // its spread onto a cell no one walks on (a tree's foot, a cliff's edge)
// The stroke drawn over a way's cells: their middles eased along it (kEase cells each side - no grid's steps), then
// swayed by a smooth field of the map's places (up to kSway cells, its turns kSwayPeriod cells apart) - a path winds,
// not along a ruler's line; the same place sways the same for every way over it (a trunk stays one), less within
// kSettle cells of an end (it meets its warp) or of a painted road (the road is the path there: no strip of trodden
// grass along its side), none onto a cell no one walks on
constexpr int kEase = 3;
constexpr float kSway = 2.5f, kSwayPeriod = 22.0f, kSettle = 8.0f;
constexpr float kStampStep = 0.5f;  // cells between the stroke's stamps

// a lattice point's value, 0-1, the same each time
float lattice(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ seed * 0xcb1ab31fu;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return float(h & 0xffffu) / 65535.0f;
}

// a smooth field over the cells, 0-1: the lattice's values `period` cells apart, eased between
float smooth(int x, int y, float period, uint32_t seed) {
    const float fx = float(x) / period, fy = float(y) / period;
    const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
    float tx = fx - float(x0), ty = fy - float(y0);
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);
    const float south = lattice(x0, y0, seed) + (lattice(x0 + 1, y0, seed) - lattice(x0, y0, seed)) * tx;
    const float north = lattice(x0, y0 + 1, seed) + (lattice(x0 + 1, y0 + 1, seed) - lattice(x0, y0 + 1, seed)) * tx;
    return south + (north - south) * ty;
}

// The cheapest way from `start` to `goal` over the walked cells (Dial's buckets: whole costs, a ring of them), never
// across a wall's corner; the cells it goes through from the goal back to the start into `way` - empty when it cannot
// reach. `price`: each cell's (kStep's hundredths)
void walk(const walkpath::Cells& c, const std::vector<uint16_t>& price, const std::vector<uint16_t>& ways, int start,
          int goal, std::vector<uint32_t>& dist, std::vector<int32_t>& from, std::vector<std::vector<int>>& buckets,
          std::vector<int>& way) {
    way.clear();
    std::fill(dist.begin(), dist.end(), kFar);
    std::fill(from.begin(), from.end(), -1);
    for (std::vector<int>& b : buckets) b.clear();
    dist[size_t(start)] = 0;
    buckets[0].push_back(start);
    size_t pending = 1;
    bool reached = false;
    for (uint32_t d = 0; pending > 0 && !reached; ++d) {
        std::vector<int>& bucket = buckets[d % uint32_t(kBuckets)];
        while (!bucket.empty()) {
            const int at = bucket.back();
            bucket.pop_back();
            --pending;
            if (dist[size_t(at)] != d) continue;  // reached cheaper since
            if (at == goal) {
                reached = true;
                break;
            }
            const int x = at % c.w, y = at / c.w;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    if ((dx == 0 && dy == 0) || !c.at(x + dx, y + dy)) continue;
                    if (dx != 0 && dy != 0 && (!c.at(x + dx, y) || !c.at(x, y + dy))) continue;
                    const int to = (y + dy) * c.w + (x + dx);
                    float cost = float(price[size_t(to)]);
                    if (dx != 0 && dy != 0) cost *= float(kDiagonal) / 100.0f;
                    if (ways[size_t(to)] > 0) cost *= kTrod;
                    const uint32_t step = std::clamp<uint32_t>(uint32_t(std::lround(cost)), 1u, uint32_t(kBuckets - 1));
                    if (d + step >= dist[size_t(to)]) continue;
                    dist[size_t(to)] = d + step;
                    from[size_t(to)] = at;
                    buckets[(d + step) % uint32_t(kBuckets)].push_back(to);
                    ++pending;
                }
        }
    }
    if (!reached) return;
    for (int at = goal; at >= 0; at = from[size_t(at)]) way.push_back(at);
}

}  // namespace

Mask build(const walkpath::Cells& cells, const std::vector<walkpath::Cell>& warps, const std::vector<uint8_t>& road) {
    Mask m;
    m.w = std::max(cells.w, 0);
    m.h = std::max(cells.h, 0);
    const size_t n = size_t(m.w) * size_t(m.h);
    m.tread.assign(n, 0);
    if (n == 0 || cells.walk.size() < n) return m;
    // the ends: each warp on its nearest walked cell, one within kJoin of an end before joined to it
    std::vector<walkpath::Cell> ends;
    for (const walkpath::Cell& warp : warps) {
        const walkpath::Cell at = walkpath::nearestWalked(cells, warp, 3);
        if (at.first < 0) continue;
        const bool joined = std::any_of(ends.begin(), ends.end(), [&](const walkpath::Cell& e) {
            return std::abs(e.first - at.first) <= kJoin && std::abs(e.second - at.second) <= kJoin;
        });
        if (!joined && int(ends.size()) < kMostEnds) ends.push_back(at);
    }
    if (ends.size() < 2) return m;
    // the pairs: each with each (a few ends), else each with its nearest ones; the farthest apart first - the long
    // roads, the shorter ways then joining them
    struct Pair {
        int a, b;
        long long far;
    };
    const auto far = [&](int a, int b) {
        const long long dx = ends[size_t(a)].first - ends[size_t(b)].first;
        const long long dy = ends[size_t(a)].second - ends[size_t(b)].second;
        return dx * dx + dy * dy;
    };
    std::vector<Pair> pairs;
    const int count = int(ends.size());
    for (int a = 0; a < count; ++a) {
        std::vector<int> others;
        for (int b = 0; b < count; ++b)
            if (b != a) others.push_back(b);
        if (count > kAllPairs) {
            std::stable_sort(others.begin(), others.end(), [&](int p, int q) { return far(a, p) < far(a, q); });
            others.resize(size_t(kNearest));
        }
        for (int b : others) {
            const int lo = std::min(a, b), hi = std::max(a, b);
            if (std::none_of(pairs.begin(), pairs.end(), [&](const Pair& p) { return p.a == lo && p.b == hi; }))
                pairs.push_back({lo, hi, far(lo, hi)});
        }
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& p, const Pair& q) {
        return p.far != q.far ? p.far > q.far : (p.a != q.a ? p.a < q.a : p.b < q.b);
    });
    std::vector<uint16_t> price(n, uint16_t(kStep));  // each cell's: a painted road's cheaper
    std::vector<float> fromRoad(n, kSettle);           // cells to the nearest painted road's, kSettle at the most
    if (road.size() >= n) {
        for (size_t i = 0; i < n; ++i)
            if (road[i]) {
                price[i] = uint16_t(std::lround(float(kStep) * kRoad));
                fromRoad[i] = 0.0f;
            }
        const auto near = [&](int x, int y, float add, float& d) {
            if (x >= 0 && y >= 0 && x < m.w && y < m.h) d = std::min(d, fromRoad[size_t(y) * size_t(m.w) + size_t(x)] + add);
        };
        for (int y = 0; y < m.h; ++y)  // the two passes of a chamfer's distance
            for (int x = 0; x < m.w; ++x) {
                float& d = fromRoad[size_t(y) * size_t(m.w) + size_t(x)];
                near(x - 1, y, 1.0f, d), near(x, y - 1, 1.0f, d), near(x - 1, y - 1, 1.414f, d), near(x + 1, y - 1, 1.414f, d);
            }
        for (int y = m.h - 1; y >= 0; --y)
            for (int x = m.w - 1; x >= 0; --x) {
                float& d = fromRoad[size_t(y) * size_t(m.w) + size_t(x)];
                near(x + 1, y, 1.0f, d), near(x, y + 1, 1.0f, d), near(x + 1, y + 1, 1.414f, d), near(x - 1, y + 1, 1.414f, d);
            }
    }
    std::vector<std::vector<int>> buckets(static_cast<size_t>(kBuckets));
    std::vector<uint16_t> ways(n, 0);   // the ways over a cell: cheaper to cross again
    std::vector<float> weight(n, 0.0f);  // their weights: a long road's 1, a short way between two near ends less
    std::vector<uint32_t> dist(n);
    std::vector<int32_t> from(n);
    std::vector<int> way;
    const auto index = [&](const walkpath::Cell& e) { return e.second * m.w + e.first; };
    std::vector<std::pair<float, std::vector<int>>> walked;  // each way that reached its end: its length, its cells
    for (const Pair& p : pairs) {
        walk(cells, price, ways, index(ends[size_t(p.a)]), index(ends[size_t(p.b)]), dist, from, buckets, way);
        if (way.empty()) continue;  // another part of the map
        for (int at : way)
            if (ways[size_t(at)] < UINT16_MAX) ++ways[size_t(at)];
        walked.emplace_back(std::sqrt(float(p.far)), way);
    }
    float longest = 1.0f;
    for (const auto& w : walked) longest = std::max(longest, w.first);
    for (const auto& w : walked) {
        const float share = std::clamp(w.first / longest, kLeastWeight, 1.0f);
        for (int at : w.second) weight[size_t(at)] += share;
    }
    // a cell's own tread by its ways
    std::vector<float> own(n, 0.0f);
    for (size_t i = 0; i < n; ++i)
        if (weight[i] > 0.0f) own[i] = 1.0f - std::exp(-kTreadPerWay * weight[i]);
    // each way's stroke stamped: the most any stamp gives a cell
    std::vector<float> most(n, 0.0f);
    const auto stamp = [&](float px, float py, float t) {
        const int x0 = std::max(int(std::floor(px - kReach)), 0), x1 = std::min(int(std::ceil(px + kReach)), m.w - 1);
        const int y0 = std::max(int(std::floor(py - kReach)), 0), y1 = std::min(int(std::ceil(py + kReach)), m.h - 1);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float dx = float(x) + 0.5f - px, dy = float(y) + 0.5f - py;
                const float d2 = (dx * dx + dy * dy) / (kReach * kReach);
                float& c = most[size_t(y) * size_t(m.w) + size_t(x)];
                if (d2 < 1.0f) c = std::max(c, t * (1.0f - d2));
            }
    };
    std::vector<float> px, py, pt;
    for (const auto& w : walked) {
        const std::vector<int>& cellsOf = w.second;
        const int len = int(cellsOf.size());
        px.assign(size_t(len), 0.0f);
        py.assign(size_t(len), 0.0f);
        pt.assign(size_t(len), 0.0f);
        for (int k = 0; k < len; ++k) {
            float sx = 0.0f, sy = 0.0f;
            int taken = 0;
            for (int j = std::max(k - kEase, 0); j <= std::min(k + kEase, len - 1); ++j, ++taken) {
                sx += float(cellsOf[size_t(j)] % m.w) + 0.5f;
                sy += float(cellsOf[size_t(j)] / m.w) + 0.5f;
            }
            const int cx = cellsOf[size_t(k)] % m.w, cy = cellsOf[size_t(k)] / m.w;
            float nearEnd = 1e9f;
            for (const walkpath::Cell& e : ends)
                nearEnd = std::min(nearEnd, std::hypot(float(cx - e.first), float(cy - e.second)));
            const float settle = std::clamp(std::min(nearEnd, fromRoad[size_t(cellsOf[size_t(k)])]) / kSettle, 0.0f, 1.0f);
            const float swayX = (smooth(cx, cy, kSwayPeriod, 3) - 0.5f) * 2.0f * kSway * settle;
            const float swayY = (smooth(cx, cy, kSwayPeriod, 4) - 0.5f) * 2.0f * kSway * settle;
            const float ex = sx / float(taken), ey = sy / float(taken);
            float fx = ex + swayX, fy = ey + swayY;
            if (!cells.at(int(std::floor(fx)), int(std::floor(fy)))) {  // half as far, else none
                fx = ex + swayX * 0.5f;
                fy = ey + swayY * 0.5f;
                if (!cells.at(int(std::floor(fx)), int(std::floor(fy)))) fx = ex, fy = ey;
            }
            px[size_t(k)] = fx;
            py[size_t(k)] = fy;
            pt[size_t(k)] = own[size_t(cellsOf[size_t(k)])];
        }
        for (int k = 0; k < len; ++k) {
            stamp(px[size_t(k)], py[size_t(k)], pt[size_t(k)]);
            if (k + 1 >= len) break;
            const float gap = std::hypot(px[size_t(k + 1)] - px[size_t(k)], py[size_t(k + 1)] - py[size_t(k)]);
            const int steps = int(gap / kStampStep);
            for (int i = 1; i <= steps; ++i) {
                const float f = float(i) / float(steps + 1);
                stamp(px[size_t(k)] + (px[size_t(k + 1)] - px[size_t(k)]) * f,
                      py[size_t(k)] + (py[size_t(k + 1)] - py[size_t(k)]) * f,
                      pt[size_t(k)] + (pt[size_t(k + 1)] - pt[size_t(k)]) * f);
            }
        }
    }
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            const size_t i = size_t(y) * size_t(m.w) + size_t(x);
            const float t = cells.at(x, y) ? most[i] : most[i] * kOffWalk;
            m.tread[i] = uint8_t(std::lround(std::min(t, 1.0f) * 255.0f));
        }
    return m;
}

float treadAt(const Mask& m, float worldX, float worldZ) {
    if (m.w <= 0 || m.h <= 0 || m.tread.size() < size_t(m.w) * size_t(m.h)) return 0.0f;
    const float cx = worldX / kCellSide + float(m.w / 2) - 0.5f, cy = worldZ / kCellSide + float(m.h / 2) - 0.5f;
    const int x0 = int(std::floor(cx)), y0 = int(std::floor(cy));
    const float fx = cx - float(x0), fy = cy - float(y0);
    const float south = float(m.at(x0, y0)) + (float(m.at(x0 + 1, y0)) - float(m.at(x0, y0))) * fx;
    const float north = float(m.at(x0, y0 + 1)) + (float(m.at(x0 + 1, y0 + 1)) - float(m.at(x0, y0 + 1))) * fx;
    return (south + (north - south) * fy) / 255.0f;
}

bool thinned(const Mask& m, float worldX, float worldZ) {
    const float t = treadAt(m, worldX, worldZ);
    if (t <= kThinFrom) return false;
    const float spot = lattice(int(std::floor(worldX)), int(std::floor(worldZ)), 7);
    return t > kThinFrom + kThinSpread * spot;
}

namespace {

// 3.0.25-beta.17: the painted roads (1 a road) of a map `w` cells across blurred kRoadSoft cells about - a Gaussian
// across, then down; past the map's edge its own cells carried on - 0-255 a cell. 3.0.27-beta.53 (F95, F105): so from
// kRoadFrame cells in - the files' own last row and column, walked and black, made a band along the edges of most
// fields, and the share faded out there (.51) a road's side along the towns' edges
std::vector<uint8_t> softRoads(const std::vector<uint8_t>& road, int w, int h) {
    const int reach = int(std::ceil(kRoadSoft * 3.0f));
    const int fx = std::min(kRoadFrame, (w - 1) / 2), fy = std::min(kRoadFrame, (h - 1) / 2);  // none on a narrow map
    std::vector<float> weight(size_t(reach) * 2 + 1);
    float sum = 0.0f;
    for (int d = -reach; d <= reach; ++d)
        sum += weight[size_t(d + reach)] = std::exp(-float(d * d) / (2.0f * kRoadSoft * kRoadSoft));
    for (float& k : weight) k /= sum;
    const size_t n = road.size();
    std::vector<float> across(n, 0.0f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float s = 0.0f;
            for (int d = -reach; d <= reach; ++d) {
                const size_t at = size_t(y) * size_t(w) + size_t(std::clamp(x + d, fx, w - 1 - fx));
                s += road[at] ? weight[size_t(d + reach)] : 0.0f;
            }
            across[size_t(y) * size_t(w) + size_t(x)] = s;
        }
    std::vector<uint8_t> soft(n, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float s = 0.0f;
            for (int d = -reach; d <= reach; ++d)
                s += across[size_t(std::clamp(y + d, fy, h - 1 - fy)) * size_t(w) + size_t(x)] *
                     weight[size_t(d + reach)];
            soft[size_t(y) * size_t(w) + size_t(x)] = uint8_t(std::lround(std::clamp(s, 0.0f, 1.0f) * 255.0f));
        }
    return soft;
}

// a town's streets without the files' frame round it (kFrameDeep): in from each edge's cell over the cells nobody
// walks to the first of the land (the outermost two may have no ground of their own, or be walked, as most files' last
// row and column are). Twice: the corners' cells, whose ways in run along the other edge's frame, after it
void dropFrame(std::vector<uint8_t>& road, const walkpath::Cells& cells) {
    const int w = cells.w, h = cells.h;
    for (int pass = 0; pass < 2; ++pass)
        for (int side = 0; side < 4; ++side)
            for (int s = 0, along = side < 2 ? h : w, across = side < 2 ? w : h; s < along; ++s) {
                const auto at = [&](int in) {
                    const int x = side == 0 ? in : side == 1 ? w - 1 - in : s;
                    const int y = side == 2 ? in : side == 3 ? h - 1 - in : s;
                    return size_t(y) * size_t(w) + size_t(x);
                };
                for (int in = 0; in <= kFrameDeep && in < across; ++in) {
                    const size_t i = at(in);
                    if (road[i] && cells.walk[i] && in >= 2) break;  // a street
                    if (road[i] || in < 2) continue;
                    for (int k = 0; k < in; ++k) road[at(k)] = 0;
                    break;
                }
            }
}

}  // namespace

std::vector<uint8_t> paintedRoads(const std::vector<uint8_t>& bare, const walkpath::Cells& cells, bool town) {
    const int w = std::max(cells.w, 0), h = std::max(cells.h, 0);
    const size_t n = size_t(w) * size_t(h);
    if (n == 0 || bare.size() != n || cells.walk.size() != n) return {};
    if (town) {
        std::vector<uint8_t> streets = bare;
        dropFrame(streets, cells);
        return streets;
    }
    size_t walked = 0, bareWalked = 0;
    std::vector<uint8_t> trod(n, 0);
    for (size_t i = 0; i < n; ++i) {
        if (!cells.walk[i]) continue;
        ++walked;
        if (bare[i]) trod[i] = 1, ++bareWalked;
    }
    std::vector<uint8_t> road(n, 0);
    if (float(bareWalked) > kLandBare * float(walked)) return road;  // the land itself
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (!bare[i]) continue;
            int round = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if ((dx || dy) && nx >= 0 && ny >= 0 && nx < w && ny < h)
                        round += trod[size_t(ny) * size_t(w) + size_t(nx)];
                }
            road[i] = trod[i] || round >= kOnRoad ? 1 : 0;
        }
    return road;
}

std::vector<float> texels(const Mask& m, const groundway::Heights& heights, const std::vector<uint8_t>& road,
                          const std::vector<uint8_t>* softOf) {
    const size_t n = size_t(std::max(m.w, 0)) * size_t(std::max(m.h, 0));
    if (n == 0 || heights.w != m.w || heights.h != m.h || heights.corners.size() < n * 4 || m.tread.size() < n)
        return {};
    const bool roads = road.size() == n;
    const std::vector<uint8_t>& trod = softOf && softOf->size() == n ? *softOf : road;  // 3.0.27-beta.51
    const std::vector<uint8_t> soft = roads ? softRoads(trod, m.w, m.h) : std::vector<uint8_t>{};
    std::vector<float> out(n * 2);
    for (size_t i = 0; i < n; ++i) {
        const float soften = roads ? 4.0f * float(soft[i]) : 0.0f;  // 3.0.25-beta.17: the road's soft edge
        out[i * 2] = float(m.tread[i]) / 255.0f + (roads && road[i] ? 2.0f : 0.0f) + soften;
        const float* c = &heights.corners[i * 4];
        out[i * 2 + 1] = (c[0] + c[1] + c[2] + c[3]) * 0.25f;
    }
    return out;
}

float waysIn(double seconds) {
    if (!(seconds > 0.0)) return 0.0f;
    const float s = float(std::min(seconds / double(kWaysEase), 1.0));
    return s * s * (3.0f - 2.0f * s);
}

float WaysClock::at(bool cellsUp, double now) {
    cameNow = false;
    if (!cellsUp) {
        if (since >= 0.0 || without < 0.0) without = now;  // a map loaded anew (or the first)
        since = -1.0;
        return 0.0f;
    }
    if (since < 0.0) {
        since = now;
        cameAfter = without >= 0.0 ? now - without : 0.0;
        cameNow = true;
    }
    return waysIn(now - since);
}

}  // namespace uagfx::trodden
