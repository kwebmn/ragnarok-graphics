#include "core/light_patterns.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::light_patterns {

namespace {

constexpr float kTurn = 6.2831853f;
float frac(float v) { return v - std::floor(v); }
float soft(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

float hash(float x, float y) {
    float q[3] = {frac(x * 0.1031f), frac(y * 0.1031f), frac(x * 0.1031f)};
    const float d = q[0] * (q[1] + 33.33f) + q[1] * (q[2] + 33.33f) + q[2] * (q[0] + 33.33f);
    for (float& v : q) v += d;
    return frac((q[0] + q[1]) * q[2]);
}

float valueNoise(float x, float y) {
    const float ix = std::floor(x), iy = std::floor(y), fx = x - ix, fy = y - iy;
    const float ux = fx * fx * (3.0f - 2.0f * fx), uy = fy * fy * (3.0f - 2.0f * fy);
    const float a = hash(ix, iy), b = hash(ix + 1.0f, iy), c = hash(ix, iy + 1.0f), d = hash(ix + 1.0f, iy + 1.0f);
    const float bottom = a + (b - a) * ux, top = c + (d - c) * ux;
    return bottom + (top - bottom) * uy;
}

float moonGlade(float x, float z, float t) {
    const float px = (x + z) * 0.7071f / 105.0f + t * 0.017f, py = (z - x) * 0.7071f / 300.0f - t * 0.0056f;
    return soft(0.49f, 0.75f, 0.65f * valueNoise(px, py) + 0.35f * valueNoise(px * 2.03f + 1.7f, py * 2.03f - 0.9f));
}

float moonGladeShare(float distance) { return 1.0f - soft(600.0f, 2000.0f, distance); }

float bedLight(float x, float z, float t, float pixel) {
    // the ways a golden turn (2.39996) apart from 0.6 on
    static const float dir[6][2] = {{0.8253f, 0.5646f},  {-0.9900f, 0.1412f},  {0.6346f, -0.7728f},
                                    {0.0541f, 0.9985f},  {-0.7144f, -0.6998f}, {0.9994f, 0.0334f}};
    static const float len[6] = {13.1f, 10.7f, 8.9f, 7.3f, 6.1f, 5.3f};
    static const float speed[6] = {1.3f, 1.15f, 1.0f, 0.95f, 0.85f, 0.8f};
    // the whole of it bent to and fro: six waves alone come near themselves again within a pond
    const float px = x + 4.0f * std::sin(z / 25.0f + 0.3f * t), pz = z + 4.0f * std::sin(px / 30.0f - 0.25f * t + 1.0f);
    float s = 0.0f, c = 0.0f;
    for (int k = 0; k < 6; ++k) {
        const float a = kTurn / len[k] * (dir[k][0] * px + dir[k][1] * pz - speed[k] * t) + 1.7f * float(k);
        s += std::sin(a), c += std::cos(a);
    }
    const float line = std::max(1.0f - std::sqrt(std::fabs(s * c)) / 2.6f, 0.0f);
    const float net = 1.92f * line * line * line * line;
    return net + (kBedLightMean - net) * soft(0.5f, 2.0f, pixel);
}

}  // namespace uagfx::light_patterns
