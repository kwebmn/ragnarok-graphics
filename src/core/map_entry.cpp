#include "core/map_entry.hpp"

#include "core/login_exe.hpp"

namespace uagfx::map_entry {

uint64_t carriedHoldMs(uint64_t untilWallS, uint64_t wallNowS) {
    if (untilWallS <= wallNowS) return 0;
    const uint64_t left = (untilWallS - wallNowS) * 1000;
    return left < kLongestHoldMs ? left : kLongestHoldMs;
}

Step Guard::frame(const Seen& s, uint64_t now, bool patient) {
    if (s.loginMode && s.state == login_exe::kStateEntering) {
        if (!entering_) {
            entering_ = true;
            since_ = now;
            reconnects_ = 0;
        }
        if (s.failed && patient && reconnects_ < kMaxReconnects) {
            ++reconnects_;
            return Step::Reconnect;
        }
        return Step::None;
    }
    if (entering_) {
        entering_ = false;
        // still on the login screens: the entry failed (3.0.27-beta.40: 30 s, the client came or not); else on the map
        holdUntil_ = s.loginMode ? since_ + kFailedEntryHoldMs : 0;
    }
    return Step::None;
}

}  // namespace uagfx::map_entry
