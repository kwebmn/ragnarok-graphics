#include "core/snow_light.hpp"

#include <algorithm>

namespace uagfx::snowlight {
namespace {
float eased(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
}  // namespace

Size quarterOf(int width, int height) { return {std::max(1, (width + 3) / 4), std::max(1, (height + 3) / 4)}; }

Size wideOf(int width, int height) {
    const Size q = quarterOf(width, height);
    return {std::max(1, (q.width + 7) / 8), std::max(1, (q.height + 7) / 8)};
}

float frostOf(float up, float green, float high) { return 0.8f * eased(0.04f, 0.30f, up) * green * high; }

float roofHoldOf(float up, float round, float ragged) {
    return eased(0.3f, 0.6f, 0.5f * (up + round) + 0.3f * ragged);
}

float turfOf(float red, float green, float blue, float up, float over) {
    const float turf = eased(0.24f, 0.38f, (green - blue) / std::max(green, 0.02f)) *
                       eased(0.90f, 0.96f, green / std::max(red, 0.02f));
    return 0.92f * turf * eased(0.08f, 0.17f, up) * eased(0.2f, 0.7f, over) * (1.0f - eased(8.0f, 14.0f, over));
}

}  // namespace uagfx::snowlight
