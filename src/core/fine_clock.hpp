#pragma once
#include <cstdint>

namespace uagfx::fineclock {

// 3.0.28-beta.3 (the look at the top view 27.12, TestHD walking at an even 60 frames: the ground went 6 and 9 pixels a
// frame by turns, at 144 some frames did not move at all): the game walks its units by timeGetTime() (0x54BFC0: the
// way gone is the time gone), and Windows moves that clock on only at its timer's ticks, several milliseconds apart.
// The clock given to the game instead: the same count of milliseconds, moved on by the processor's counter between the
// ticks. It never goes back - the game divides the unsigned difference of two readings into its steps (0x421E90).
class Clock {
  public:
    explicit Clock(int64_t ticksPerSecond = 1000) : perSecond_(ticksPerSecond > 0 ? ticksPerSecond : 1000) {}
    // windows: timeGetTime() now; ticks: the counter now; on: off gives Windows' own (still never back)
    uint32_t at(uint32_t windows, int64_t ticks, bool on);

  private:
    int64_t perSecond_;  // whole numbers alone: Direct3D 7 leaves the processor's floats at 24 bits
    bool begun_ = false;
    int64_t from_ = 0;      // the counter at base_
    uint32_t base_ = 0;
    uint32_t last_ = 0;     // what was given last
};

// The two clocks run apart by more than a tick of Windows' (15.6 ms) and its lateness: put together again
constexpr int kApartMs = 40;

}  // namespace uagfx::fineclock
