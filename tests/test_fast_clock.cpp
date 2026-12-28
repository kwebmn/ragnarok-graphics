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
