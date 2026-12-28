#pragma once
#include <cstdint>

namespace uagfx::fastclock {

// 3.0.28-beta.11 (the owner's virtual machine: 50-87 % of the long frames in QueryPerformanceCounter): where a question
// to Windows' clock goes out to the machine's host (or an old timer chip), the driver's own times are told by the
// processor's counter instead, put right by Windows' clock every kRenewMs. A PC with a quick clock keeps Windows'.

constexpr double kSlowUs = 1.5;    // a question dearer than that (a usual one: 0.02-0.1)
constexpr double kRenewMs = 20.0;
constexpr double kWrongMs = 5.0;   // off by more at a renewal: a counter not to be trusted
constexpr int kMostWrong = 5;      // that many of them in a row: Windows' clock again for good
constexpr double kCleanMs = 0.5;   // Windows' answer between two readings of the counter further apart: broken into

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
// 3.0.28-beta.13: the counter read just before and after Windows' answer - further apart than kCleanMs, the thread was
// taken off the processor between them (a busy machine) and the pair says nothing of either clock
bool clean(uint64_t before, uint64_t after, double rate, double ticksPerMs);
// The renewals off so far in a row, with this one; kMostWrong: given up
int wrongInRow(int before, bool wrong);
// Put right by Windows' `ticks` at `tsc`: never back - ahead of it, it goes on slower until they meet
State renew(const State& s, uint64_t tsc, int64_t ticks, double rate, double ticksPerMs, bool& wrong);

}  // namespace uagfx::fastclock
