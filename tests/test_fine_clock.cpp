#include "core/fine_clock.hpp"
#include "test.hpp"

#include <algorithm>
#include <cstdlib>

using namespace uagfx;

namespace {
constexpr int64_t kFreq = 10000000;  // 10 MHz, as Windows 10 and later count
int64_t ticksOf(double ms) { return int64_t(ms * double(kFreq) / 1000.0); }
uint32_t coarse(double ms, double step) { return 5000u + uint32_t(int64_t(ms / step) * step); }

// The steps a walk of 400 frames `frameMs` apart gets from a clock with ticks of `tick` ms: the least, the most
struct Steps {
    int least = 1000, most = 0;
};
Steps walk(double frameMs, double tick, bool on) {
    fineclock::Clock c(kFreq);
    Steps s;
    uint32_t last = c.at(coarse(0, tick), 0, on);
    for (int i = 1; i <= 400; ++i) {
        const uint32_t now = c.at(coarse(i * frameMs, tick), ticksOf(i * frameMs), on);
        s.least = std::min(s.least, int(now - last));
        s.most = std::max(s.most, int(now - last));
        last = now;
    }
    return s;
}
}  // namespace

TEST(fine_clock_even_steps) {
    const Steps was = walk(1000.0 / 60, 5.0, false);  // Windows' own: 15 and 20 ms by turns
    CHECK(was.most - was.least >= 5);
    const Steps at60 = walk(1000.0 / 60, 5.0, true);
    CHECK_EQ(at60.least, 16);
    CHECK_EQ(at60.most, 17);
    CHECK_EQ(walk(1000.0 / 144, 15.625, false).least, 0);  // frames that do not move
    const Steps at144 = walk(1000.0 / 144, 15.625, true);
    CHECK_EQ(at144.least, 6);
    CHECK_EQ(at144.most, 7);
}

TEST(fine_clock_never_back) {
    // turned off, on, the system asleep, the count past its 32 bits: never a reading before the last one
    fineclock::Clock c(kFreq);
    double ms = 0;
    uint32_t last = c.at(0xFFFFFF00u, 0, true);
    for (int i = 1; i < 4000; ++i) {
        ms += 3.7;
        const bool on = i % 700 < 400;
        const double windowsMs = i > 2000 ? ms + 60000.0 : ms;  // a minute Windows counted and the counter did not
        const uint32_t w = 0xFFFFFF00u + uint32_t(int64_t(windowsMs / 15.625) * 15.625);
        const uint32_t now = c.at(w, ticksOf(ms), on);
        CHECK(int32_t(now - last) >= 0);
        CHECK(std::abs(int32_t(now - w)) <= fineclock::kApartMs + 16);
        last = now;
    }
}

TEST(fine_clock_ahead_stands) {
    fineclock::Clock c(kFreq);
    c.at(1000, 0, true);
    const uint32_t ahead = c.at(1010, ticksOf(30), true);
    CHECK_EQ(ahead, 1030u);
    CHECK_EQ(c.at(1015, ticksOf(200), true), 1030u);  // far ahead of Windows' - stands, from Windows' anew
    CHECK_EQ(c.at(1035, ticksOf(220), true), 1035u);
}
