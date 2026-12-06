#pragma once
#include <cstdint>
#include <string>

namespace uagfx::iconreads {

// 3.0.24-beta.153 (R-WVP27C «дуже довго почалось прогружати склад»): the item windows' icons are read on the game's
// thread a few a frame (core/read_budget: 4 ms of each 16) - a burst of such first reads told whole in the log once it
// is over: how many, over how long, from where, the slowest - the facts for making them quicker
enum class From : uint8_t { Pack, Game, None };
struct Burst {
    uint32_t reads = 0, pack = 0, game = 0, none = 0, waits = 0;
    double ms = 0, packMs = 0, gameMs = 0, slowestMs = 0;
    double firstAt = 0, lastAt = 0;  // the first read's start, the last one's end (any running clock in ms)
    std::string slowest;             // its file and where it came from
};
constexpr uint32_t kTellFrom = 20;  // a burst told from so many reads
constexpr double kQuietMs = 2000.0;  // over once no read came for so long

// A read noted: ending at `endMs`, `ms` long, `what` its file and where from
void read(Burst& b, double endMs, From from, double ms, const std::string& what);
// A read put off to the next frames by the budget
void waited(Burst& b);
// The burst's line once it is over (kTellFrom reads at least, then none for kQuietMs) - `b` begun anew after it, and
// after a smaller burst gone quiet; "" while it goes on
std::string over(Burst& b, double nowMs);

}  // namespace uagfx::iconreads
