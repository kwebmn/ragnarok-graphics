// 3.0.11-beta.94 (R-3S33MK «чтото лагает игра»: the game's thread stood still 15 s and 5 s - Windows put its «not
// responding» ghost over the window - and the log did not say where): the game's thread watched by its message loop's
// beats (core/stall_watch) - a second without one begins a stall, the next beat ends it
#include "core/stall_watch.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(stall_watch_a_second_still_begins_a_stall_and_a_beat_ends_it) {
    stallwatch::Watch w;
    CHECK(w.look(5, 0) == stallwatch::Event::None);
    CHECK(w.look(5, 999) == stallwatch::Event::None);
    CHECK(w.look(5, 1000) == stallwatch::Event::Began);
    CHECK(w.still());
    CHECK(w.look(5, 9000) == stallwatch::Event::None);  // still: begun once
    CHECK(w.look(6, 9250) == stallwatch::Event::Ended);
    CHECK_EQ(w.stillMs(), uint64_t(9250));  // from the last beat seen before it
    CHECK(!w.still());
    CHECK(w.look(7, 9500) == stallwatch::Event::None);
}

TEST(stall_watch_beats_keep_it_quiet) {
    stallwatch::Watch w;
    for (uint32_t i = 0; i < 100; ++i) CHECK(w.look(i, uint64_t(i) * 900) == stallwatch::Event::None);
    CHECK(!w.still());
}

TEST(stall_watch_counts_from_the_first_look) {
    stallwatch::Watch w;
    CHECK(w.look(40, 50000) == stallwatch::Event::None);  // the first look: no stall before it
    CHECK(w.look(40, 50999) == stallwatch::Event::None);
    CHECK(w.look(40, 51000) == stallwatch::Event::Began);
}

// 3.0.18-beta.2 (the owner: the hang watch - «1»): 15 s still is a hang, told once a stall; a beat starts it anew
TEST(stall_watch_a_hang_once_a_stall) {
    stallwatch::Watch w;
    w.look(1, 0);
    CHECK(w.look(1, 1500) == stallwatch::Event::Began);
    CHECK(!w.hangDue(10000));
    CHECK_EQ(w.stillFor(10000), uint64_t(10000));
    CHECK(w.hangDue(15000));
    CHECK(!w.hangDue(30000));  // told: not again in the same stall
    CHECK(w.look(2, 31000) == stallwatch::Event::Ended);
    CHECK_EQ(w.stillFor(31000), uint64_t(0));
    w.look(2, 32500);
    CHECK(w.hangDue(47000));  // another stall, another hang
}

// 3.0.28-beta.7: a frame past 40 ms sampled till its end; a map's load, a stall and a window behind - not ours
TEST(stall_watch_a_long_frame) {
    using stallwatch::Event;
    stallwatch::SlowFrame f;
    CHECK(f.look(1, 1000, false) == Event::None);
    CHECK(f.look(1, 1030, false) == Event::None);
    CHECK(f.look(1, 1040, false) == Event::Began);
    CHECK(f.slow());
    CHECK(f.look(1, 1100, false) == Event::None);
    CHECK(f.look(2, 1150, false) == Event::Ended);
    CHECK_EQ(f.lastMs(), uint64_t(150));
    CHECK(!f.slow());
    CHECK(f.look(2, 1180, false) == Event::None);
    CHECK(f.look(2, 1200, true) == Event::None);  // a load begins
    CHECK(f.look(2, 1230, false) == Event::None);  // counted anew from it
    CHECK(f.look(2, 1241, false) == Event::Began);
    CHECK(f.look(2, 1300, true) == Event::Ended);
}

// 3.0.28-beta.38: the length a frame is slow from is told by the usual one
TEST(stall_watch_a_long_frame_by_the_usual_one) {
    using stallwatch::Event;
    stallwatch::SlowFrame f;
    CHECK(f.look(1, 1000, false, 25) == Event::None);
    CHECK(f.look(1, 1020, false, 25) == Event::None);
    CHECK(f.look(1, 1026, false, 25) == Event::Began);
    CHECK(f.look(2, 1034, false, 50) == Event::Ended);
    CHECK_EQ(f.lastMs(), uint64_t(34));
    CHECK(f.look(2, 1075, false, 50) == Event::None);
}
