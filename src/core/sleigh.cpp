#include "core/sleigh.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::sleigh {
namespace {

constexpr float kPi = 3.14159265f, kTwoPi = 6.2831853f;

uint64_t mix(uint64_t x) {  // splitmix64's finish
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
float unit(uint64_t h, int k) {  // 0 - 1, the k-th of a pass's
    return float(mix(h + uint64_t(k) * 0x9E3779B97F4A7C15ull) >> 40) / 16777216.0f;
}
float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

struct Noise {  // xorshift32: -1 to 1, the same from the same seed
    uint32_t s;
    explicit Noise(uint32_t seed) : s(seed * 2654435761u + 0x9E3779B9u) {
        if (!s) s = 1;
    }
    float next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return float(s) / 2147483648.0f - 1.0f;
    }
    float unit() { return 0.5f * (next() + 1.0f); }
};

// one small bell struck at sample `at` (wrapped round the loop's `n`): its partials (a bell's, not a string's) each
// dying away, the higher ones sooner; the ones past the rate's half left out
void strike(std::vector<float>& into, size_t n, int rate, size_t at, float hz, float loud, float decay) {
    static const float kRatio[4] = {1.0f, 2.32f, 4.25f, 6.63f}, kLoud[4] = {1.0f, 0.55f, 0.3f, 0.16f};
    const size_t length = std::min(n, size_t(decay * 6.0f * float(rate)));
    for (int p = 0; p < 4; ++p) {
        const float f = hz * kRatio[p];
        if (f > 0.45f * float(rate)) break;
        // r^i sin(w i) by its recurrence: y(i) = 2 r cos(w) y(i-1) - r^2 y(i-2)
        const double w = double(kTwoPi) * double(f) / double(rate);
        const double r = std::exp(-(1.0 + 0.7 * double(p)) / (double(decay) * double(rate)));
        const double a = 2.0 * r * std::cos(w), b = r * r;
        double y2 = 0.0, y1 = double(loud * kLoud[p]) * r * std::sin(w);
        for (size_t i = 1; i < length; ++i) {
            into[(at + i) % n] += float(y1);
            const double y = a * y1 - b * y2;
            y2 = y1;
            y1 = y;
        }
    }
}

}  // namespace

int64_t passAt(double seconds, double& along) {
    const double number = std::floor(seconds / kEvery), into = seconds - number * kEvery;
    along = 0.0;
    if (into < 0.0 || into >= passSeconds()) return -1;
    along = into / passSeconds();
    return int64_t(number);
}

double summon(double now, double shift) {
    const double next = std::floor((now + shift) / kEvery) + 1.0;  // the pass after the one now (or the last)
    return next * kEvery + kCalledAlong * passSeconds() - now;
}

bool leftToRight(int64_t number) { return (mix(uint64_t(number) * 0xD6E8FEB86659FD93ull + 0x5EED) >> 17 & 1) != 0; }

Pass passOf(int64_t number, float forwardX, float forwardZ) {
    float f[2] = {0.0f, 1.0f};
    const float len = std::hypot(forwardX, forwardZ);
    if (len > 1e-6f) f[0] = forwardX / len, f[1] = forwardZ / len;
    const uint64_t h = mix(uint64_t(number) ^ 0x51E16A5ull);
    // across the sight, to its right or its left, leaning up to kAcross either way
    const float side = leftToRight(number) ? 1.0f : -1.0f;
    const float across[2] = {f[1] * side, -f[0] * side};
    const float lean = (unit(h, 1) * 2.0f - 1.0f) * kAcross * kPi / 180.0f, c = std::cos(lean), s = std::sin(lean);
    Pass p;
    p.way[0] = c * across[0] - s * across[1];
    p.way[1] = s * across[0] + c * across[1];
    const float ahead = kNearest + unit(h, 2) * (kFarthest - kNearest);
    p.middle[0] = f[0] * ahead;
    p.middle[1] = f[1] * ahead;
    p.height = kLowest + unit(h, 3) * (kHighest - kLowest);
    return p;
}

