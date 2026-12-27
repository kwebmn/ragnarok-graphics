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

}  // namespace uagfx::snowlight
