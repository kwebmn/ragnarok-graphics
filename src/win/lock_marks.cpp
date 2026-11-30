#include "win/lock_marks.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

#include "core/cursor_art.hpp"
#include "core/lock_marks.hpp"
#include "win/game_cursors.hpp"
#include "win/log.hpp"
#include "win/uaui.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::lockmarkswin {
namespace {

struct State {
    uaui::Doc doc;
    panel::Picture gem;
    bool pictures = false;
    std::string gemSrc, gemPrev;
    float w = 0, h = 0, gx = 0, gy = 0, gw = 0, gh = 0;
    uint32_t locked = 0;
    double since = 0;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

}  // namespace

void frame(double k) {
    State& s = state();
    std::array<float, 4> box{};
    uint32_t locked = 0;
    const bool on = uaui::ready() && view3dwin::lockedBox(locked, box);
    const std::vector<spr::Image>* frames = on ? gamecursors::frames() : nullptr;
    if (!frames || frames->size() <= 6) {
        if (s.doc.made()) s.doc.show(false);
        if (!on) s.locked = 0;
        return;
    }
    if (!s.pictures) {  // 3.0.24-beta.120: the ring on the ground now (win/ground_marks) - the gem alone here
        s.gem = cursorart::tinted((*frames)[6], cursorart::Hold::Locked);
        s.pictures = true;
    }
    const double now = double(GetTickCount64()) / 1000.0;
    if (locked != s.locked) {
        s.locked = locked;
        s.since = now;
        if (s.told < 10) {
            ++s.told;
            LOG_INFO("lock marks: %u - the gem over its head (its red ring on the ground)", locked);
        }
    }
    const lockmarks::Place p = lockmarks::placeOf(box, now - s.since);
    const float x0 = p.gemX - p.gemW / 2, x1 = p.gemX + p.gemW / 2;
    const float y0 = p.gemY - p.gemH / 2, y1 = p.gemY + p.gemH / 2;
    if (!s.doc.made()) {
        s.doc.passive = true;
        s.doc.world = true;
        s.doc.make("lock marks", R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body style="position: absolute;" data-style-width="w + 'px'" data-style-height="h + 'px'">
<img data-attr-src="gem" style="position: absolute;" data-style-left="gx + 'px'" data-style-top="gy + 'px'"
 data-style-width="gw + 'px'" data-style-height="gh + 'px'"/></body></rml>)RML",
                   [&](Rml::DataModelConstructor& m) {
                       m.Bind("gem", &s.gemSrc);
                       m.Bind("w", &s.w);
                       m.Bind("h", &s.h);
                       m.Bind("gx", &s.gx);
                       m.Bind("gy", &s.gy);
                       m.Bind("gw", &s.gw);
                       m.Bind("gh", &s.gh);
                   });
    }
    if (!s.doc.made()) return;
    const float kk = float(k);
    const std::string gem = uaui::picture(&s.gem, 1, s.gemPrev);
    const float v[6] = {(x1 - x0) * kk, (y1 - y0) * kk, 0.0f, 0.0f, p.gemW * kk, p.gemH * kk};
    float* const now6[6] = {&s.w, &s.h, &s.gx, &s.gy, &s.gw, &s.gh};
    bool changed = gem != s.gemSrc;
    for (int i = 0; i < 6; ++i) changed = changed || std::fabs(*now6[i] - v[i]) > 0.25f;
    if (changed) {
        s.gemSrc = gem;
        for (int i = 0; i < 6; ++i) *now6[i] = v[i];
        s.doc.dirtyAll();
    }
    s.doc.place(int(std::lround(x0 * kk)), int(std::lround(y0 * kk)));
    s.doc.show(true);
}

}  // namespace uagfx::win::lockmarkswin
