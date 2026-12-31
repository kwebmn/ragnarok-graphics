#include "win/loading_bar.hpp"

#include <cstdint>

#include "core/loading_bar.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/log.hpp"
#include "win/ui_sheet.hpp"

namespace uagfx::win::loadingbarwin {
namespace {

namespace lb = uagfx::loadingbar;

// uaRO.exe's: the loading window (FUN_0046b440 makes it 240 x 15 with its bar at +0x64), the bar (its vtable,
// FUN_004493d0; its per cent at +0x48 - a float 0-100 the window's message 0x11 sets, FUN_004493b0)
constexpr gamewnd::Known kLoading{gamewnd::kManager + 0x78, 0x698408};
constexpr uint32_t kBarAt = 0x64, kBarClass = 0x69690C, kProgress = 0x48;

struct State {
    uisheet::Sheet sheet;
    gamewnd::Away game;
    bool on = false, told = false, made = false;
};

State& state() {
    static State s;
    return s;
}

// The game's bar while the game shows it, off the screen while ours is on; 0: it does not show, or stands where it is
uint32_t moveAway(State& s) {
    const uint32_t w = kLoading.now();
    return s.game.hold(w, s.on && w && read32(w + gamewnd::kShown), nullptr) ? w : 0;
}

}  // namespace

void beforeGameDraw() { moveAway(state()); }

void frame(bool on, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (!s.made) {  // over everything, the login's and the loading's screens too
        s.made = true;
        s.sheet.anywhere = true;
        s.sheet.top = true;
    }
    if (on != s.on) {
        s.on = on;
        LOG_INFO("loading bar: [interface] loading_bar = %d", on ? 1 : 0);
    }
    const uint32_t w = moveAway(s);
    const bool show = w && k > 0 && targetWidth > 0 && targetHeight > 0;
    lb::Layout L;
    float progress = 0;
    if (show) {
        const uint32_t bar = read32(w + kBarAt);
        if (!bar || read32(bar) != kBarClass || !readGame(bar + kProgress, &progress, sizeof progress)) progress = 0;
        const gamewnd::Rect r = gamewnd::rectOf(w);
        L = lb::layout(s.game.x(), r.y, r.w, r.h, k, progress);
        if (!s.told) {
            s.told = true;
            LOG_INFO("loading bar: the game's (%dx%d at %d,%d) off the screen, the new one at %.0f,%.0f %.0fx%.0f - "
                     "%s",
                     r.w, r.h, s.game.x(), r.y, double(L.track.x), double(L.track.y), double(L.track.w),
                     double(L.track.h), L.percent.c_str());
        }
    }
    const int gen = show ? int(L.track.x) * 7919 + int(L.track.y) * 131 + int(L.track.w) * 17 + int(L.track.h) +
                               int(L.fill.w) * 3 + int(L.percent.size()) * 101
                         : 0;
    s.sheet.frame("loading bar", show, true, int(L.track.x), int(L.track.y), gen, [&](uisheet::Content& c) {
        c.w = L.track.w, c.h = L.track.h;
        const panel::Box track{0, 0, L.track.w, L.track.h};
        c.rect(c.under, track, L.radius, 0x10141C, 0.88f, 0xFFFFFF, 0.22f, L.edge);
        const panel::Box fill{L.fill.x - L.track.x, L.fill.y - L.track.y, L.fill.w, L.fill.h};
        c.rect(c.over, fill, fill.h / 2, 0xC9A55B, 0.95f);  // the theme's gold
        c.words.push_back(uisheet::Word{0, 0, L.track.w, L.track.h, L.px, L.track.h, L.percent,
                                        c.rgba(0xF4F1EA, 1), "word bold centre halo"});
    });
}

}  // namespace uagfx::win::loadingbarwin
