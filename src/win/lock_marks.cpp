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
    panel::Picture ring, gem;
    bool pictures = false;
    std::string ringSrc, gemSrc, ringPrev, gemPrev;
    float w = 0, h = 0, rx = 0, ry = 0, rw = 0, rh = 0, gx = 0, gy = 0, gw = 0, gh = 0;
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
    if (!frames || frames->size() <= 23) {
        if (s.doc.made()) s.doc.show(false);
        if (!on) s.locked = 0;
        return;
    }
    if (!s.pictures) {
        s.ring = cursorart::tinted((*frames)[23], cursorart::Hold::Locked);
        s.gem = cursorart::tinted((*frames)[6], cursorart::Hold::Locked);
        s.pictures = true;
    }
    const double now = double(GetTickCount64()) / 1000.0;
    if (locked != s.locked) {
        s.locked = locked;
        s.since = now;
        if (s.told < 10) {
            ++s.told;
            LOG_INFO("lock marks: %u - the ring under its feet, the gem over its head", locked);
        }
    }
    const lockmarks::Place p = lockmarks::placeOf(box, now - s.since);
    const float x0 = std::min(p.ringX - p.ringW / 2, p.gemX - p.gemW / 2);
    const float x1 = std::max(p.ringX + p.ringW / 2, p.gemX + p.gemW / 2);
    const float y0 = p.gemY - p.gemH / 2, y1 = p.ringY + p.ringH / 2;
    if (!s.doc.made()) {
        s.doc.passive = true;
        s.doc.world = true;
        s.doc.make("lock marks", R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body style="position: absolute;" data-style-width="w + 'px'" data-style-height="h + 'px'">
<img data-attr-src="ring" style="position: absolute;" data-style-left="rx + 'px'" data-style-top="ry + 'px'"
 data-style-width="rw + 'px'" data-style-height="rh + 'px'"/>
<img data-attr-src="gem" style="position: absolute;" data-style-left="gx + 'px'" data-style-top="gy + 'px'"
 data-style-width="gw + 'px'" data-style-height="gh + 'px'"/></body></rml>)RML",
                   [&](Rml::DataModelConstructor& m) {
                       m.Bind("ring", &s.ringSrc);
                       m.Bind("gem", &s.gemSrc);
                       m.Bind("w", &s.w);
                       m.Bind("h", &s.h);
                       m.Bind("rx", &s.rx);
                       m.Bind("ry", &s.ry);
                       m.Bind("rw", &s.rw);
                       m.Bind("rh", &s.rh);
                       m.Bind("gx", &s.gx);
                       m.Bind("gy", &s.gy);
                       m.Bind("gw", &s.gw);
                       m.Bind("gh", &s.gh);
                   });
    }
    if (!s.doc.made()) return;
    const float kk = float(k);
    const std::string ring = uaui::picture(&s.ring, 1, s.ringPrev), gem = uaui::picture(&s.gem, 1, s.gemPrev);
    const float v[10] = {(x1 - x0) * kk, (y1 - y0) * kk, (p.ringX - p.ringW / 2 - x0) * kk,
                         (p.ringY - p.ringH / 2 - y0) * kk, p.ringW * kk, p.ringH * kk,
                         (p.gemX - p.gemW / 2 - x0) * kk, (p.gemY - p.gemH / 2 - y0) * kk, p.gemW * kk, p.gemH * kk};
    float* const now10[10] = {&s.w, &s.h, &s.rx, &s.ry, &s.rw, &s.rh, &s.gx, &s.gy, &s.gw, &s.gh};
    bool changed = ring != s.ringSrc || gem != s.gemSrc;
    for (int i = 0; i < 10; ++i) changed = changed || std::fabs(*now10[i] - v[i]) > 0.25f;
    if (changed) {
        s.ringSrc = ring;
        s.gemSrc = gem;
        for (int i = 0; i < 10; ++i) *now10[i] = v[i];
        s.doc.dirtyAll();
    }
    s.doc.place(int(std::lround(x0 * kk)), int(std::lround(y0 * kk)));
    s.doc.show(true);
}

}  // namespace uagfx::win::lockmarkswin
