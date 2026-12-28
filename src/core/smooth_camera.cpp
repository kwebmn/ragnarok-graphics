#include "core/smooth_camera.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::smoothcam {

float share(double dtMs, double tauMs) {
    if (!(dtMs >= 0.0) || !(tauMs > 0.0)) return kGameShare;
    return float(std::clamp(1.0 - std::exp(-dtMs / tauMs), 0.0, 1.0));
}

float followShare(double dtMs) {
    static const double tau = -kStepMs / std::log(1.0 - double(kGameShare));
    return share(dtMs, tau);
}

Shares sharesOf(bool smooth, bool even, double dtMs) {
    Shares s;
    if (even) s.turn = s.follow = followShare(dtMs);
    if (smooth) s.turn = share(dtMs);
    return s;
}

std::array<uint8_t, 6> fmulAt(uint32_t address) {
    return {0xD8, 0x0D, uint8_t(address), uint8_t(address >> 8), uint8_t(address >> 16), uint8_t(address >> 24)};
}

std::array<uint8_t, 5> callTo(uint32_t from, uint32_t to) {
    const uint32_t rel = to - (from + 5);
    return {0xE8, uint8_t(rel), uint8_t(rel >> 8), uint8_t(rel >> 16), uint8_t(rel >> 24)};
}

}  // namespace uagfx::smoothcam
