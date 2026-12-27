#include "core/screen_rate.hpp"

#include <algorithm>

namespace uagfx::screenrate {

int judge(State& s, const Window& w) {
    const bool can = w.on && w.fpsLimit > 0 && w.hz > w.fpsLimit + 2 && !w.battery;
    if (!can) {
        const bool was = s.up;
        s.up = false;
        s.slow = 0;
        return was ? -1 : 0;
    }
    if (!s.up) {
        if (w.nowMs < s.notTill || w.gpuMs < 0 || w.gpuMs > kRoom * 1000.0 / w.hz) return 0;
        if (w.fps < 0.93 * w.fpsLimit) return 0;  // the processor does not hold even this
        s.up = true;
        s.slow = 0;
        return 1;
    }
    s.slow = w.fps < kHeld * w.hz ? s.slow + 1 : 0;
    if (s.slow < 3) return 0;
    s.up = false;
    s.slow = 0;
    s.notTill = w.nowMs + (kWaitMs << std::min(s.fell, 4));
    ++s.fell;
    return -1;
}

int limit(int fpsLimit, int hz, bool vsync, const State& s) {
    if (!s.up || fpsLimit <= 0 || hz <= fpsLimit) return fpsLimit;
    return vsync ? hz + std::max(hz / 20, 3) : hz;
}

}  // namespace uagfx::screenrate
