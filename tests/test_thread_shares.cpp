#include "core/thread_shares.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(thread_shares_of_one_beginning_added_up) {
    const auto top = threadshares::busiest({{"a", 0.5}, {"b", 0.9}, {"a", 0.6}, {"c", 0.01}, {"d", 0.2}}, 2);
    CHECK_EQ(top.size(), size_t(2));
    CHECK_EQ(top[0].who, std::string("a"));
    CHECK(top[0].cores > 1.09 && top[0].cores < 1.11);
    CHECK_EQ(top[1].who, std::string("b"));
}

TEST(thread_shares_words) {
    threadshares::Frame f;
    f.ms = 37.6;
    f.processors = 12;
    f.busy = 7.1, f.game = 1.9, f.own = 3.4;
    f.probeUs = 41, f.probeUsual = 22;
    f.threads = {{"r.exe+0x12", 1.8}, {"r.exe+0x34", 1.0}};
    CHECK_EQ(threadshares::words(f),
             std::string("37.6 ms - 7.1 of 12 processors busy, the game 1.9 of them, this program 3.4: r.exe+0x12 "
                         "1.8, r.exe+0x34 1.0; a fixed piece of work 41 us (22 usual)"));
    f.busy = f.game = -1.0;
    f.threads.clear();
    CHECK_EQ(threadshares::words(f),
             std::string("37.6 ms - this program 3.4; a fixed piece of work 41 us (22 usual)"));
    f.beatMs = 31.25;
    CHECK_EQ(threadshares::words(f),
             std::string("37.6 ms - this program 3.4; a fixed piece of work 41 us (22 usual); a thread waking every "
                         "ms or so silent for 31.2 at most"));
    f.beatMs = -1.0;
    f.interruptMs = 46.875, f.interruptOn = 3, f.probeOn = 3;  // 3.0.29-beta.3
    CHECK_EQ(threadshares::words(f),
             std::string("37.6 ms - this program 3.4; a fixed piece of work 41 us (22 usual); interrupts 46.9 ms at "
                         "most, on a processor (3; the piece of work on 3)"));
}

TEST(thread_shares_the_other_programs) {
    CHECK_EQ(threadshares::othersWords({{"b.exe", 0.61}, {"a.exe", 5.1}, {"c.exe", 0.01}}, 400),
             std::string("a.exe 5.1, b.exe 0.6 of a processor in 400 ms"));
    CHECK_EQ(threadshares::othersWords({{"c.exe", 0.01}}, 380), std::string("none of them in 380 ms"));
}
