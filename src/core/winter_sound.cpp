#include "core/winter_sound.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace uagfx::winter_sound {
namespace {

constexpr float kTwoPi = 6.2831853f;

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
};

float pole(float hz, int rate) { return 1.0f - std::exp(-kTwoPi * hz / float(rate)); }  // a one-pole low-pass's step

std::vector<int16_t> toPcm(const std::vector<float>& f, float peakWanted) {
    float peak = 1e-6f;
    for (float v : f) peak = std::max(peak, std::fabs(v));
    std::vector<int16_t> out(f.size());
    for (size_t i = 0; i < f.size(); ++i) out[i] = int16_t(std::lround(f[i] / peak * peakWanted));
    return out;
}

}  // namespace

float gainOf(const std::string& file) {
    std::string s(file);
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    auto has = [&](const char* w) { return s.find(w) != std::string::npos; };
    if (has("subterranean")) return 1.0f;  // under the ground there is no winter
    if (has("bird") || has("bug") || has("bee_") || has("_fly") || has("frog")) return 0.0f;
    if (has("brook") || has("water_fall") || has("waterfall")) return 0.4f;
    if (has("littlewaves")) return 0.6f;
    return 1.0f;
}

float gainIn(const std::string& file, float winter) {
    return 1.0f + (gainOf(file) - 1.0f) * std::clamp(winter, 0.0f, 1.0f);
}

std::vector<int16_t> windLoop(int rate) {
    const size_t n = size_t(rate) * size_t(kWindSeconds), fade = size_t(rate) / 2;
    std::vector<float> made(n + fade);
    Noise noise(7);
    float a = 0.0f, b = 0.0f, c = 0.0f;
    for (size_t i = 0; i < made.size(); ++i) {
        // the gusts: slow waves whose periods fit the loop (so they meet at its seam), 0.15 - 1
        const float t = float(i % n) / float(n);
        const float gust = 0.575f + 0.425f * (0.6f * std::sin(kTwoPi * t + 0.7f) + 0.4f * std::sin(kTwoPi * 3.0f * t));
        const float hz = 180.0f + 420.0f * gust;  // brighter as it blows harder
        const float k = pole(hz, rate);
        a += k * (noise.next() - a);
        b += k * (a - b);
        c += pole(hz * 0.5f, rate) * (b - c);
        made[i] = (b * 0.7f + c * 0.6f) * gust;
    }
    // the seam: the first half second faded in from what follows the end (that end's own continuation)
    std::vector<float> loop(made.begin(), made.begin() + std::ptrdiff_t(n));
    for (size_t i = 0; i < fade; ++i) {
        const float w = float(i) / float(fade);
        loop[i] = made[i] * w + made[n + i] * (1.0f - w);
    }
    return toPcm(loop, 12000.0f);
}

std::vector<int16_t> crunch(int rate, uint32_t seed) {
    const size_t n = size_t(float(rate) * 0.16f);
    Noise noise(seed + 101u);
    // the grains: the snow's crystals giving one after another under the foot - thick at first, then fewer
    std::vector<float> grains(n, 0.0f);
    const int count = 22 + int((noise.next() + 1.0f) * 6.0f);
    for (int g = 0; g < count; ++g) {
        const float u = (noise.next() + 1.0f) * 0.5f;
        const size_t at = size_t(u * u * 0.11f * float(rate));
        const float size = 0.4f + 0.6f * (noise.next() + 1.0f) * 0.5f;
        const float tau = 0.0012f * float(rate);
        for (size_t i = at; i < n && i < at + size_t(tau * 6.0f); ++i)
            grains[i] += size * std::exp(-float(i - at) / tau);
    }
    std::vector<float> f(n);
    float lo1 = 0.0f, lo2 = 0.0f;
    const float k1 = pole(3200.0f, rate), k2 = pole(900.0f, rate);
    for (size_t i = 0; i < n; ++i) {
        const float t = float(i) / float(rate);
        const float env = std::min(1.0f, t / 0.006f) * std::exp(-t / 0.04f);
        const float x = noise.next();
        lo1 += k1 * (x - lo1);
        lo2 += k2 * (x - lo2);
        f[i] = (lo1 - lo2) * grains[i] * env;  // a band of 0.9 - 3.2 kHz: a squeak, not a hiss
    }
    return toPcm(f, 14000.0f);
}

}  // namespace uagfx::winter_sound
