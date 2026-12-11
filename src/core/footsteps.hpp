#pragma once
#include <deque>
#include <vector>

#include "core/gait.hpp"
#include "core/map_axes.hpp"

namespace uagfx::footsteps {

// 0.80: footprints in the snow and the sand, dust where they run on dry ground (effects.footprints). The characters'
// feet each frame (their round shadows' middles, in the world) are followed from frame to frame; one that has gone
// far enough since its last step leaves another - left and right by turns, a little aside of its way.
// 3.0.25-beta.42 (the owner 11.12 on the footprints page's 2: «так норм»): each by its gait (core/gait) - a hopper a
// round dent where it lands, every kHop; a crawler one furrow, a piece of it each stride (from its last piece's end);
// a flyer or a ghost nothing.
struct Step {
    float x = 0, y = 0, z = 0;  // the world (up is -y)
    float angle = 0;             // its way along the ground: atan2(dz, dx)
    float born = 0;              // the time it was left, seconds
    gait::Gait gait = gait::Gait::Feet;  // its print: a foot's, a dent, a furrow's piece
    float length = 0;  // a furrow's piece: back from here along its way to the last piece's end
    float arc = 0;     // the furrow's length at the piece's start (its sway goes on from piece to piece)
};

// A character's feet this frame (its round shadow's middle) and its gait as told (Unknown: as its walker's last)
struct Foot : map::Point {
    gait::Gait gait = gait::Gait::Unknown;
    Foot() = default;
    Foot(const map::Point& p, gait::Gait g = gait::Gait::Unknown) : map::Point(p), gait(g) {}
};

class Tracker {
public:
    static constexpr size_t kMax = 64;   // the newest kept
    static constexpr float kStride = 4.5f;  // world units between steps
    static constexpr float kHop = 7.0f;     // between a hopper's dents
    // byGait ([effects] footprints_by_gait): each its own print; off, everybody's feet
    void update(const std::vector<Foot>& feet, float time, float life, bool byGait = true);
    const std::deque<Step>& steps() const { return steps_; }
    void clear();

private:
    struct Walker {
        float x, y, z;          // where it was last seen
        float lastX, lastZ;     // where it left its last step
        float seen;
        bool left;
        gait::Gait gait;  // the last told (Feet never told)
        float arc;        // its furrow's length so far
    };
    std::vector<Walker> walkers_;
    std::deque<Step> steps_;
};

}  // namespace uagfx::footsteps
