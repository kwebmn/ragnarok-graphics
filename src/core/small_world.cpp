#include "core/small_world.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::smallworld {

double shareOf(int worldScale, const light::Overrides& o) { return std::min(worldScale, o.worldScaleMax) / 100.0; }

int drawnScale(int worldScale, const Cap& cap) {
    return cap.from != 0 && cap.from == worldScale ? std::min(worldScale, cap.to) : worldScale;
}

Step lower(int worldScale, int drawn, bool can, double gpuMs, Cap& cap) {
    if (cap.from != 0 && cap.from != worldScale) cap = Cap{};  // moved by hand meanwhile: a new step from it
    if (cap.refused || !can) return Step::None;
    if (cap.from != 0 && cap.beforeMs >= 0 && gpuMs >= 0 && gpuMs > cap.beforeMs * 0.95) {
        cap = Cap{worldScale, worldScale, -1, true};
        return Step::Back;
    }
    const int to = drawn > 75 ? 75 : 50;
    if (drawn <= to) return Step::None;
    cap = Cap{worldScale, to, gpuMs, false};
    return Step::Lower;
}

double shareOn(double share, bool software) { return software ? 1.0 : share; }

bool wanted(double share, bool upscaled, int samples, int width, int height) {
    if (upscaled || samples > 1) return false;
    const Size s = sizeOf(width, height, share);
    return s.width < width && s.height < height;
}

Size sizeOf(int width, int height, double share) {
    return {int(std::ceil(width * share - 1e-6)), int(std::ceil(height * share - 1e-6))};
}

}  // namespace uagfx::smallworld
