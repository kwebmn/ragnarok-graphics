#include "win/sleigh_key.hpp"

#include <cmath>

#include "core/sleigh.hpp"
#include "win/log.hpp"

namespace uagfx::win::sleighkey {
namespace {

struct State {
    bool pressed = false;
    bool skipChar = false;
    bool ready = false;
    int shiftMs = 0;
    uint32_t presses = 0;
};

State& now() {
    static State s;
    return s;
}

}  // namespace

bool key(UINT m, WPARAM wp, LPARAM lp) {
    State& s = now();
    if (m == WM_CHAR && s.skipChar) {  // Ctrl+S's letter (0x13)
        s.skipChar = false;
        return wp == 0x13;
    }
    if (m == WM_KEYDOWN && wp == 'S' && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) < 0 &&
        GetKeyState(VK_MENU) >= 0) {
        s.skipChar = true;
        if (((lp >> 30) & 1) == 0) s.pressed = true;  // held: once a press
        return true;
    }
    return false;
}

int frame(bool ready) {
    State& s = now();
    s.ready = ready;
    if (s.pressed) {
        s.pressed = false;
        ++s.presses;
        const double t = double(GetTickCount64()) / 1000.0;
        const double shift = sleigh::summon(t, double(s.shiftMs) / 1000.0);
        s.shiftMs = int(std::llround(shift * 1000.0));
        double along = 0.0;
        const int64_t pass = sleigh::passAt(t + double(s.shiftMs) / 1000.0, along);
        if (ready)
            LOG_INFO("sleigh: Ctrl+Shift+S - its pass %lld now, from the %s (the clock %+.1f s)",
                     static_cast<long long>(pass), sleigh::leftToRight(pass) ? "left" : "right",
                     double(s.shiftMs) / 1000.0);
        else
            LOG_INFO("sleigh: Ctrl+Shift+S - its pass %lld now, but it cannot fly here (its box, the seasons, the "
                     "holiday's days, the night, the 3D view outdoors, Direct3D 12)",
                     static_cast<long long>(pass));
    }
    return s.shiftMs;
}

bool ready() { return now().ready; }

uint32_t presses() { return now().presses; }

}  // namespace uagfx::win::sleighkey
