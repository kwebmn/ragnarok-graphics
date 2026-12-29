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

namespace {

// The game's frames against pictures shown every `picture` ms, two of them sent and not shown yet when it begins to
// wait for each: its longest frame, the frames till it waits for each one shown; `eased` as core/reflex_pace, or not
struct Drained {
    double longest = 0.0;
    int frames = 0;
};
Drained drain(double picture, double work, bool eased, double usual) {
    Drained d;
    reflexpace::Ease e;
    if (eased) reflexpace::beginEase(e);
    const auto shownAt = [&](int k) { return picture * k; };  // the k-th picture sent
    double began = 0.0;                                        // the game's frame's
    for (int k = 2; k < 200; ++k) {
        double now = std::max(began + work, shownAt(k - 2));  // at most two wait to be shown
        const double most = reflexpace::easeWait(e, now - began, usual);
        const bool shown = most < 0.0 || shownAt(k) <= now + most;
        now = shown ? std::max(now, shownAt(k)) : now + most;
        d.longest = std::max(d.longest, now - began);
        began = now;
        ++d.frames;
        if (shown) return d;
    }
    return d;
}

}  // namespace

// 3.0.28-beta.47: back to waiting for each frame shown without a step of the world three frames long
TEST(reflex_pace_comes_up_to_the_shown_a_little_a_frame) {
    CHECK(drain(16.7, 3.0, false, 16.7).longest > 33.0);
    const Drained d = drain(16.7, 3.0, true, 16.7);
    CHECK(d.longest <= 16.7 + reflexpace::kEaseMs + 0.01);
    CHECK(d.frames > 10 && d.frames < 30);
    const Drained quick = drain(6.9, 2.0, true, 6.9);  // 144 a second
    CHECK(quick.longest <= 6.9 + reflexpace::kEaseMs + 0.01);
    CHECK(quick.frames < 15);
}

TEST(reflex_pace_ease_ends) {
    // the renderer slower than thought: not come up in kEaseFrames, the whole wait then
    CHECK(drain(30.0, 3.0, true, 16.7).frames <= reflexpace::kEaseFrames + 1);
    reflexpace::Ease none;
    CHECK(reflexpace::easeWait(none, 5.0, 16.7) < 0.0);
    reflexpace::Ease e;
    reflexpace::beginEase(e);
    CHECK_EQ(reflexpace::easeWait(e, 90.0, 16.7), 0.0);  // the frame long already: none on top
}
