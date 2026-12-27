#include "core/finer.hpp"

#include <algorithm>

namespace uagfx::finer {

int judge(State& s, const Window& w) {
    if (!w.on || s.level > w.most) {
        const bool was = s.level > 0;
        s.level = s.slow = s.calm = 0;
        return was ? -1 : 0;
    }
    if (w.gpuMs < 0 || w.fps <= 0) return 0;
    const double frame = 1000.0 / w.fps;
    if (s.level > 0 && (w.gpuMs > 0.9 * frame || (w.seen < 0.9 * w.fps && w.gpuMs > kRoom * frame))) {
        s.calm = 0;
        if (++s.slow < 2) return 0;
        s.slow = 0;
        --s.level;
        s.notTill = w.nowMs + (uint64_t(60000) << std::min(s.fell, 4));
        ++s.fell;
        return -1;
    }
    s.slow = 0;
    if (s.level >= w.most || w.nowMs < s.notTill || w.gpuMs * w.grows > kRoom * frame || w.seen < 0.9 * w.fps) {
        s.calm = 0;
        return 0;
    }
    if (++s.calm < 2) return 0;
    s.calm = 0;
    ++s.level;
    return 1;
}

int steps(bool dlss, bool dlaa, int renderScale) {
    if (dlss) return dlaa ? 0 : 1;
    return renderScale >= 100 && renderScale < 200 ? 1 : 0;  // lowered on purpose: none
}

int scaleAt(int renderScale, int level) { return level > 0 ? 200 : renderScale; }

double growth(bool dlss, int renderScale) {
    if (dlss) return 1.6;  // from Quality: the smaller part of its work is the world's pixels
    return 1.0 + kByPixels * (40000.0 / (double(renderScale) * double(renderScale)) - 1.0);
}

}  // namespace uagfx::finer
