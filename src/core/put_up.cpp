#include "core/put_up.hpp"

#include <algorithm>

namespace uagfx::putup {

double mostMs(int pictures, double lastMs, double workMs) {
    if (pictures == 1) return kFirstMs;
    return std::clamp(kOfSpare * (lastMs - workMs), kSeenMs, kMostSeenMs);
}

Go next(const Now& now, uint64_t bytes) {
    if (now.ms >= now.most) return Go::Stop;
    // the first into a list whatever its size: a world comes up on the slowest computer too
    if (now.inList == 0) return Go::Put;
    if (now.behind) return Go::Stop;
    if (now.room >= bytes + kKept) return Go::Put;
    return now.first ? Go::AnotherList : Go::Stop;
}

bool apart(const Now& now) { return !now.first && now.ms > 0.5; }

bool uses(const Pause& p) { return p.loading && p.wanted && (p.taken ? !p.up : p.coming); }

bool comesSoon(const Coming& c) {
    return c.wide && c.wanted && (c.reading || (c.read && !c.up && !c.refused));
}

}  // namespace uagfx::putup
