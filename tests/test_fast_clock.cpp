#include "core/fast_clock.hpp"
#include "test.hpp"

using namespace uagfx;

// Windows' clock at 10 MHz, the counter at 2.5 GHz: 250 steps a tick
TEST(fast_clock_follows_and_never_goes_back) {
    const double perMs = 10000.0;
    CHECK(!fastclock::slow(0.03) && fastclock::slow(5.0));
    const double rate = fastclock::rateOf(1000, 0, 1000 + 250 * 200000, 200000);
    CHECK(rate > 0.00399 && rate < 0.00401);
    CHECK(fastclock::rateOf(5, 0, 5, 10) == 0.0 && fastclock::rateOf(5, 10, 9, 10) == 0.0);
    fastclock::State s{1000, 500, rate};
    CHECK_EQ(fastclock::at(s, 1000 + 250 * 1000), int64_t(1500));
    CHECK_EQ(fastclock::at(s, 10), int64_t(500));  // the counter behind: stands
    CHECK(!fastclock::stale(s, 1000 + 250 * 100000, perMs) && fastclock::stale(s, 1000 + 250 * 210000, perMs));
    CHECK(fastclock::stale(s, 10, perMs));
    bool wrong = true;
    const uint64_t later = 1000 + 250 * 200000;
    // behind Windows' by 100 ticks: forward at once
    fastclock::State n = fastclock::renew(s, later, 200600, rate, perMs, wrong);
    CHECK(!wrong && n.ticks == 200600 && n.rate == rate);
    // ahead by 1000 ticks: stays, then slower - met by the next renewal
    n = fastclock::renew(s, later, 199500, rate, perMs, wrong);
    CHECK(!wrong && n.ticks == 200500 && n.rate < rate);
    const int64_t met = fastclock::at(n, later + 250 * 200000);
    CHECK(met >= 399490 && met <= 399510);
    fastclock::renew(s, later, 200500 + 60000, rate, perMs, wrong);  // 6 ms off
    CHECK(wrong);
}

// The owner's virtual machine 28.12: a thread taken off between the two clocks counted as the counter's fault, five of
// them in a whole session - and the dear clock was back
TEST(fast_clock_a_broken_pair_says_nothing) {
    const double perMs = 10000.0, rate = 0.004;
    CHECK(fastclock::clean(1000, 1000 + 250 * 400, rate, perMs));       // 40 us: the answer itself
    CHECK(!fastclock::clean(1000, 1000 + 250 * 156000, rate, perMs));  // 15.6 ms: another thread ran
    CHECK(!fastclock::clean(1000, 900, rate, perMs));
    int n = 0;
    for (int i = 0; i < 40; ++i) n = fastclock::wrongInRow(n, i % 5 != 4);
    CHECK(n < fastclock::kMostWrong);
    for (int i = 0; i < fastclock::kMostWrong; ++i) n = fastclock::wrongInRow(n, true);
    CHECK(n >= fastclock::kMostWrong);
}
