#include "core/land_patches.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::landpatches {
namespace {

uint32_t hash(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 0x9E3779B1u ^ uint32_t(y) * 0x85EBCA77u ^ (seed + 0xC2B2AE3Du) * 0x27D4EB2Fu;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
    return h;
}

float part(uint32_t h) { return float(h & 0xFFFFu) / 65536.0f; }  // of its lower half: 0 - 1

float noise(float x, float y, uint32_t seed) {  // 0 - 1, smooth, a wave a unit
    const float ix = std::floor(x), iy = std::floor(y);
    const auto eased = [](float t) { return t * t * (3.0f - 2.0f * t); };
    const float fx = eased(x - ix), fy = eased(y - iy);
    const auto v = [&](int a, int b) { return part(hash(int(ix) + a, int(iy) + b, seed)); };
    const float low = v(0, 0) + (v(1, 0) - v(0, 0)) * fx, high = v(0, 1) + (v(1, 1) - v(0, 1)) * fx;
    return low + (high - low) * fy;
}

constexpr int32_t kRow = 1 << 14;  // a patch's number: its place in their lattice, a row and one in it

}  // namespace

Shares at(float x, float y, float off, float deep, uint32_t seed) {
    Shares out;
    const float bx = (noise(x / kWave, y / kWave, seed + 1u) - 0.5f) * kBend;
    const float by = (noise(x / kWave, y / kWave, seed + 2u) - 0.5f) * kBend;
    float turned = std::clamp(0.5f + (off - kStraight + bx) / kSoft, 0.0f, 1.0f);
    if (deep > 0.0f) turned *= std::clamp(0.5f + (kDeep - deep) / kDim, 0.0f, 1.0f);
    // the nearest patch of each kind, a kind every second place of the lattice both ways
    float away[4] = {1e9f, 1e9f, 1e9f, 1e9f}, least = 1e9f;
    int32_t which[4] = {};
    const float px = (x + bx) / kWide, py = (y + by) / kWide;
    const int cx = int(std::floor(px)), cy = int(std::floor(py));
    for (int j = cy - 1; j <= cy + 1; ++j)
        for (int i = cx - 1; i <= cx + 1; ++i) {
            const uint32_t h = hash(i, j, seed);
            const float mx = float(i) + 0.2f + 0.6f * part(h), my = float(j) + 0.2f + 0.6f * part(h >> 16);
            const float d = std::hypot(px - mx, py - my) * kWide;
            const int kind = (i & 1) + 2 * (j & 1);
            if (d < away[kind]) away[kind] = d, which[kind] = j * kRow + i;
            least = std::min(least, d);
        }
    float by_[kMost] = {1.0f - turned}, sum = 0.0f, all = 0.0f;
    for (int k = 0; k < 4; ++k) sum += by_[1 + k] = std::max(0.0f, 1.0f - (away[k] - least) / kSoft);
    for (int k = 1; k < kMost; ++k) by_[k] *= turned / sum;
    for (float& b : by_) all += b = b < kLeast ? 0.0f : b;
    for (int k = 0; k < kMost; ++k)
        if (by_[k] > 0.0f)
            out.kind[out.n] = uint8_t(k), out.patch[out.n] = k ? which[k - 1] : 0, out.share[out.n++] = by_[k] / all;
    return out;
}

void turn(int32_t patch, float& u, float& v) {
    const uint32_t h = hash(patch, 1, 0x51ED270Bu), more = hash(patch, 2, 0x51ED270Bu);
    const float way = 6.2831853f * part(h), c = std::cos(way), s = std::sin(way);
    const float a = u * c - v * s, b = u * s + v * c;
    u = a + part(more), v = b + part(more >> 16);
}

}  // namespace uagfx::landpatches
