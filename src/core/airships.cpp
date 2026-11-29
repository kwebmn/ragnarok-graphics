#include "core/airships.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::airships {
namespace {

uint64_t mix(uint64_t x) {  // splitmix64's finaliser
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

float unit(uint64_t h, int k) {  // the k-th of four 16-bit parts of a hash, 0-1
    return float((h >> (16 * k)) & 0xFFFFu) / 65536.0f;
}

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

Pass passOf(uint32_t seed, int ship, int64_t number) {
    const uint64_t h = mix(mix(uint64_t(seed) << 32 ^ uint64_t(uint32_t(ship)) * 0x51ED27u) ^ uint64_t(number));
    Pass p;
    const float a = unit(h, 0) * 6.2831853f;
    p.way[0] = std::cos(a), p.way[1] = std::sin(a);
    p.off = (kNearest + unit(h, 1) * (kFarthest - kNearest)) * (unit(h, 3) < 0.5f ? -1.0f : 1.0f);
    p.height = kLowest + unit(h, 2) * (kHighest - kLowest);
    return p;
}

int64_t passAt(double seconds, int ship, double& along) {
    const double pass = double(kPassLength) / double(kSpeed);
    const double at = seconds / pass + double(ship) / double(kShips);
    const double number = std::floor(at);
    along = at - number;
    return int64_t(number);
}

float yawFor(float wayX, float wayZ) {
    // rsw's turn about y: x' = c x + s z, z' = -s x + c z - the nose (0, -1) goes to (-s, -c)
    return std::atan2(-wayX, -wayZ) * 180.0f / 3.14159265f;
}

Ship placeOn(const Pass& p, float placeX, float placeZ, float groundY, double along) {
    Ship s;
    const float left[2] = {-p.way[1], p.way[0]};
    const float t = float(along - 0.5) * kPassLength;
    s.pos[0] = placeX + left[0] * p.off + p.way[0] * t;
    s.pos[1] = groundY - p.height;  // up along -y
    s.pos[2] = placeZ + left[1] * p.off + p.way[1] * t;
    s.yaw = yawFor(p.way[0], p.way[1]);
    s.fade = smooth(float(along) / kFadeShare) * smooth(float(1.0 - along) / kFadeShare);
    return s;
}

}  // namespace uagfx::airships
