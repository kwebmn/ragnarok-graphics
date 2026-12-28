#include "core/reflex_pace.hpp"
#include "test.hpp"

using namespace uagfx;
using reflexpace::judge;

namespace {

// the game's work and the renderer's one after the other, or together when it is ahead
reflexpace::Window windowOf(const reflexpace::State& s, int target, double work, double renderer, double gpu,
                            uint64_t now) {
    reflexpace::Window w;
    w.target = target;
    w.workMs = work;
    const double frame = std::max(s.ahead ? std::max({work, renderer, gpu}) : work + std::max(renderer, gpu),
                                  1000.0 / target);
    w.frameMs = frame;
    w.waitMs = frame - work;
    w.cpuMs = renderer;
    w.gpuMs = gpu;
    w.nowMs = now;
    return w;
}

}  // namespace

TEST(reflex_pace_waits_while_the_frames_are_reached) {
    reflexpace::State s;
    for (int n = 0; n < 100; ++n) CHECK_EQ(judge(s, windowOf(s, 60, 3.5, 2.9, 2.8, 1000u * unsigned(n))), 0);
    CHECK(!s.ahead);
}

TEST(reflex_pace_ahead_when_they_are_not) {
    reflexpace::State s;  // a slow processor: 12 and 11 ms one after the other are 43 frames, together 60
    CHECK_EQ(judge(s, windowOf(s, 60, 12, 11, 6, 1000)), 0);  // one window alone may be a hitch
    CHECK_EQ(judge(s, windowOf(s, 60, 12, 11, 6, 2000)), 1);
    for (int n = 3; n < 60; ++n) CHECK_EQ(judge(s, windowOf(s, 60, 12, 11, 6, 1000u * unsigned(n))), 0);
    CHECK(s.ahead);
    // a light map: waiting is enough there
    int back = 0;
    for (int n = 60; n < 70; ++n) back += judge(s, windowOf(s, 60, 4, 3, 3, 1000u * unsigned(n))) < 0;
    CHECK_EQ(back, 1);
    CHECK(!s.ahead);
}

TEST(reflex_pace_not_where_it_brings_nothing) {
    reflexpace::State s;  // the card alone takes the frame: ahead the mouse would only be later
    for (int n = 0; n < 20; ++n) CHECK_EQ(judge(s, windowOf(s, 60, 2, 8, 30, 1000u * unsigned(n))), 0);
    // the game's thread alone takes it
    for (int n = 20; n < 40; ++n) CHECK_EQ(judge(s, windowOf(s, 60, 30, 2, 2, 1000u * unsigned(n))), 0);
    CHECK(!s.ahead);
}

TEST(reflex_pace_does_not_swing) {
    reflexpace::State s;  // now light, now heavy, every six seconds: ever longer ahead
    int moves = 0;
    for (int n = 0; n < 600; ++n) {
        const bool heavy = n % 12 < 6;
        moves += judge(s, windowOf(s, 60, heavy ? 12 : 4, heavy ? 11 : 3, 3, 1000u * unsigned(n))) != 0;
    }
    CHECK(moves <= 6);
}

TEST(reflex_pace_target) {
    CHECK_EQ(reflexpace::target(60, 144, false), 60);
    CHECK_EQ(reflexpace::target(0, 144, false), 144);
    CHECK_EQ(reflexpace::target(0, 0, true), 60);
    CHECK_EQ(reflexpace::target(300, 144, false), 300);
    CHECK_EQ(reflexpace::target(100, 60, true), 60);
}
