#include "core/garlands.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace uagfx::garlands {
namespace {

uint64_t mix(uint64_t x) {  // splitmix64's finish
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

uint64_t pointKey(const float* p) {  // a corner to 0.05 units
    uint64_t h = 0;
    for (int k = 0; k < 3; ++k) h = mix(h ^ uint64_t(int64_t(std::lround(p[k] * 20.0f))));
    return h;
}

uint64_t edgeKey(const float* a, const float* b) {  // the same whichever way round
    const uint64_t ka = pointKey(a), kb = pointKey(b);
    return mix(std::min(ka, kb) * 31u + std::max(ka, kb));
}

// the hull round points seen from above (x, z), counter-clockwise (Andrew's): none of fewer than one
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
    for (size_t i = p.size() - 1, low = k + 1; i-- > 0;) {
        while (k >= low && cross(h[k - 2], h[k - 1], p[i]) <= 0.0f) --k;
        h[k++] = p[i];
    }
    h.resize(k - 1);
    return h;
}

// how far x, z lies from the hull's edges (its one point's, its one edge's)
float offHull(const std::vector<std::pair<float, float>>& h, float x, float z) {
    float best = 1e30f;
    for (size_t i = 0; i < h.size(); ++i) {
        const auto& a = h[i];
        const auto& b = h[(i + 1) % h.size()];
        const float bx = b.first - a.first, bz = b.second - a.second, px = x - a.first, pz = z - a.second;
        const float l2 = bx * bx + bz * bz;
        const float s = l2 > 0.0f ? std::clamp((px * bx + pz * bz) / l2, 0.0f, 1.0f) : 0.0f;
        best = std::min(best, std::hypot(px - s * bx, pz - s * bz));
    }
    return best;
}

bool sloped(const float* t, float n[3]) {  // a roof's slope: neither a wall nor flat
    const float ux = t[3] - t[0], uy = t[4] - t[1], uz = t[5] - t[2];
    const float vx = t[6] - t[0], vy = t[7] - t[1], vz = t[8] - t[2];
    n[0] = uy * vz - uz * vy;
    n[1] = uz * vx - ux * vz;
    n[2] = ux * vy - uy * vx;
    const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (len < 1e-4f) return false;
    const float ny = std::fabs(n[1]) / len;
    return ny > 0.3f && ny < 0.93f;
}

// cp949: a letter of Hangul two bytes, the first 0x81 or more; bytes, not words in quotes (the fonts' check reads
// those as UTF-8)
struct Word {
    unsigned char size;
    unsigned char bytes[6];
};
const Word kPlantWords[] = {
    {4, {0xB3, 0xAA, 0xB9, 0xAB}},  // 나무: a tree (its folder 나무잡초꽃 too: trees, weeds, flowers)
    {4, {0xB3, 0xAA, 0xB9, 0xB5}},  // 나뭇: 나뭇잎 leaves
    {2, {0xB2, 0xC9}},  // 꽃: a flower (벗꽃 cherry blossom)
    {2, {0xC7, 0xAE}},  // 풀: grass
    {4, {0xB4, 0xFD, 0xBA, 0xD2}},  // 덤불: a bush
    {4, {0xB4, 0xFD, 0xBA, 0xED}},  // 덤블: the same, as Juno's are named
    {4, {0xB3, 0xD5, 0xC4, 0xF0}},  // 넝쿨: a vine
    {4, {0xB5, 0xA2, 0xC4, 0xF0}},  // 덩쿨: a vine
    {4, {0xB5, 0xA2, 0xB1, 0xBC}},  // 덩굴: a vine
    {4, {0xBE, 0xDF, 0xC0, 0xDA}},  // 야자: a palm
    {4, {0xB4, 0xDC, 0xC7, 0xB3}},  // 단풍: a maple
    {4, {0xC0, 0xE2, 0xC3, 0xCA}},  // 잡초: weeds
    {2, {0xBD, 0xA3}},  // 숲: a wood
    {4, {0xC6, 0xAE, 0xB8, 0xAE}},  // 트리: a tree (Lutie's xmas_눈덮힌트리)
    {2, {0xC0, 0xD9}},  // 잎: leaves
    {6, {0xC4, 0xA7, 0xBF, 0xB1, 0xBC, 0xF6}},  // 침엽수: a conifer
    {6, {0xBC, 0xB1, 0xC0, 0xCE, 0xC0, 0xE5}}};  // 선인장: a cactus

// a word of theirs in a file's name, at a letter's start alone; `wood` 나무 as a thing's of wood too
bool named(const std::string& file, bool wood) {
    for (size_t i = 0; i < file.size();) {
        for (const Word& w : kPlantWords) {
            if (i + w.size > file.size() || std::memcmp(file.data() + i, w.bytes, w.size) != 0) continue;
            const size_t next = i + w.size;  // 나무 and then a letter: a thing of it (나무다리), a digit: a tree (나무01)
            if (wood || &w != kPlantWords || next >= file.size() || static_cast<unsigned char>(file[next]) < 0x81)
                return true;
        }
        i += static_cast<unsigned char>(file[i]) >= 0x81 ? 2 : 1;
    }
    return false;
}

}  // namespace

