#pragma once
#include <cstdint>

namespace uagfx::finer {

// 3.0.28-beta.3 (the look at the top view 27.12: a strong card busy 2.7 ms of its 16.7): [quality] finer - the card's
// idle time spent on a finer picture, while there is some. Without DLSS the whole picture drawn larger and made smaller
// (render_scale's way) at 200 per cent - four pixels for each, so the letters stay as sharp as they are; with DLSS the
// world at the picture's own size (DLAA). Only when the card's work is expected to stay well inside a frame; back when
// the frames fall short.
struct State {
    int level = 0;         // steps up, 0: as set
    int slow = 0;
    int calm = 0;          // windows in a row with room for the next step
    int fell = 0;
    uint64_t notTill = 0;
};
struct Window {
    bool on = false;       // set, and nothing lowered for the frames (keep_fps, the light modes, the battery)
    int most = 0;          // steps there are here (steps)
    double grows = 2.25;   // the pixels of the next step against now
    int fps = 60;          // the frames a second held
    double seen = 0, gpuMs = -1;
    uint64_t nowMs = 0;
};
int judge(State& s, const Window& w);  // 1: a step finer, -1: back, 0: as it was

// The steps there are over the player's own: with DLSS one (none at DLAA already), else by render_scale
int steps(bool dlss, bool dlaa, int renderScale);
int scaleAt(int renderScale, int level);     // the per cents drawn
double growth(bool dlss, int renderScale);  // the step's pixels against the player's own

// 3.0.28-beta.4, by TestHD 28.12 (2244x1262): 200 % took 11.7 ms where 100 % took 3.45 - 3.4 times for 4 times the
// pixels; DLAA 4.0 where Quality took 3.1. Until now the pixels alone were reckoned, 0.6 of a frame: no room for it
constexpr double kRoom = 0.72;  // of a frame the next step may take
constexpr double kByPixels = 0.8;  // the share of the card's work that grows with them

}  // namespace uagfx::finer
