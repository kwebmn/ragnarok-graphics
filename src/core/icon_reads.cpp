#include "core/icon_reads.hpp"

#include <cstdio>

namespace uagfx::iconreads {

void read(Burst& b, double endMs, From from, double ms, const std::string& what) {
    if (b.reads == 0) b.firstAt = endMs - ms;
    b.lastAt = endMs;
    ++b.reads;
    b.ms += ms;
    if (from == From::Pack) {
        ++b.pack;
        b.packMs += ms;
    } else if (from == From::Game) {
        ++b.game;
        b.gameMs += ms;
    } else {
        ++b.none;
    }
    if (ms > b.slowestMs || b.slowest.empty()) {
        b.slowestMs = ms;
        b.slowest = what;
    }
}

void waited(Burst& b) { ++b.waits; }

std::string over(Burst& b, double nowMs) {
    if (b.reads == 0 || nowMs - b.lastAt < kQuietMs) return "";
    std::string line;
    if (b.reads >= kTellFrom) {
        char buf[640];
        std::snprintf(buf, sizeof buf,
                      "client tables: %u icons read over %.1f s on the game's thread (put off to the next frames %u "
                      "times) - %.1f ms of reading: the AI texture pack's %u in %.1f ms, the game's own %u in %.1f ms, "
                      "%u not found; the slowest %.1f ms (%s)",
                      b.reads, (b.lastAt - b.firstAt) / 1000.0, b.waits, b.ms, b.pack, b.packMs, b.game, b.gameMs,
                      b.none, b.slowestMs, b.slowest.c_str());
        line = buf;
    }
    b = Burst{};
    return line;
}

}  // namespace uagfx::iconreads