Sleigh placeOn(const Pass& p, float placeX, float placeZ, float groundY, double along, double seconds) {
    Sleigh s;
    const float t = float(along - 0.5) * kPassLength;
    const float bob = std::sin(kTwoPi * float(std::fmod(seconds * 0.35, 1.0)));
    s.pos[0] = placeX + p.middle[0] + p.way[0] * t;
    s.pos[1] = groundY - p.height - kBob * bob;  // up along -y
    s.pos[2] = placeZ + p.middle[1] + p.way[1] * t;
    // rsw's turn about y: x' = c x + s z, z' = -s x + c z - the nose (-1, 0) goes to (-c, s)
    s.yaw = std::atan2(p.way[1], -p.way[0]) * 180.0f / kPi;
    s.fade = smooth(float(along) / kFadeShare) * smooth(float(1.0 - along) / kFadeShare);
    return s;
}

const std::vector<Rider>& riders() {
    // the front's board at x -5, the sack from +5: Santa's feet on the seat, his legs behind the sides
    static const std::vector<Rider> kRiders = {
        {Who::Reindeer, {-31.0f, -2.0f, -4.5f}, 0.0f},  {Who::Reindeer, {-31.0f, -2.0f, 4.5f}, 0.5f},
        {Who::Reindeer, {-44.0f, -2.0f, -4.5f}, 0.25f}, {Who::Reindeer, {-44.0f, -2.0f, 4.5f}, 0.75f},
        {Who::Santa, {1.5f, -6.0f, 0.0f}, 0.0f},
    };
    return kRiders;
}

int facing(float headingX, float headingZ) {
    const float len = std::hypot(headingX, headingZ);
    const bool away = len > 1e-6f && headingZ / len > 0.55f;
    if (headingX < 0.0f) return away ? 3 : 1;
    return away ? 5 : 7;
}

std::vector<int16_t> bellsLoop(int rate) {
    const size_t n = size_t(double(rate) * kBellsSeconds + 0.5);
    std::vector<float> made(n, 0.0f);
    Noise noise(12);
    // the jingle under it all: the bells never quite still while the team runs
    const size_t jingles = size_t(26.0 * kBellsSeconds);
    for (size_t k = 0; k < jingles; ++k) {
        const size_t at = size_t(noise.unit() * float(n)) % n;
        strike(made, n, rate, at, 2600.0f + 1800.0f * noise.unit(), 0.12f + 0.08f * noise.unit(),
               0.035f + 0.03f * noise.unit());
    }
    // the bounds: eight to the loop, each a shake and a second one after it (ching-ching), a handful of bells each;
    // none at the seam (it falls on the jingle)
    for (int bound = 0; bound < 8; ++bound) {
        const double at = (0.2 + double(bound) * kBellsSeconds / 8.0) * double(rate);
        for (int shake = 0; shake < 2; ++shake) {
            const double from = at + (shake ? 0.11 : 0.0) * double(rate);
            const float loud = shake ? 0.75f : 1.0f;
            for (int bell = 0; bell < 5; ++bell) {
                const size_t when = size_t(from + double(noise.unit()) * 0.015 * double(rate)) % n;
                strike(made, n, rate, when, 2400.0f + 1800.0f * noise.unit(), loud * (0.6f + 0.4f * noise.unit()),
                       0.05f + 0.04f * noise.unit());
            }
            for (size_t i = 0; i < size_t(rate) / 125; ++i)  // the rattle of the shake, 8 ms of it
                made[(size_t(from) + i) % n] += 0.25f * loud * noise.next() * (1.0f - float(i) * 125.0f / float(rate));
        }
    }
    float peak = 1e-6f;
    for (float v : made) peak = std::max(peak, std::fabs(v));
    std::vector<int16_t> out(n);
    for (size_t i = 0; i < n; ++i) out[i] = int16_t(std::lround(made[i] / peak * 22000.0f));
    return out;
}

float bellsGain(double along) {
    if (along <= 0.0 || along >= 1.0) return 0.0f;
    const double x = std::min(along, 1.0 - along);  // the same either side of the middle
    return float(std::pow(std::sin(3.14159265358979 * x), 1.5));
}

float bellsAzimuth(double along, bool leftToRight) {
    return float(along - 0.5) * 2.0f * kBellsSide * (leftToRight ? 1.0f : -1.0f);
}

}  // namespace uagfx::sleigh
