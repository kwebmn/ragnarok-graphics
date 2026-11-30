#include "win/edge_arrow.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/cursor_art.hpp"
#include "core/view3d.hpp"
#include "win/game_cursors.hpp"
#include "win/log.hpp"
#include "win/uaui.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::edgearrowwin {
namespace {

struct State {
    uaui::Doc doc;
    panel::Picture arrow, gem;
    int px = 0;
    bool gemMade = false;
    std::string arrowSrc, gemSrc, arrowPrev, gemPrev;
    float w = 0, h = 0, ax = 0, aw = 0, a = 0, gx = 0, gy = 0, gw = 0, gh = 0;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

}  // namespace

void frame(double k) {
    State& s = state();
    float side = 0, ahead = 0, halfFov = 0;
    int w = 0, h = 0;
    const bool off = uaui::ready() && view3dwin::lockOffScreen(side, ahead, halfFov, w, h);
    const std::optional<view3d::Edge> e = off ? view3d::edgeOf(side, ahead, halfFov, w, h) : std::nullopt;
    if (!e) {
        if (s.doc.made()) s.doc.show(false);
        return;
    }
    const float kk = float(k);
    const int px = std::max(1, int(std::lround(2.0 * double(kk))));
    if (px != s.px) {
        s.arrow = cursorart::edgeArrow(px);
        s.px = px;
    }
    if (!s.gemMade)
        if (const std::vector<spr::Image>* f = gamecursors::frames(); f && f->size() > 6) {
            s.gem = cursorart::tinted((*f)[6], cursorart::Hold::Locked);
            s.gemMade = true;
        }
    if (!s.doc.made()) {
        s.doc.passive = true;
        s.doc.world = true;
        s.doc.make("edge arrow", R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body style="position: absolute;" data-style-width="w + 'px'" data-style-height="h + 'px'">
<img data-attr-src="arrow" style="position: absolute; top: 0;" data-style-left="ax + 'px'"
 data-style-width="aw + 'px'" data-style-height="aw + 'px'" data-style-transform="'rotate(' + a + 'deg)'"/>
<img data-attr-src="gem" data-if="gw > 0" style="position: absolute;" data-style-left="gx + 'px'"
 data-style-top="gy + 'px'" data-style-width="gw + 'px'" data-style-height="gh + 'px'"/></body></rml>)RML",
                   [&](Rml::DataModelConstructor& m) {
                       m.Bind("arrow", &s.arrowSrc);
                       m.Bind("gem", &s.gemSrc);
                       m.Bind("w", &s.w);
                       m.Bind("h", &s.h);
                       m.Bind("ax", &s.ax);
                       m.Bind("aw", &s.aw);
                       m.Bind("a", &s.a);
                       m.Bind("gx", &s.gx);
                       m.Bind("gy", &s.gy);
                       m.Bind("gw", &s.gw);
                       m.Bind("gh", &s.gh);
                   });
    }
    if (!s.doc.made()) return;
    const float aw = float(s.arrow.width);  // screen pixels already
    const float gw = s.gemMade ? float(s.gem.width) * 2.0f * kk : 0.0f;
    const float gh = s.gemMade ? float(s.gem.height) * 2.0f * kk : 0.0f;
    const bool right = e->x > float(w) / 2.0f;
    // the arrow at its point, the gem beside it toward the middle
    const float bw = aw + 6.0f * kk + gw, bh = std::max(aw, gh);
    const float x0 = e->x * kk - (right ? bw - aw / 2.0f : aw / 2.0f), y0 = e->y * kk - bh / 2.0f;
    const std::string arrow = uaui::picture(&s.arrow, px, s.arrowPrev);
    const std::string gem = s.gemMade ? uaui::picture(&s.gem, 1, s.gemPrev) : std::string();
    const float ax = right ? bw - aw : 0.0f;
    const float v[9] = {bw, bh, ax, aw, e->angle, right ? 0.0f : aw + 6.0f * kk, (bh - gh) / 2.0f, gw, gh};
    float* const now9[9] = {&s.w, &s.h, &s.ax, &s.aw, &s.a, &s.gx, &s.gy, &s.gw, &s.gh};
    bool changed = arrow != s.arrowSrc || gem != s.gemSrc;
    for (int i = 0; i < 9; ++i) changed = changed || std::fabs(*now9[i] - v[i]) > 0.25f;
    if (changed) {
        s.arrowSrc = arrow;
        s.gemSrc = gem;
        for (int i = 0; i < 9; ++i) *now9[i] = v[i];
        s.doc.dirtyAll();
    }
    s.doc.place(int(std::lround(x0)), int(std::lround(y0)));
    s.doc.show(true);
    if (s.told < 5) {
        ++s.told;
        LOG_INFO("edge arrow: the locked one off the screen - at %.0f, %.0f pointing %.0f degrees", e->x, e->y,
                 e->angle);
    }
}

}  // namespace uagfx::win::edgearrowwin
