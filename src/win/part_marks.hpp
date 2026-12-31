#pragma once
#include <string_view>

#include "core/part_clock.hpp"

// 3.0.18-beta.169 (R-45Z47V: the driver's own work at a present grew 2.1 -> 4.7 ms in five minutes): each part of it
// timed (core/part_clock), the dearest told every 30 s; 3.0.29-beta.50: the interface's drawing at the scene's end too
namespace uagfx::win {

partclock::Clock& partTimes();
void partsBegin();  // the parts from here (a present's start, the scene's end)
// 3.0.18-beta.171 (R-UT4N5V: the chat's part 0.7 ms a frame from the start, its rows no longer the cause): a module's
// own marks inside its part too - the log's «the driver's parts» then splits it ("chat layout", "chat rows", ...).
// `name` a literal: kept as it is.
void partMark(std::string_view name);

}  // namespace uagfx::win
