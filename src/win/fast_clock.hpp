#pragma once

namespace uagfx::win {

// 3.0.28-beta.11 (core/fast_clock): Windows' clock timed at the start; a dear one - this DLL's own
// QueryPerformanceCounter answered from the processor's counter. A line into the log either way.
void installFastClock();
void tellFastClock();  // 3.0.28-beta.13: a line once it is given up (asked every half a minute)

}  // namespace uagfx::win
