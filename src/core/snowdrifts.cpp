#include "core/snowdrifts.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>

namespace uagfx::snowdrifts {

namespace {

float smooth01(float e0, float e1, float x) {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

uint32_t mix(uint32_t a) {  // an integer's bits stirred (lowbias32)
    a ^= a >> 16;
    a *= 0x7feb352dU;
    a ^= a >> 15;
    a *= 0x846ca68bU;
    a ^= a >> 16;
    return a;
}

float lattice(int x, int y, uint32_t seed) {
    return float(mix(uint32_t(x) * 0x9E3779B1U ^ mix(uint32_t(y) + seed)) >> 8) / float(1U << 24);
}

// a smooth noise 0-1 over the cells, one lattice point each unit of x and y
float noise(float x, float y, uint32_t seed) {
    const float fx0 = std::floor(x), fy0 = std::floor(y);
    const int x0 = int(fx0), y0 = int(fy0);
    float fx = x - fx0, fy = y - fy0;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    const float a = lattice(x0, y0, seed), b = lattice(x0 + 1, y0, seed);
    const float c = lattice(x0, y0 + 1, seed), d = lattice(x0 + 1, y0 + 1, seed);
    const float south = a + (b - a) * fx, north = c + (d - c) * fx;
    return south + (north - south) * fy;
}

// the broad noise's cells: «где-то много, где-то мало» over some fourteen cells (70 of the world's units)
constexpr float kBroad = 14.0f;

}  // namespace

uint32_t seedOf(const std::string& map) {
    uint32_t h = 2166136261U;
    for (char ch : map) {
        h ^= uint32_t(uint8_t(std::tolower(static_cast<unsigned char>(ch))));
        h *= 16777619U;
    }
    return h;
}

Wind windOf(const std::string& map) {
    const uint32_t s = mix(seedOf(map));
    const float turn = (float(s % 10001U) / 10000.0f * 2.0f - 1.0f) * kWindTurn;
    const float a = (-90.0f + turn) * 0.017453293f;  // -90: toward -z
    return Wind{std::cos(a), std::sin(a)};
}

float packPlace(float distance, float reach) {
    const float d = std::clamp(std::round((distance + 2.0f) * 64.0f), 0.0f, 511.0f);
    const float r = std::clamp(std::round(reach * 127.5f), 0.0f, 255.0f);
    return d * 256.0f + r;
}

void unpackPlace(float packed, float& distance, float& reach) {
    const float d = std::floor(packed / 256.0f);
    distance = d / 64.0f - 2.0f;
    reach = (packed - d * 256.0f) / 127.5f;
}

float coverOf(float distance, float reach) {
    if (!(reach >= 0.02f)) return 0.0f;
    const float p = std::pow(std::clamp(1.0f - distance / reach, 0.0f, 1.0f), kSteep);
    return 0.75f * std::min(1.0f, 1.25f * p);
}

std::vector<float> field(const groundway::Heights& gat, const std::vector<uint8_t>& tread, Wind wind, uint32_t seed) {
    const int w = std::max(gat.w, 0), h = std::max(gat.h, 0);
    const size_t n = size_t(w) * size_t(h);
    if (n == 0 || gat.corners.size() < n * 4 || gat.types.size() < n) return {};
    std::vector<float> height(n);
    std::vector<uint8_t> walk(n);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            const float* c = &gat.corners[i * 4];
            height[i] = (c[0] + c[1] + c[2] + c[3]) * 0.25f;
            walk[i] = gat.walkable(x, y) ? 1 : 0;
        }
    const auto inMap = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h; };
    // the obstacles that heap snow: the cells one cannot walk on beside one that one walks on
    std::vector<uint8_t> edge(n, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (walk[i]) continue;
            for (int dy = -1; dy <= 1 && !edge[i]; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (inMap(x + dx, y + dy) && walk[size_t(y + dy) * size_t(w) + size_t(x + dx)]) {
                        edge[i] = 1;
                        break;
                    }
        }
    // a cell's middle to an obstacle's square (dx, dy cells off): its distance from the face
    const auto faceAway = [](int dx, int dy) {
        return std::hypot(std::max(std::fabs(float(dx)) - 0.5f, 0.0f), std::max(std::fabs(float(dy)) - 0.5f, 0.0f));
    };
    const float far = float(kReach) + 0.5f;
    std::vector<float> dist(n, far), reach(n, 0.0f);
    const bool trod = tread.size() == n;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (!walk[i]) continue;
            float best = far, side = 0.0f;
            for (int dy = -kReach; dy <= kReach; ++dy)
                for (int dx = -kReach; dx <= kReach; ++dx) {
                    const int bx = x - dx, by = y - dy;  // the obstacle; (dx, dy) from it to this cell
                    if ((dx == 0 && dy == 0) || !inMap(bx, by)) continue;
                    const size_t b = size_t(by) * size_t(w) + size_t(bx);
                    if (!edge[b] || height[b] > height[i] + kLowerBy) continue;  // up is -y: a lower one is larger
                    const float d = faceAway(dx, dy);
                    if (d > float(kReach) || d > best + 1e-4f) continue;
                    // by the wind: the way from the obstacle to the cell along it (1 the lee, -1 before it)
                    const float way = std::hypot(float(dx), float(dy));
                    const float along = (float(dx) * wind.x + float(dy) * wind.z) / way;
                    const float lean = 1.0f + (kLeeLonger - 1.0f) * std::max(along, 0.0f) -
                                       (1.0f - kWindwardShorter) * std::max(-along, 0.0f);
                    side = d < best - 1e-4f ? lean : std::max(side, lean);  // the nearest; of those as near, the
                                                                             // longest
                    best = std::min(best, d);
                }
            if (best >= far) continue;
            const float broad = noise(float(x) / kBroad, float(y) / kBroad, seed);
            const float variety = kVarietyLeast + (kVarietyMost - kVarietyLeast) * smooth01(0.25f, 0.75f, broad);
            float r = kReachMean * side * variety;
            if (trod) r *= 1.0f - smooth01(0.25f, 0.6f, float(tread[i]) / 255.0f);  // none on the paths
            r *= groundway::awayFromEdge(float(x) + 0.5f, float(y) + 0.5f, w, h);  // 3.0.27-beta.53 (F105)
            dist[i] = best;
            reach[i] = r;
        }
    // the obstacles' edge cells inside their face (the way out to the nearest cell one walks on), the largest reach of
    // those beside them; their inner cells none
    std::vector<float> out(n);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            float d = dist[i], r = reach[i];
            if (!walk[i]) {
                d = -1.5f;
                r = 0.0f;
                if (edge[i])
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            if ((dx == 0 && dy == 0) || !inMap(x + dx, y + dy)) continue;
                            const size_t j = size_t(y + dy) * size_t(w) + size_t(x + dx);
                            if (!walk[j]) continue;
                            d = std::max(d, -faceAway(dx, dy));
                            r = std::max(r, reach[j]);
                        }
            }
            out[i] = packPlace(d, r);
        }
    return out;
}

