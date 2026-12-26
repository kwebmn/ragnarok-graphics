#include "core/small_world.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::smallworld {

namespace {
// 1 - z goes as one over the distance: within a tenth of each other the four are taken for one surface - level ground
// seen along it goes on by more than a roof's edge stands over the street (small_lift_ps has the same)
constexpr float kOneSurface = 1.1f;
}  // namespace

double shareOf(int worldScale, const light::Overrides& o, bool direct3D11) {
    return direct3D11 || o.superLight ? std::min(worldScale, o.worldScaleMax) / 100.0 : 1.0;
}

bool wanted(double share, bool upscaled, int samples, int width, int height) {
    if (upscaled || samples > 1) return false;
    const Size s = sizeOf(width, height, share);
    return s.width < width && s.height < height;
}

Size sizeOf(int width, int height, double share) {
    return {int(std::ceil(width * share - 1e-6)), int(std::ceil(height * share - 1e-6))};
}

Pixel pixelOf(const float z[4], float fx, float fy) {
    Pixel out;
    const int nearest = (fx >= 0.5f ? 1 : 0) + (fy >= 0.5f ? 2 : 0);
    out.z = z[nearest];
    if (out.z >= 1.0f) {
        out.w[nearest] = 1.0f;
        return out;
    }
    const float w[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), (1.0f - fx) * fy, fx * fy};
    float sum = 0.0f;
    for (int i = 0; i < 4; ++i) sum += out.w[i] = z[i] < 1.0f ? w[i] : 0.0f;
    for (float& v : out.w) v /= sum;
    const float lo = std::min({z[0], z[1], z[2], z[3]}), hi = std::max({z[0], z[1], z[2], z[3]});
    if (1.0f - lo <= kOneSurface * (1.0f - hi)) out.z = w[0] * z[0] + w[1] * z[1] + w[2] * z[2] + w[3] * z[3];
    return out;
}

}  // namespace uagfx::smallworld
