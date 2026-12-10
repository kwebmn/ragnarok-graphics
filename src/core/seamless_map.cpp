#include "core/seamless_map.hpp"

namespace uagfx::seamless {

bool Hold::frame(double ms, bool on, bool loading, bool world) {
    endedMs_ = -1.0;
    endedLong_ = false;
    if (!loading) {
        if (holding_) endedMs_ = ms - from_;  // the new map's world: shown
        inLoad_ = holding_ = false;
        lastWorld_ = world;
        return false;
    }
    if (!inLoad_) {  // the load's first frame: held when the world was on the screen before it
        inLoad_ = true;
        holding_ = on && lastWorld_;
        from_ = ms;
        lastWorld_ = false;
    }
    if (holding_ && (!on || ms - from_ >= kMostMs)) {  // the game's loading picture from now on, to the load's end
        holding_ = false;
        endedMs_ = ms - from_;
        endedLong_ = on;
    }
    return holding_;
}

}  // namespace uagfx::seamless