bool postOf(const std::vector<float>& xyz, Foot& foot, float& lowest) {
    if (xyz.size() < 3) return false;
    float top = std::numeric_limits<float>::max(), bottom = -std::numeric_limits<float>::max();
    for (size_t i = 0; i + 2 < xyz.size(); i += 3) {
        top = std::min(top, xyz[i + 1]);
        bottom = std::max(bottom, xyz[i + 1]);
    }
    const float tall = bottom - top;  // up is -y
    if (!(tall >= kPostTall)) return false;
    const float from = bottom - tall * 0.2f;
    float x0 = std::numeric_limits<float>::max(), x1 = -x0, z0 = x0, z1 = -x0;
    for (size_t i = 0; i + 2 < xyz.size(); i += 3) {
        if (xyz[i + 1] < from) continue;
        x0 = std::min(x0, xyz[i]);
        x1 = std::max(x1, xyz[i]);
        z0 = std::min(z0, xyz[i + 2]);
        z1 = std::max(z1, xyz[i + 2]);
    }
    if (x1 - x0 > kPostBase || z1 - z0 > kPostBase) return false;
    foot = Foot{(x0 + x1) * 0.5f, (z0 + z1) * 0.5f};
    lowest = bottom;
    return true;
}

void addPosts(std::vector<float>& heaps, int w, int h, const std::vector<Foot>& feetInCells, Wind wind) {
    if (w <= 0 || h <= 0 || heaps.size() < size_t(w) * size_t(h)) return;
    const int reach = 4;
    for (const Foot& f : feetInCells) {
        if (!(f.x > float(-reach) && f.z > float(-reach) && f.x < float(w + reach) && f.z < float(h + reach)))
            continue;
        const int cx = int(std::floor(f.x)), cy = int(std::floor(f.z));
        for (int y = cy - reach; y <= cy + reach; ++y)
            for (int x = cx - reach; x <= cx + reach; ++x) {
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                const float dx = float(x) + 0.5f - f.x, dy = float(y) + 0.5f - f.z;
                const float along = dx * wind.x + dy * wind.z;
                const float across = std::fabs(dx * wind.z - dy * wind.x);
                const float heap = std::exp(-(dx * dx + dy * dy) / (kPostHeap * kPostHeap));
                const float side = across / (0.6f + 0.2f * std::max(along, 0.0f));
                const float tail =
                    along > 0.0f ? 0.75f * std::exp(-(along / kPostTail) * (along / kPostTail) - side * side) : 0.0f;
                float& v = heaps[size_t(y) * size_t(w) + size_t(x)];
                // 3.0.27-beta.53 (F105): thinning away by the map's edge, as the walls'
                const float in = groundway::awayFromEdge(float(x) + 0.5f, float(y) + 0.5f, w, h);
                v = std::clamp(std::max(v, std::max(heap, tail) * in), 0.0f, 1.0f);
            }
    }
}

