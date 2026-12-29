#pragma once
#include <algorithm>
#include <cstdint>

namespace uagfx::reflexpace {

// 3.0.28-beta.18 (measured 28.12, an RTX 5060 Ti with no limit: Prontera 180 frames with Reflex, 301 without): with
// Reflex the game waits for each frame of its to be shown (core/gpu_timing waitsForEachShown), so its own work and the
// renderer's go one after the other. That is for the mouse and costs nothing while the frames asked for are reached;
// where they are not, [frames] reflex_yield lets the game work one frame ahead till they are again

// One window of about a second: the frames asked for (`target`), a frame's mean time, of it the game's own work and
// its wait for the renderer; the renderer's work a frame by the processor and by the card (0 or below: not measured)
struct Window {
    int target = 60;
    double frameMs = 0, workMs = 0, waitMs = 0;
    double cpuMs = 0, gpuMs = 0;
    uint64_t nowMs = 0;
};

struct State {
    bool ahead = false;
    int slow = 0;           // windows in a row that fell short, waiting
    int room = 0;           // windows in a row with room to wait again
    int need = 3;           // so many of them asked for
    double rendererMs = 0;  // a frame of the renderer's, as the game last waited for it
    uint64_t backAt = 0;    // waiting again since
};

constexpr double kShort = 1.08;  // of the time a frame may take: over it the frames asked for are not reached
constexpr double kGain = 0.9;    // the frame ahead at most so much of the one waited for, or it is not worth it
constexpr double kRoom = 0.85;   // waiting again: the two after each other within so much of the time
constexpr int kNeedMost = 60;
constexpr uint64_t kSoonMs = 30000;  // ahead again so soon after it went back: twice as many windows asked for

// 1: ahead from now on, -1: waits for each frame again, 0: as it was
inline int judge(State& s, const Window& w) {
    if (w.target <= 0 || w.frameMs <= 0) return 0;
    const double most = 1000.0 / w.target;
    if (!s.ahead) {
        s.rendererMs = w.waitMs;
        const bool falls = w.frameMs > kShort * most && std::max({w.workMs, w.waitMs, w.gpuMs}) < kGain * w.frameMs;
        s.slow = falls ? s.slow + 1 : 0;
        if (s.slow < 2) return 0;
        const bool soon = s.backAt && w.nowMs - s.backAt < kSoonMs;
        s.need = soon ? std::min(s.need * 2, kNeedMost) : 3;
        s.ahead = true, s.slow = s.room = 0;
        return 1;
    }
    const double renderer = w.cpuMs > 0 ? std::max(1.25 * w.cpuMs + 0.5, w.gpuMs) : s.rendererMs;
    s.room = w.workMs + renderer < kRoom * most ? s.room + 1 : 0;
    if (s.room < s.need) return 0;
    s.ahead = false, s.slow = s.room = 0, s.backAt = w.nowMs;
    return -1;
}

// 3.0.28-beta.47 (found 29.12 in the logs of a town: 45-50 ms of the game's by itself some 6 s after a map came, the
// renderer's pictures even): back from a frame ahead to waiting for each one shown the game stood till the two pictures
// sent before were shown - its world one step of 50 ms instead of 16.7. Now it comes up to them a little a frame: a
// frame of the game's at most kEaseMs longer than usual till its picture is shown within it
struct Ease {
    int left = 0;    // frames it still has for it; 0: the whole wait
    int frames = 0;  // it took so far
};

constexpr double kEaseMs = 1.5;
constexpr int kEaseFrames = 60;  // not come up by then (the renderer slower than thought): the whole wait

inline void beginEase(Ease& e) { e = Ease{kEaseFrames, 0}; }

// How long the frame just sent is waited for at most: `soFarMs` of the game's frame gone, `usualMs` a frame lately;
// below 0: till it is shown
inline double easeWait(Ease& e, double soFarMs, double usualMs) {
    if (e.left <= 0) return -1.0;
    --e.left;
    ++e.frames;
    return std::max(usualMs + kEaseMs - soFarMs, 0.0);
}

// The frames a second it is judged by: the limit's, with vsync no more than the monitor's; without a limit the
// monitor's (`hz` 0: not known)
inline int target(int fpsLimit, int hz, bool vsync) {
    if (fpsLimit <= 0) return hz > 0 ? hz : 60;
    return vsync && hz > 0 ? std::min(fpsLimit, hz) : fpsLimit;
}

}  // namespace uagfx::reflexpace
