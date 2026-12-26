#include "core/next_map.hpp"

#include <algorithm>
#include <cstdlib>

#include "core/outdoors.hpp"

namespace uagfx::nextmap {

const std::string& Chooser::at(const std::string& here, const std::vector<Door>& doors, int x, int y) {
    if (here != here_) here_ = here, next_.clear();
    const Door* best = nullptr;
    float bestWalk = kReach, keptWalk = kKeep;
    bool bestSky = false, kept = false;
    for (const Door& d : doors) {
        if (d.to.empty() || d.to == here) continue;
        const int dx = std::abs(d.x - x), dy = std::abs(d.y - y);
        const float walk = float(std::max(dx, dy)) + 0.4f * float(std::min(dx, dy));  // a step aslant: 1.4 of one
        if (d.to == next_ && walk <= keptWalk) keptWalk = walk, kept = true;
        const bool sky = outdoors(d.to);
        if (sky < bestSky || walk > (sky > bestSky ? kReach : bestWalk)) continue;
        best = &d, bestWalk = walk, bestSky = sky;
    }
    if (!kept) next_.clear();
    const bool sky = outdoors(next_);
    if (best && (next_.empty() || bestSky > sky || (bestSky == sky && bestWalk * kNearer + kNearerBy < keptWalk)))
        next_ = best->to;
    return next_;
}

WhyNot whyNot(const Machine& m, bool begun) {
    if (m.threads < kThreads) return WhyNot::Threads;
    if (m.battery) return WhyNot::Battery;
    return m.freeMb < (begun ? kLeftMb : kFreeMb) ? WhyNot::Memory : WhyNot::None;
}

const char* word(WhyNot w) {
    switch (w) {
        case WhyNot::Threads: return "too few of the processor's threads";
        case WhyNot::Battery: return "on the battery";
        case WhyNot::Memory: return "too little memory free";
        case WhyNot::None: break;
    }
    return "";
}

}  // namespace uagfx::nextmap
