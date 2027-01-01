#include "win/uaui.hpp"
#include "win/low_hp_edge.hpp"

#include <windows.h>

#include <algorithm>

#include "core/char_status.hpp"
#include "core/ui_motion.hpp"
#include "core/ui_style.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"

namespace uagfx::win::lowhpedge {
namespace {

struct State {
    int strength = 0;
    bool low = false;
    float k = 0, opacity = 0;
    ULONGLONG changedAt = 0;
    uaui::Doc doc;  // 3.0.18-beta.69 (the big six, B): drawn by uaUI (its world layer)
    float w = 0, h = 0, op = 0;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

}  // namespace

void frame(int strength, double k, int targetWidth, int targetHeight) {
    State& s = state();
    strength = std::clamp(strength, 0, 100);
    if (strength != s.strength) {
        s.strength = strength;
        LOG_INFO("low HP edge: [interface] low_hp_edge = %d", strength);
    }
    charstatus::Status st;
    const bool low = strength > 0 && inGameWorld() && readOwnStatus(st) && st.hpMost > 0 && st.hp > 0 &&
                     int64_t(st.hp) * 4 < int64_t(st.hpMost);
    const ULONGLONG now = GetTickCount64();
    if (low != s.low) {
        s.low = low;
        s.changedAt = now;
        if (s.told < 10 && low) {
            ++s.told;
            LOG_INFO("low HP edge: the screen's edges red (%d %%) - HP %d of %d", strength, st.hp, st.hpMost);
        }
    }
    s.k = float(k);
    const float fade = low ? motion::fadeIn(now, s.changedAt, motion::kToastInMs)
                           : motion::fadeOut(now, s.changedAt, motion::kToastOutMs);
    s.opacity = float(strength) / 100.0f * fade;
    // 3.0.18-beta.69: a radial gradient of uaUI's over the world, under the game's windows
    if (uaui::ready()) {
        if (!s.doc.made()) {
            s.doc.passive = true;
            s.doc.world = true;
            s.doc.make("low hp edge", R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lowhp" data-style-width="w + 'px'" data-style-height="h + 'px'" data-style-opacity="op">
<div class="vign"></div></body></rml>)RML",
                       [&](Rml::DataModelConstructor& m) {
                           m.Bind("w", &s.w);
                           m.Bind("h", &s.h);
                           m.Bind("op", &s.op);
                       });
        }
        if (s.doc.made()) {
            const float w = float(targetWidth), h = float(targetHeight), op = s.opacity;
            if (w != s.w || h != s.h || op != s.op) s.w = w, s.h = h, s.op = op, s.doc.dirtyAll();
            s.doc.place(0, 0);
            s.doc.show(s.opacity > 0);
        }
    }
}

}  // namespace uagfx::win::lowhpedge
