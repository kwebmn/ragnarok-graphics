#include "core/airships.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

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

Pass passOf(uint32_t seed, int ship, int64_t number, int variant) {
    const uint64_t base = mix(mix(uint64_t(seed) << 32 ^ uint64_t(uint32_t(ship)) * 0x51ED27u) ^ uint64_t(number));
    const uint64_t h = variant ? mix(base ^ uint64_t(uint32_t(variant)) * 0xD1B54A32D192ED03ull) : base;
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

bool shipAt(const Flight& f, double seconds, Ship& out) {
    const double along = (seconds - f.begun) / passSeconds();
    if (along < 0.0 || along > 1.0) return false;
    out = placeOn(f.pass, f.place[0], f.place[1], f.ground, along);
    return true;
}

namespace {

size_t meetings(const Flight& a, const Flight& b) {  // the looks at which they are too near
    const double from = std::max(a.begun, b.begun), to = std::min(a.begun, b.begun) + passSeconds();
    size_t met = 0;
    for (double t = from; t <= to + 1e-9; t += kGapStep) {
        Ship sa, sb;
        if (!shipAt(a, std::min(t, to), sa) || !shipAt(b, std::min(t, to), sb)) continue;
        const float across = std::hypot(sa.pos[0] - sb.pos[0], sa.pos[2] - sb.pos[2]);
        met += across < kGapAcross && std::fabs(sa.pos[1] - sb.pos[1]) < kGapHeight ? 1 : 0;
    }
    return met;
}

}  // namespace

bool clear(const Flight& a, const Flight& b) { return meetings(a, b) == 0; }

Flight clearFlight(uint32_t seed, int ship, int64_t number, float placeX, float placeZ, float ground, double begun,
                   const std::vector<Flight>& others) {
    Flight best;
    size_t bestMet = SIZE_MAX;
    for (int v = 0; v < kVariants; ++v) {
        Flight f;
        f.pass = passOf(seed, ship, number, v);
        f.place[0] = placeX, f.place[1] = placeZ, f.ground = ground, f.begun = begun;
        size_t met = 0;
        for (const Flight& o : others) met += meetings(f, o);
        if (met == 0) return f;
        if (met < bestMet) best = f, bestMet = met;
    }
    return best;
}

}  // namespace uagfx::airships
