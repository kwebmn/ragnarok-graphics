#pragma once
#include <cstdint>

namespace uagfx::screenrate {

// 3.0.28-beta.3 (the look at the top view 27.12: nearly every player's frames held at 60, a strong card busy a sixth
// of its time): [frames] by_screen - as many frames as the monitor shows, 120-240 a second, while the card has room for
// them. The game moves its units and the camera each frame and its effects by steps of its own (0x7735FC: none taken
// in a frame - the effects stand), so more frames only make the walk smoother. [frames] fps_limit is the least.
struct State {
    bool up = false;
    int slow = 0;         // windows in a row that fell short
    int fell = 0;         // times it was given up
    uint64_t notTill = 0;  // not tried again before (ms)
};

// One window of some 5 seconds judged: `hz` the monitor's (0: not known), `gpuMs` the card's work a frame (below 0:
// not measured), `battery`: running on it
struct Window {
    bool on = false;
    int fpsLimit = 60, hz = 0;
    double fps = 0, gpuMs = -1;
    bool battery = false;
    uint64_t nowMs = 0;
};
// 1: raised now, -1: given up, 0: as it was
int judge(State& s, const Window& w);

// The frames a second at most (0: no limit). With vsync the screen itself holds them: the pacer a little above it
int limit(int fpsLimit, int hz, bool vsync, const State& s);

constexpr double kRoom = 0.6;     // of the screen's frame, the card's work at most to begin
constexpr double kHeld = 0.85;    // of the screen's rate, reached at least to go on
constexpr uint64_t kWaitMs = 60000;  // after the first fall; twice as long after each next

}  // namespace uagfx::screenrate
