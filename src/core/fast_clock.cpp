#include "core/fast_clock.hpp"

#include <algorithm>

namespace uagfx::fastclock {

bool slow(double usPerCall) { return usPerCall > kSlowUs; }

double rateOf(uint64_t tsc0, int64_t ticks0, uint64_t tsc1, int64_t ticks1) {
    return tsc1 > tsc0 && ticks1 > ticks0 ? double(ticks1 - ticks0) / double(tsc1 - tsc0) : 0.0;
}

int64_t at(const State& s, uint64_t tsc) {
    return tsc <= s.tsc ? s.ticks : s.ticks + int64_t(double(tsc - s.tsc) * s.rate);
}

bool stale(const State& s, uint64_t tsc, double ticksPerMs) {
    return tsc < s.tsc || double(tsc - s.tsc) * s.rate > kRenewMs * ticksPerMs;
}

bool clean(uint64_t before, uint64_t after, double rate, double ticksPerMs) {
    return after >= before && double(after - before) * rate <= kCleanMs * ticksPerMs;
}

int wrongInRow(int before, bool wrong) { return wrong ? before + 1 : 0; }

State renew(const State& s, uint64_t tsc, int64_t ticks, double rate, double ticksPerMs, bool& wrong) {
    const int64_t told = at(s, tsc);
    const double ahead = double(told - ticks);
    wrong = ahead > kWrongMs * ticksPerMs || -ahead > kWrongMs * ticksPerMs;
    State n;
    n.tsc = tsc;
    n.ticks = std::max(told, ticks);
    n.rate = rate * (1.0 - std::clamp(ahead / (kRenewMs * ticksPerMs), 0.0, 0.5));
    return n;
}

}  // namespace uagfx::fastclock
