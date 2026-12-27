#include "core/finer.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::finer;

namespace {
Window at(double gpuMs, uint64_t nowMs, double seen = 60) {
    Window w;
    w.on = true;
    w.most = 2;
    w.gpuMs = gpuMs;
    w.seen = seen;
    w.nowMs = nowMs;
    return w;
}
}  // namespace

TEST(finer_steps) {
    CHECK_EQ(steps(false, false, 100), 1);
    CHECK_EQ(steps(false, false, 150), 1);
    CHECK_EQ(steps(false, false, 200), 0);
    CHECK_EQ(steps(false, false, 75), 0);
    CHECK_EQ(steps(true, false, 100), 1);
    CHECK_EQ(steps(true, true, 100), 0);
    CHECK_EQ(scaleAt(100, 0), 100);
    CHECK_EQ(scaleAt(100, 1), 200);
    CHECK_EQ(scaleAt(150, 1), 200);
    CHECK(growth(false, 100) > 3.39 && growth(false, 100) < 3.41);
    CHECK(growth(false, 150) > 1.6 && growth(false, 150) < 1.65);
    CHECK(3.45 * growth(false, 100) < kRoom * 1000 / 60);  // the measured card has room
}

TEST(finer_rises_by_room) {
    State s;
    CHECK_EQ(judge(s, at(2.7, 5000)), 0);
    CHECK_EQ(judge(s, at(2.7, 10000)), 1);  // 6.1 of 16.7 expected
    Window w = at(5.5, 15000);
    w.grows = 1.78;  // 9.8 of 16.7
    CHECK_EQ(judge(s, w), 0);
    w.nowMs = 20000;
    CHECK_EQ(judge(s, w), 1);
    CHECK_EQ(s.level, 2);
    CHECK_EQ(judge(s, at(8, 25000)), 0);  // no step more
    State weak;
    for (int i = 0; i < 6; ++i) CHECK_EQ(judge(weak, at(6.0, 5000 * i)), 0);
    for (int i = 0; i < 6; ++i) CHECK_EQ(judge(weak, at(-1, 5000 * i)), 0);
    CHECK_EQ(weak.level, 0);
    Window fast = at(2.7, 5000, 144);
    fast.fps = 144;  // the monitor's frames first: 6.1 of 6.9 has no room
    CHECK_EQ(judge(weak, fast), 0);
    CHECK_EQ(judge(weak, fast), 0);
}

TEST(finer_goes_back) {
    State s;
    s.level = 2;
    CHECK_EQ(judge(s, at(15.5, 1000, 58)), 0);
    CHECK_EQ(judge(s, at(15.5, 6000, 58)), -1);
    CHECK_EQ(s.level, 1);
    CHECK_EQ(judge(s, at(2, 11000)), 0);
    CHECK_EQ(judge(s, at(2, 16000)), 0);  // a minute's rest
    CHECK_EQ(judge(s, at(2, 70000)), 0);
    CHECK_EQ(judge(s, at(2, 75000)), 1);
    // slow for the processor's part: the card is not the cause
    for (int i = 0; i < 4; ++i) CHECK_EQ(judge(s, at(5, 80000 + 5000 * i, 40)), 0);
    CHECK_EQ(s.level, 2);
    Window off = at(5, 100000);
    off.on = false;
    CHECK_EQ(judge(s, off), -1);
    CHECK_EQ(s.level, 0);
}