bool plantModel(const std::string& file) {
    return named(file, true);
}

bool leafModel(const std::string& file) {
    return named(file, false);
}

void Finder::reset() {
    bulbs_.clear();
    seen_.clear();
    icicles_.clear();
    seenIcicles_.clear();
}

void Finder::noteDraw(const std::vector<float>& corners, const Ground& ground) {
    if (bulbs_.size() >= most_ && icicles_.size() >= mostIcicles_) return;
    const size_t triangles = corners.size() / 9;
    std::vector<uint8_t> slope(triangles, 0);
    std::unordered_map<uint64_t, int> edges;
    std::unordered_set<uint64_t> faces;  // a face doubled (its back turned out): once
    std::vector<std::pair<float, float>> roofs;  // the sloped faces' corners seen from above
    for (size_t i = 0; i < triangles; ++i) {
        const float* t = corners.data() + 9 * i;
        float n[3];
        if (!sloped(t, n)) continue;
        uint64_t k[3] = {pointKey(t), pointKey(t + 3), pointKey(t + 6)};
        std::sort(k, k + 3);
        if (!faces.insert(mix(mix(k[0] * 31u + k[1]) * 31u + k[2])).second) continue;
        const float cx = (t[0] + t[3] + t[6]) / 3.0f, cz = (t[2] + t[5] + t[8]) / 3.0f;
        float floor = 0.0f;
        if (ground(cx, cz, floor) && floor - std::max(t[1], std::max(t[4], t[7])) >= kOverGround)
            for (int c = 0; c < 3; ++c) roofs.emplace_back(t[3 * c], t[3 * c + 2]);
        slope[i] = 1;
        for (int e = 0; e < 3; ++e) ++edges[edgeKey(t + 3 * e, t + 3 * ((e + 1) % 3))];
    }
    const std::vector<std::pair<float, float>> hull = hullOf(std::move(roofs));
    for (size_t i = 0; i < triangles && (bulbs_.size() < most_ || icicles_.size() < mostIcicles_); ++i) {
        if (!slope[i]) continue;
        const float* t = corners.data() + 9 * i;
        int top = 0;  // the corner highest up (least y); the other two the lowest edge
        for (int c = 1; c < 3; ++c)
            if (t[3 * c + 1] < t[3 * top + 1]) top = c;
        const float* p = t + 3 * ((top + 1) % 3);
        const float* q = t + 3 * ((top + 2) % 3);
        const float dx = q[0] - p[0], dz = q[2] - p[2], length = std::hypot(dx, dz);
        if (length < kLeastEave || std::fabs(q[1] - p[1]) > 0.15f * length + 0.05f) continue;  // short, not level
        if (std::min(p[1], q[1]) - t[3 * top + 1] < 0.5f) continue;                       // the slope above it
        if (edges[edgeKey(p, q)] != 1) continue;  // the roof goes on down past it
        const float mid[3] = {(p[0] + q[0]) * 0.5f, (p[1] + q[1]) * 0.5f, (p[2] + q[2]) * 0.5f};
        if (offHull(hull, p[0], p[2]) > kOuter || offHull(hull, q[0], q[2]) > kOuter ||
            offHull(hull, mid[0], mid[2]) > kOuter)
            continue;  // inside the roofs' outline
        float floor = 0.0f;
        if (!ground(mid[0], mid[2], floor) || floor - mid[1] < kOverGround) continue;
        float ux = dx / length, uz = dz / length;
        const float* a = p;
        const float* b = q;
        if (ux < 0.0f || (ux == 0.0f && uz < 0.0f)) {  // one way along any edge: the same keys from either face
            ux = -ux, uz = -uz;
            std::swap(a, b);
        }
        const float ta = a[0] * ux + a[2] * uz, tb = b[0] * ux + b[2] * uz;
        const float perp = -a[0] * uz + a[2] * ux;
        const int64_t way = std::lround(std::atan2(uz, ux) / 0.3926991f);
        for (int64_t k = int64_t(std::ceil(ta / kSpacing - 1e-3f));
             bulbs_.size() < most_ && k <= int64_t(std::floor(tb / kSpacing + 1e-3f)); ++k) {
            const float f = std::clamp((float(k) * kSpacing - ta) / std::max(tb - ta, 1e-4f), 0.0f, 1.0f);
            const float y = a[1] + (b[1] - a[1]) * f;
            uint64_t key = mix(uint64_t(k));
            key = mix(key ^ uint64_t(std::lround(perp / 2.0f)));
            key = mix(key ^ uint64_t(std::lround(y / 2.0f)));
            key = mix(key ^ uint64_t(way));
            if (!seen_.insert(key).second) continue;
            Bulb bulb;
            bulb.x = a[0] + (b[0] - a[0]) * f;
            bulb.y = y + kHang;
            bulb.z = a[2] + (b[2] - a[2]) * f;
            bulb.colour = int(mix(key) % uint64_t(kColours));
            bulb.phase = float(mix(key ^ 0x5bd1e995u) >> 40) / float(1 << 24);
            bulbs_.push_back(bulb);
        }
        // 3.0.25-beta.13: the icicles along it - keyed as the bulbs (their own steps), each kept, moved and sized by
        // its key's own numbers
        for (int64_t k = int64_t(std::ceil(ta / kIcicleStep - 1e-3f));
             icicles_.size() < mostIcicles_ && k <= int64_t(std::floor(tb / kIcicleStep + 1e-3f)); ++k) {
            const float f0 = std::clamp((float(k) * kIcicleStep - ta) / std::max(tb - ta, 1e-4f), 0.0f, 1.0f);
            uint64_t key = mix(uint64_t(k) ^ 0x1C1C1E5ull);
            key = mix(key ^ uint64_t(std::lround(perp / 2.0f)));
            key = mix(key ^ uint64_t(std::lround((a[1] + (b[1] - a[1]) * f0) / 2.0f)));
            key = mix(key ^ uint64_t(way));
            if (!seenIcicles_.insert(key).second) continue;
            const auto share = [&](uint64_t salt) { return float(mix(key ^ salt) >> 40) / float(1 << 24); };
            if (share(0xA5A5A5A5u) >= kIcicleShare) continue;
            const float off = (share(0x3C3C3C3Cu) - 0.5f) * 0.6f * kIcicleStep;
            const float f = std::clamp((float(k) * kIcicleStep + off - ta) / std::max(tb - ta, 1e-4f), 0.0f, 1.0f);
            const float r = share(0x0F0F0F0Fu);
            Icicle icicle;
            icicle.x = a[0] + (b[0] - a[0]) * f;
            icicle.y = a[1] + (b[1] - a[1]) * f;
            icicle.z = a[2] + (b[2] - a[2]) * f;
            icicle.length = kIcicleShortest + (kIcicleLongest - kIcicleShortest) * r * r * r;
            icicle.width = std::min(kIcicleWidest, 0.28f + 0.14f * icicle.length);
            icicle.phase = share(0x77777777u);
            icicles_.push_back(icicle);
        }
    }
}

}  // namespace uagfx::garlands
