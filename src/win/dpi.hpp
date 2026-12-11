#pragma once
#include <windows.h>

namespace uagfx::win {

// The window's client area in the screen's real pixels (physical), or the size Windows tells this game. uaRO.exe is
// not DPI-aware: under Windows scaling it is told a smaller size and Windows stretches its window, unless the frame
// is shown in real pixels (stage 3 spec §2: measured pixel for pixel on the game's own window).
SIZE clientPixels(HWND hwnd, bool physical);

// While it lives, this thread is per-monitor DPI aware: what it measures and places is in the screen's real pixels.
// Windows 10 1607 and newer; before that active() is false and nothing changes.
class RealPixels {
public:
    RealPixels();
    ~RealPixels();
    RealPixels(const RealPixels&) = delete;
    RealPixels& operator=(const RealPixels&) = delete;
    bool active() const { return old_ != nullptr; }

private:
    DPI_AWARENESS_CONTEXT old_ = nullptr;
};

// 3.0.25-beta.39 (the desktop's MCP check 11.12: the first start after an update - 37 s of the renderer's shaders -
// came up 1024 x 768 real pixels on a 175 % monitor, the same window 1796 x 1348 the start before): while it lives,
// this thread measures and places in the game's own points, its awareness as it started (DPI unaware, or as its
// compatibility settings make it; noteGamePoints on its thread before its window). The game's window made per-monitor
// aware ([display] dpi_aware), Windows runs its window procedure in that awareness - a frame drawn from one of its
// messages had placed the window in real pixels
class GamePoints {
public:
    GamePoints();
    ~GamePoints();
    GamePoints(const GamePoints&) = delete;
    GamePoints& operator=(const GamePoints&) = delete;
    bool changed() const { return changed_; }  // the thread was in another awareness (a window procedure's)

private:
    DPI_AWARENESS_CONTEXT old_ = nullptr;
    bool changed_ = false;
};

void noteGamePoints();

}  // namespace uagfx::win