std::vector<float> texels(const std::vector<float>& trodden, const std::vector<float>& drifts) {
    const size_t n = trodden.size() / 2;
    const bool known = drifts.size() == n;
    std::vector<float> out(n * 4, 0.0f);
    for (size_t i = 0; i < n; ++i) {
        out[i * 4] = trodden[i * 2];
        out[i * 4 + 1] = trodden[i * 2 + 1];
        out[i * 4 + 2] = known ? drifts[i] : 0.0f;
    }
    return out;
}

void putPosts(std::vector<float>& texels, const std::vector<float>& heaps) {
    if (heaps.size() * 4 != texels.size()) return;
    for (size_t i = 0; i < heaps.size(); ++i) texels[i * 4 + 3] = heaps[i];
}

Look lookOf(bool walls, bool posts, bool ripples, int road, int heightPercent, float snowLying, Wind wind,
            bool roadRipples) {
    Look l;
    l.windX = wind.x;
    l.windZ = wind.z;
    const float winter = heightBySnow(snowLying);
    if (winter <= 0.0f) return l;
    l.deep = winter * float(std::clamp(heightPercent, kHeightLeast, kHeightMost)) / 100.0f;
    l.walls = walls ? l.deep : 0.0f;
    l.posts = posts ? l.deep : 0.0f;
    l.ripples = ripples ? smooth01(0.2f, 0.4f, snowLying) : 0.0f;
    l.road = road == kRoadSunk || road == kRoadBanks ? float(road) : 0.0f;
    l.roadRipples = roadRipples && l.ripples > 0.0f ? 1.0f : 0.0f;  // 3.0.25-beta.44
    return l;
}

float ripplesNow(float ripples, bool waysWanted, bool cellsFailed, float waysEase) {
    return waysWanted && !cellsFailed ? ripples * std::clamp(waysEase, 0.0f, 1.0f) : ripples;
}

int toldOf(const Look& look, bool waiting, bool sunKnown) {
    if (waiting) return 0;
    const int on = (look.walls > 0.0f ? 1 : 0) | (look.posts > 0.0f ? 2 : 0) | (look.ripples > 0.0f ? 4 : 0) |
                   (look.road == float(kRoadSunk) ? 8 : look.road == float(kRoadBanks) ? 16 : 0) |
                   (look.roadRipples > 0.0f ? 64 : 0);  // 3.0.25-beta.44
    return on == 0 ? 0 : on | (sunKnown ? 32 : 0);
}

float heightBySnow(float snowLying) {
    return smooth01(0.2f, 0.4f, snowLying) * (0.5f + 0.5f * smooth01(0.45f, 0.85f, snowLying));
}

}  // namespace uagfx::snowdrifts
