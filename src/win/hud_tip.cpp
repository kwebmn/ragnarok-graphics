#include "win/hud_tip.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "core/hash64.hpp"
#include "core/ui_style.hpp"
#include "win/uaui.hpp"
#include "uikit/hud_tip_live.hpp"

namespace uagfx::win::hudtipwin {
namespace {

namespace live = uagfx::uikit::paneltip;

struct State {
    uaui::Doc doc;
    live::Model model;
    uint64_t key = 0;
    bool failed = false;
};

State& state() {
    static State s;
    return s;
}

std::string themedHex(uint32_t rgb) {
    char b[16];
    std::snprintf(b, sizeof b, "#%06x", unsigned(uaui::themed(rgb, uitheme::Group::Hud) & 0xFFFFFF));
    return b;
}

bool made(State& s) {
    if (s.doc.made() || s.failed) return !s.failed;
    s.doc.passive = true;
    s.doc.top = true;  // over the chat, the windows and the panels
    s.failed = !s.doc.make("hud tip", live::rml(), [&](Rml::DataModelConstructor& m) { live::bind(m, s.model); });
    return !s.failed;  // the panels without their tips (the log has why)
}

}  // namespace

void say(const hudtip::Tip& tip) {
    State& s = state();
    if (tip.lines.empty() || !uaui::ready() || !made(s)) return;
    Key64 all;
    all.all(tip.box.w, tip.box.h, tip.scale, uistyle::generation());
    for (const hudtip::Line& l : tip.lines) all.all(l.text, l.rgb, l.px, l.bold, l.box.x, l.box.y, l.box.w, l.box.h);
    if (const uint64_t key = all.value(); key != s.key) {
        s.key = key;
        s.model = live::modelOf(tip, themedHex);
        s.doc.dirtyAll();
    }
    s.doc.place(int(std::lround(tip.box.x)), int(std::lround(tip.box.y)));
    s.doc.show(true);
}

}  // namespace uagfx::win::hudtipwin
