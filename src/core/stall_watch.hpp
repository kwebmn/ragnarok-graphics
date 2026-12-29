#pragma once
#include <cstdint>

namespace uagfx::stallwatch {

// 3.0.11-beta.94 (R-3S33MK «чтото лагает игра»: the game's thread stood still 15 s and 5 s - Windows put its «not
// responding» ghost over the window - and the log did not say where): the game's thread watched by its message loop's
// beats (each PeekMessageA of uaRO.exe, win/stall_watch) from the profiler's thread. A second without a beat begins a
// stall (the thread sampled from then, win/profiler); the next beat ends it, its length from the last beat seen.
constexpr uint64_t kStillMs = 1000;
// 3.0.18-beta.2: 15 s without a beat - a hang (win/profiler: the log tells where the thread stands, a minidump)
constexpr uint64_t kHangMs = 15000;

enum class Event { None, Began, Ended };

class Watch {
public:
    // The beats counted so far, now (ms)
    Event look(uint32_t beats, uint64_t nowMs);
    bool still() const { return still_; }
    uint64_t stillMs() const { return stillMs_; }  // the last stall's length, at its end
    uint64_t stillFor(uint64_t nowMs) const { return still_ ? nowMs - changedMs_ : 0; }  // the stall now, so far
    bool hangDue(uint64_t nowMs);  // 3.0.18-beta.2: kHangMs into this stall - true once a stall

private:
    bool seen_ = false, still_ = false, hangTold_ = false;
    uint32_t beats_ = 0;
    uint64_t changedMs_ = 0, stillMs_ = 0;
};

// 3.0.28-beta.7 (the reports of 16-28.12: a game's frame of 80-900 ms in 655 half minutes of 1924, in three of four the
// game's thread at work itself - the log told how long, not on what): a frame past kSlowMs is sampled till its end, one
// of kSlowTellMs and more told, a map's load and a stall (above) have their own
constexpr uint64_t kSlowMs = 40;  // 3.0.28-beta.34: 80; 3.0.28-beta.38: by the usual frame (core/jerk_log)
constexpr int kSlowTold = 150;  // a game's, at most
constexpr uint64_t kSlowGapMs = 2000;  // 3.0.28-beta.38: between two told

class SlowFrame {
public:
    // The pictures shown so far (3.0.28-beta.8), now (ms); `busy`: another of the watches has the thread - none of ours
    // 3.0.28-beta.38: slow from `slowMs`
    Event look(uint32_t shown, uint64_t nowMs, bool busy, uint64_t slowMs = kSlowMs);
    bool slow() const { return slow_; }
    uint64_t lastMs() const { return lastMs_; }  // the last slow frame's length, at its end

private:
    bool seen_ = false, slow_ = false;
    uint32_t beats_ = 0;
    uint64_t changedMs_ = 0, lastMs_ = 0;
};

}  // namespace uagfx::stallwatch
