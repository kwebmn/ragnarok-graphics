#include "core/fine_clock.hpp"

namespace uagfx::fineclock {

uint32_t Clock::at(uint32_t windows, int64_t ticks, bool on) {
    if (!begun_) {
        begun_ = true;
        from_ = ticks;
        base_ = last_ = windows;
        return windows;
    }
    uint32_t now = base_ + uint32_t((ticks - from_) * 1000 / perSecond_);
    if (!on || ticks < from_) now = windows;
    // Windows' clock moved on without the counter (or drifted): from it anew. Ahead of it the count stands till then
    const int32_t behind = int32_t(windows - now);
    if (!on || behind > kApartMs || behind < -kApartMs) {
        from_ = ticks;
        base_ = windows;
        now = windows;
    }
    if (int32_t(now - last_) < 0) return last_;
    return last_ = now;
}

}  // namespace uagfx::fineclock
