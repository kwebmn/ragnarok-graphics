#pragma once
#include "core/next_step.hpp"

namespace uagfx::win {

// A way a window of ours shows on the minimap and the ground, from its button's press on: from one goal to the next,
// kept over the changes of map (core/next_step wayTurn; the newcomer's card's of 3.0.27-beta.89, since .92 the quests'
// too). Taken away by the player - its cross in the tracker, another way set - it is theirs again. One at a time: the
// one begun last. On the game's thread.
class WayLead {
public:
    explicit WayLead(const char* who) : who_(who) {}
    void start();
    void stop();  // and its way taken off
    void end() { on_ = false, led_ = nextstep::Goal{}; }  // the way left to the player
    bool on() const { return on_; }
    // Each frame while on: `now` where the character was last looked at, `goal` where to ("" map: nowhere - stopped).
    // False: the character stands on another map already - to be looked at anew before the next frame
    bool frame(const nextstep::Now& now, const nextstep::Goal& goal);

private:
    const char* who_;
    bool on_ = false;
    nextstep::Goal led_;
};

}  // namespace uagfx::win
