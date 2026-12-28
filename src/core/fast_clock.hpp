#pragma once
#include <cstdint>

namespace uagfx::fastclock {

// 3.0.28-beta.11 (the owner's virtual machine: 50-87 % of the long frames in QueryPerformanceCounter): where a question
// to Windows' clock goes out to the machine's host (or an old timer chip), the driver's own times are told by the
// processor's counter instead, put right by Windows' clock every kRenewMs. A PC with a quick clock keeps Windows'.

constexpr double kSlowUs = 1.5;    // a question dearer than that (a usual one: 0.02-0.1)
constexpr double kRenewMs = 20.0;
constexpr double kWrongMs = 5.0;   // off by more at a renewal: a counter not to be trusted
constexpr int kMostWrong = 5;      // that many of them: Windows' clock again for good

struct State {
    uint64_t tsc = 0;   // the counter then
    int64_t ticks = 0;  // the clock told then
    double rate = 0;    // the clock's ticks a step of the counter
};

bool slow(double usPerCall);
// The clock's ticks a step between two readings of both; 0 none
double rateOf(uint64_t tsc0, int64_t ticks0, uint64_t tsc1, int64_t ticks1);
int64_t at(const State& s, uint64_t tsc);
// To be put right: long ago, or the counter behind (another machine's after a move)
bool stale(const State& s, uint64_t tsc, double ticksPerMs);
// Put right by Windows' `ticks` at `tsc`: never back - ahead of it, it goes on slower until they meet
State renew(const State& s, uint64_t tsc, int64_t ticks, double rate, double ticksPerMs, bool& wrong);

}  // namespace uagfx::fastclock
