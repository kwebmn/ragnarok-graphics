#include "core/coasts.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/horizon_terrain.hpp"

namespace uagfx::coasts {

namespace {

constexpr int kStep = 4;         // the fields' places are so many corners apart
constexpr float kNone = 1.0e9f;  // no corner of the kind
// a place's way aside: by kNear of its way off the edges, no more than kNearMost cells, in waves of kNearWave; and in
// slow bends by kFar of it, kFarMost, kFarWave
constexpr float kNear = 0.5f, kNearMost = 16.0f, kNearWave = 30.0f;
constexpr float kFar = 0.25f, kFarMost = 40.0f, kFarWave = 80.0f;
constexpr float kRipple = 16.0f;  // the waves of the capes' and bays' ripples

float noise(float x, float y, float wave, uint32_t seed) {  // -1 to 1
    return horizon::fbm(x / wave, y / wave, 2, seed) / 0.75f;
}

}  // namespace

Field::Field(int x0, int y0, int across, int down, uint32_t seed)
    : x0_(x0), y0_(y0), across_(across), down_(down), seed_(seed) {
    wide_ = (across - 1 + kStep - 1) / kStep + 1, deep_ = (down - 1 + kStep - 1) / kStep + 1;
    for (std::vector<float>& of : off_) of.assign(size_t(wide_) * size_t(deep_), kNone);
}

void Field::tell(int x, int y, End end) {
    if (x < x0_ || y < y0_ || x >= x0_ + across_ || y >= y0_ + down_) return;
    told_ = true;
    for (int k = 0; k < 4; ++k) {  // the places round it
        const int px = (x - x0_) / kStep + (k & 1), py = (y - y0_) / kStep + (k >> 1);
        if (px >= wide_ || py >= deep_) continue;
        float& off = off_[size_t(end)][size_t(py) * size_t(wide_) + size_t(px)];
        off = std::min(off, std::hypot(float(px * kStep + x0_ - x), float(py * kStep + y0_ - y)));
    }
}

void Field::spread() {
    for (std::vector<float>& of : off_) {
        if (!told_) of.clear();
        if (of.empty()) continue;
        const auto from = [&](int x, int y, int dx, int dy) {  // chamfer, two sweeps
            if (x + dx < 0 || y + dy < 0 || x + dx >= wide_ || y + dy >= deep_) return;
            float& off = of[size_t(y) * size_t(wide_) + size_t(x)];
            off = std::min(off, of[size_t(y + dy) * size_t(wide_) + size_t(x + dx)] +
                                    float(kStep) * (dx && dy ? 1.41421356f : 1.0f));
        };
        for (int y = 0; y < deep_; ++y)
            for (int x = 0; x < wide_; ++x) from(x, y, -1, 0), from(x, y, 0, -1), from(x, y, -1, -1), from(x, y, 1, -1);
        for (int y = deep_; y-- > 0;)
            for (int x = wide_; x-- > 0;) from(x, y, 1, 0), from(x, y, 0, 1), from(x, y, 1, 1), from(x, y, -1, 1);
    }
}

float Field::offOf(End end, float x, float y) const {
    const std::vector<float>& of = off_[size_t(end)];
    const float fx = std::clamp((x - float(x0_)) / float(kStep), 0.0f, float(wide_ - 1));
    const float fy = std::clamp((y - float(y0_)) / float(kStep), 0.0f, float(deep_ - 1));
    const int px = std::min(int(fx), std::max(wide_ - 2, 0)), py = std::min(int(fy), std::max(deep_ - 2, 0));
    const float u = fx - float(px), v = fy - float(py);
    const auto at = [&](int i, int j) {
        return of[size_t(std::min(j, deep_ - 1)) * size_t(wide_) + size_t(std::min(i, wide_ - 1))];
    };
    const float a = at(px, py), b = at(px + 1, py), c = at(px, py + 1), d = at(px + 1, py + 1);
    return (a + (b - a) * u) * (1.0f - v) + (c + (d - c) * u) * v;
}

float Field::off(float x, float y) const {
    return std::min({offOf(End::kDry, x, y), offOf(End::kNeither, x, y), offOf(End::kSea, x, y)});
}

float Field::in(End from, float x, float y) const {
    const float off = offOf(from, x, y);
    if (off >= kMost + kPast) return -kPast;
    const float other = std::min(offOf(End::kNeither, x, y), offOf(from == End::kDry ? End::kSea : End::kDry, x, y));
    const uint32_t seed = seed_ + (from == End::kDry ? 1901u : 2003u);
    // most of them well apart, and with ripples where they stay near the least or the most
    const float t = 0.4f * std::tanh(2.2f * noise(x, y, kWave, seed) - 0.1f) + 0.1f * noise(x, y, kRipple, seed + 7u);
    const float wide = kLeast + (kMost - kLeast) * (0.5f + t);
    return std::max(std::min(wide, kSide * other) - off, -kPast);
}

void Field::bend(float off, float& x, float& y) const {
    const float near = std::min(kNear * off, kNearMost), far = std::min(kFar * off, kFarMost);
    const float dx = near * noise(x, y, kNearWave, seed_ + 1601u) + far * noise(x, y, kFarWave, seed_ + 1702u);
    const float dy = near * noise(x, y, kNearWave, seed_ + 1753u) + far * noise(x, y, kFarWave, seed_ + 1854u);
    x = std::clamp(x + dx, float(x0_), float(x0_ + across_ - 1));
    y = std::clamp(y + dy, float(y0_), float(y0_ + down_ - 1));
}

}  // namespace uagfx::coasts
