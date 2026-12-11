#include <cmath>
#include <vector>

#include "core/footsteps.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(footsteps_follow_a_walker_left_and_right) {
    // 0.80: a character walking along x leaves a step each stride, aside of its way by turns; one standing, none.
    footsteps::Tracker t;
    float time = 0.0f;
    for (int k = 0; k <= 60; ++k, time += 0.05f) t.update({map::Point{float(k) * 0.5f, 0.0f, 10.0f}}, time, 20.0f);
    CHECK(t.steps().size() >= 5 && t.steps().size() <= 7);
    CHECK(t.steps()[0].z != t.steps()[1].z);                       // left, right
    CHECK(std::abs(t.steps()[0].z - 10.0f) < 1.0f);
    CHECK(std::abs(t.steps()[0].angle) < 0.01f);                  // along +x
    const size_t before = t.steps().size();
    for (int k = 0; k < 20; ++k, time += 0.05f) t.update({map::Point{30.0f, 0.0f, 10.0f}}, time, 20.0f);
    CHECK(t.steps().size() == before);                             // standing
}

TEST(footsteps_fade_and_no_trail_across_a_warp) {
    footsteps::Tracker t;
    t.update({map::Point{0, 0, 0}}, 0.0f, 2.0f);
    t.update({map::Point{5, 0, 0}}, 0.1f, 2.0f);
    CHECK(t.steps().size() == 1);
    t.update({map::Point{5, 0, 0}}, 3.0f, 2.0f);
    CHECK(t.steps().empty());                                      // gone with its life
    t.update({map::Point{7, 0, 0}}, 3.1f, 2.0f);                   // within reach: the same walker...
    t.update({map::Point{7.2f, 0, 0}}, 3.2f, 2.0f);
    CHECK(t.steps().empty());
    footsteps::Tracker u;
    u.update({map::Point{0, 0, 0}}, 0.0f, 20.0f);
    u.update({map::Point{7, 0, 0}}, 0.05f, 20.0f);
    u.update({map::Point{14, 0, 0}}, 0.1f, 20.0f);
    CHECK(u.steps().size() == 2);
}

// 3.0.25-beta.42 (the owner 11.12 on the footprints page's 2: «так норм»): each leaves its own print by how it goes
namespace {

std::vector<footsteps::Foot> walking(float x, gait::Gait g) { return {footsteps::Foot(map::Point{x, 0.0f, 10.0f}, g)}; }

}  // namespace

TEST(footsteps_a_hopper_leaves_a_round_dent_where_it_lands) {
    // a poring along x for 30 units: a dent every kHop, on its way (none aside)
    footsteps::Tracker t;
    float time = 0.0f;
    for (int k = 0; k <= 60; ++k, time += 0.05f) t.update(walking(float(k) * 0.5f, gait::Gait::Hop), time, 20.0f);
    CHECK_EQ(t.steps().size(), size_t(4));  // at 7, 14, 21 and 28
    for (const footsteps::Step& s : t.steps()) {
        CHECK(s.gait == gait::Gait::Hop);
        CHECK(std::abs(s.z - 10.0f) < 1e-4f);
    }
    if (t.steps().size() == 4) CHECK(std::abs(t.steps()[1].x - t.steps()[0].x - footsteps::Tracker::kHop) < 1e-3f);
}

TEST(footsteps_a_crawler_leaves_one_furrow_end_to_end) {
    // a fabre along x: its way in pieces a stride long, each from the last one's end, the furrow's length so far
    // along (its sway goes on from piece to piece)
    footsteps::Tracker t;
    float time = 0.0f;
    for (int k = 0; k <= 60; ++k, time += 0.05f) t.update(walking(float(k) * 0.5f, gait::Gait::Crawl), time, 20.0f);
    CHECK_EQ(t.steps().size(), size_t(6));  // ends at 4.5, 9, ... 27
    float before = 0.0f, arc = 0.0f;
    for (const footsteps::Step& s : t.steps()) {
        CHECK(s.gait == gait::Gait::Crawl);
        CHECK(std::abs(s.z - 10.0f) < 1e-4f);
        CHECK(std::abs(s.length - footsteps::Tracker::kStride) < 1e-3f);
        CHECK(std::abs(s.x - s.length - before) < 1e-3f);  // from the last one's end
        CHECK(std::abs(s.arc - arc) < 1e-3f);
        before = s.x;
        arc += s.length;
    }
}

TEST(footsteps_flyers_and_ghosts_leave_nothing) {
    footsteps::Tracker t;
    float time = 0.0f;
    for (int k = 0; k <= 60; ++k, time += 0.05f) t.update(walking(float(k) * 0.5f, gait::Gait::None), time, 20.0f);
    CHECK(t.steps().empty());
}

TEST(footsteps_by_gait_off_all_leave_feet) {
    // [effects] footprints_by_gait off: a poring's feet as before - left and right by turns, a stride apart
    footsteps::Tracker t;
    float time = 0.0f;
    for (int k = 0; k <= 60; ++k, time += 0.05f)
        t.update(walking(float(k) * 0.5f, gait::Gait::Hop), time, 20.0f, false);
    CHECK(t.steps().size() >= 5 && t.steps().size() <= 7);
    if (t.steps().size() >= 2) {
        CHECK(t.steps()[0].gait == gait::Gait::Feet);
        CHECK(t.steps()[0].z != t.steps()[1].z);
    }
}

TEST(footsteps_a_walker_keeps_its_gait_when_not_told) {
    // a poring told once (its layers found on its shadow), then not (a frame they were not): dents all the way; a
    // walker never told leaves feet
    footsteps::Tracker t;
    float time = 0.0f;
    for (int k = 0; k <= 60; ++k, time += 0.05f)
        t.update(walking(float(k) * 0.5f, k < 3 ? gait::Gait::Hop : gait::Gait::Unknown), time, 20.0f);
    CHECK_EQ(t.steps().size(), size_t(4));
    for (const footsteps::Step& s : t.steps()) CHECK(s.gait == gait::Gait::Hop);
    footsteps::Tracker u;
    time = 0.0f;
    for (int k = 0; k <= 20; ++k, time += 0.05f) u.update(walking(float(k) * 0.5f, gait::Gait::Unknown), time, 20.0f);
    CHECK(!u.steps().empty() && u.steps()[0].gait == gait::Gait::Feet);
}
