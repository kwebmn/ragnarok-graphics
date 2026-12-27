#pragma once
#include <cstdint>

namespace uagfx::win::fineclockwin {

// 3.0.28-beta.3 (core/fine_clock): [frames] fine_clock - the clock the game walks its units by moved on every
// millisecond, not at Windows' timer's ticks alone: uaRO.exe's own import of timeGetTime
void install();
void set(bool on);
// The game's clock as the game reads it - the driver's parts that compare with the times it keeps (casts, numbers)
uint32_t now();

}  // namespace uagfx::win::fineclockwin
