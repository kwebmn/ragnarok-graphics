#include "core/footsteps.hpp"

#include <cmath>

namespace uagfx::footsteps {

void Tracker::update(const std::vector<Foot>& feet, float time, float life, bool byGait) {
    std::vector<bool> taken(walkers_.size(), false);
    for (const Foot& f : feet) {
        // The walker it is: the nearest seen last within 8 units (a character runs about 3 a frame at worst).
        // 3.0.19-beta.42: by the squares (a crowd's feet against its walkers each frame: no hypot for each pair)
        int best = -1;
        float bestD2 = 8.0f * 8.0f;
        for (size_t i = 0; i < walkers_.size(); ++i) {
            if (taken[i]) continue;
            const float wx = walkers_[i].x - f.x, wz = walkers_[i].z - f.z, d2 = wx * wx + wz * wz;
            if (d2 < bestD2) {
                bestD2 = d2;
                best = int(i);
            }
        }
        const gait::Gait told = f.gait == gait::Gait::Unknown ? gait::Gait::Feet : f.gait;
        if (best < 0) {
            walkers_.push_back(Walker{f.x, f.y, f.z, f.x, f.z, time, false, told, 0.0f});
            taken.push_back(true);
            continue;
        }
        taken[size_t(best)] = true;
        Walker& w = walkers_[size_t(best)];
        w.x = f.x;
        w.y = f.y;
        w.z = f.z;
        w.seen = time;
        if (f.gait != gait::Gait::Unknown) w.gait = f.gait;  // not told this frame: its own as before
        const gait::Gait g = byGait ? w.gait : gait::Gait::Feet;
        const float dx = f.x - w.lastX, dz = f.z - w.lastZ, d = std::hypot(dx, dz);
        if (g == gait::Gait::None || d > kStride * 6.0f) {  // flying; a warp, a jump of the camera: no trail across
            w.lastX = f.x;
            w.lastZ = f.z;
            continue;
        }
        if (d < (g == gait::Gait::Hop ? kHop : kStride)) continue;
        Step s;
        s.x = f.x;
        s.y = f.y;
        s.z = f.z;
        s.angle = std::atan2(dz, dx);
        s.born = time;
        s.gait = g;
        if (g == gait::Gait::Feet) {
            const float side = (w.left ? -0.9f : 0.9f) / d;  // aside of its way, left and right by turns
            s.x -= dz * side;
            s.z += dx * side;
            w.left = !w.left;
        } else if (g == gait::Gait::Crawl) {
            s.length = d;
            s.arc = w.arc;
            w.arc += d;
        }
        steps_.push_back(s);
        w.lastX = f.x;
        w.lastZ = f.z;
    }
    for (size_t i = walkers_.size(); i-- > 0;)
        if (time - walkers_[i].seen > 1.0f) walkers_.erase(walkers_.begin() + long(i));
    while (!steps_.empty() && (time - steps_.front().born > life || steps_.size() > kMax)) steps_.pop_front();
}

void Tracker::clear() {
    walkers_.clear();
    steps_.clear();
}

}  // namespace uagfx::footsteps
