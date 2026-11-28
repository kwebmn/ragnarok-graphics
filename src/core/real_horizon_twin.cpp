#include "core/real_horizon_twin.hpp"

#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

#include "core/horizon_terrain.hpp"

namespace uagfx::realhz {
namespace {

uint8_t byteOf(float v) { return uint8_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

void rows(Strip& s, const horizon::Climate& c, float mapRadius, int steps, int row0, int row1) {
    const float pixelAngle = 6.2831853f / float(s.w);
    for (int y = row0; y < row1; ++y) {
        const float rise = horizon::riseOfRow((float(y) + 0.5f) / float(s.h));
        const float across = std::sqrt(std::max(0.0f, 1.0f - rise * rise));
        for (int x = 0; x < s.w; ++x) {
            const float a = 6.2831853f * (float(x) + 0.5f) / float(s.w);
            const float dx = std::cos(a) * across, dz = std::sin(a) * across;
            const horizon::Hit h = horizon::march(c, mapRadius, horizon::kEyeHeight, dx, rise, dz, steps, pixelAngle);
            if (h.coverage <= 0.0f) continue;
            const horizon::Vec3 n = horizon::normalAt(c, mapRadius, h.x, h.z, 0.8f + 0.0018f * h.distance);
            const horizon::Rgb al = horizon::albedoAt(c, h.x, h.z, h.height, n.y);
            float haze = horizon::hazeOf(c, h.distance, h.height);
            if (horizon::onSea(c, h.height)) haze = std::max(haze, horizon::seaShine(rise));
            const float cov = std::clamp(h.coverage, 0.0f, 1.0f);
            const size_t at = (size_t(y) * size_t(s.w) + size_t(x)) * 4;
            s.land[at] = byteOf(al.r * cov), s.land[at + 1] = byteOf(al.g * cov), s.land[at + 2] = byteOf(al.b * cov);
            s.land[at + 3] = byteOf(cov);
            s.light[at] = byteOf((n.x * 0.5f + 0.5f) * cov), s.light[at + 1] = byteOf((n.z * 0.5f + 0.5f) * cov);
            s.light[at + 2] = byteOf(cov), s.light[at + 3] = byteOf(haze * cov);
            s.depth[size_t(y) * size_t(s.w) + size_t(x)] = h.distance;
        }
    }
}

}  // namespace

void proceduralStrip(Strip& s, const horizon::Climate& c, float mapRadius, int steps, int threads) {
    const int bands = std::clamp(threads, 1, std::min(64, s.h));
    if (bands == 1) {
        rows(s, c, mapRadius, steps, 0, s.h);
        return;
    }
    std::vector<std::thread> pool;
    for (int b = 0; b < bands; ++b)
        pool.emplace_back([&, b] { rows(s, c, mapRadius, steps, s.h * b / bands, s.h * (b + 1) / bands); });
    for (std::thread& t : pool) t.join();
}

}  // namespace uagfx::realhz
