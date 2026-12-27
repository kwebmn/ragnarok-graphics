#include "core/screen_rate.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::screenrate;

namespace {
Window at(double fps, double gpuMs, uint64_t nowMs, int hz = 144) {
    Window w;
    w.on = true;
    w.hz = hz;
    w.fps = fps;
    w.gpuMs = gpuMs;
    w.nowMs = nowMs;
    return w;
}
}  // namespace

TEST(screen_rate_rises_with_room) {
    State s;
    CHECK_EQ(limit(60, 144, false, s), 60);
    CHECK_EQ(judge(s, at(60, 2.7, 5000)), 1);
    CHECK_EQ(limit(60, 144, false, s), 144);
    CHECK_EQ(limit(60, 144, true, s), 151);  // vsync holds it at 144
    CHECK_EQ(limit(200, 144, false, s), 200);  // the player's own, higher
    CHECK_EQ(judge(s, at(143, 2.9, 10000)), 0);
    CHECK(s.up);
}

TEST(screen_rate_stays_without_room) {
    State s;
    CHECK_EQ(judge(s, at(60, 5.0, 5000)), 0);    // 5 ms of a 6.9 ms frame
    CHECK_EQ(judge(s, at(60, -1, 5000)), 0);     // not measured
    CHECK_EQ(judge(s, at(48, 2.0, 5000)), 0);    // the processor's part is slow
    CHECK_EQ(judge(s, at(60, 2.0, 5000, 60)), 0);  // a 60 Hz screen
    CHECK_EQ(judge(s, at(60, 2.0, 5000, 0)), 0);
    Window w = at(60, 2.0, 5000);
    w.battery = true;
    CHECK_EQ(judge(s, w), 0);
    w = at(60, 2.0, 5000);
    w.fpsLimit = 0;  // no limit already
    CHECK_EQ(judge(s, w), 0);
    CHECK_EQ(limit(0, 144, false, s), 0);
    CHECK(!s.up);
}

TEST(screen_rate_gives_up_and_waits) {
    State s;
    judge(s, at(60, 2.7, 0));
    CHECK_EQ(judge(s, at(100, 6, 5000)), 0);
    CHECK_EQ(judge(s, at(100, 6, 10000)), 0);
    CHECK_EQ(judge(s, at(100, 6, 15000)), -1);
    CHECK_EQ(limit(60, 144, false, s), 60);
    CHECK_EQ(judge(s, at(60, 2.7, 60000)), 0);  // a minute's rest
    CHECK_EQ(judge(s, at(60, 2.7, 75000)), 1);
    for (int i = 1; i <= 3; ++i) judge(s, at(90, 6, 75000 + 5000 * i));
    CHECK_EQ(judge(s, at(60, 2.7, 160000)), 0);  // two the next time
    CHECK_EQ(judge(s, at(60, 2.7, 211000)), 1);
    Window off = at(144, 2.7, 216000);
    off.on = false;
    CHECK_EQ(judge(s, off), -1);
}
