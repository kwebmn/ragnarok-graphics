#include "win/exp_bars.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/exp_digits.hpp"
#include "core/exp_rate.hpp"
#include "core/exp_strip.hpp"
#include "core/hash64.hpp"
#include "core/hud_tip.hpp"
#include "core/ui_style.hpp"
#include "win/char_block.hpp"
#include "win/chat_window.hpp"
#include "win/exp_gain.hpp"
#include "win/game_camera.hpp"
#include "win/hud_edit.hpp"
#include "win/hud_tip.hpp"
#include "win/log.hpp"
#include "win/uaui.hpp"
#include "win/window_stack.hpp"
#include "uikit/exp_strip_live.hpp"

namespace uagfx::win::expbars {
namespace {

namespace cb = uagfx::charblock;
namespace xs = uagfx::expstrip;
namespace live = uagfx::uikit::expbar;

constexpr ULONGLONG kTipMs = 300;

struct State {
    bool told = false, on = false, shown = false;
    Look look;
    int targetW = 0, targetH = 0;
    xs::Strip strip;
    uaui::Doc doc;
    live::Model model;
    uint64_t key = 0;
    int pointed = -1;  // the bar pointed at, one of them since when
    ULONGLONG since = 0;
};

State& state() {
    static State s;
    return s;
}

// The thin lines' label: the last gain, its part of each level
std::string labelOf(const cb::Data& d, const cb::Texts& t, const expgain::Label& g) {
    if (!g.ms) return {};
    const double baseOf = g.base > 0 && d.baseNext > 0 ? double(g.base) / double(d.baseNext) : -1;
    const double jobOf = g.job > 0 && d.jobNext > 0 ? double(g.job) / double(d.jobNext) : -1;
    return expgain::text(g.base, g.job, t.decimal, baseOf, jobOf);
}

void hide(State& s) {
    s.shown = false;
    s.pointed = -1;
    s.doc.show(false);
    hudedit::setFoot(0);
}

// The strip with what it says; its markup told of it only when something of that is another
void drawStrip(State& s, const cb::Data& d, const cb::Texts& t, const expdigits::Bars& late, float part) {
    if (!s.doc.made()) {
        s.doc.passive = true;
        if (!s.doc.make("exp bars", live::rml(), [&](Rml::DataModelConstructor& m) { live::bind(m, s.model); })) return;
    }
    const bool words = s.strip.words;
    const expgain::Label g = words ? expgain::Label{} : expgainwin::label();
    const float gain = words     ? d.gainShown
                       : g.ms ? expgain::opacity(g.ms, GetTickCount64(), expgain::kLabelMs, expgain::kFadeMs)
                              : 0.0f;
    const float lit[2] = {late.baseLit, late.jobLit};
    const uint64_t key =
        Key64()
            .all(s.targetW, s.targetH, s.strip.scale, int(s.look.look), d.baseLevel, d.jobLevel, d.baseNow, d.baseNext,
                 d.jobNow, d.jobNext, d.baseExp, d.jobExp, exprate::minutesTo(d.baseNow, d.baseNext, d.basePerHour),
                 exprate::minutesTo(d.jobNow, d.jobNext, d.jobPerHour), d.gainBase, d.gainJob, g.base, g.job, gain > 0)
            .all(lit[0] > 0, lit[1] > 0, t.expMax, t.hour, t.minute, t.toNext, std::string(1, t.decimal),
                 uistyle::generation())
            .value();
    if (key != s.key) {
        s.key = key;
        live::Shown shown;
        shown.strip = s.strip;
        shown.words = {cb::expWords(d, t, false), cb::expWords(d, t, true)};
        if (!words) shown.label = labelOf(d, t, g);
        shown.gain = gain;
        shown.lit = {lit[0], lit[1]};
        s.model = live::modelOf(shown, s.targetW, uaui::textWidth);
        s.doc.dirtyAll();
    } else {  // the fades alone, each frame of theirs
        live::BarV* const bars[2] = {&s.model.base, &s.model.job};
        for (int i = 0; i < 2; ++i) {
            if (!bars[i]->on || (bars[i]->lit == lit[i] && (!words || bars[i]->gop == gain))) continue;
            bars[i]->lit = lit[i];
            if (words) bars[i]->gop = gain;
            s.doc.dirty(i ? "job" : "base");
        }
        if (!words && s.model.gainOp != gain) s.model.gainOp = gain, s.doc.dirty("gain_op");
    }
    s.doc.zoom(s.strip.scale / part);
    s.doc.place(0, s.targetH - int(s.model.h));
    s.doc.show(true);
}

// What the bar pointed at says, over the strip at the cursor
void sayTip(State& s, const cb::Data& d, const cb::Texts& t, double k) {
    int cx = 0, cy = 0, bar = -1;
    if (readHoverCursor(cx, cy)) {
        const float px = float(cx) * float(k), py = float(cy) * float(k);
        bar = xs::pointed(s.strip, px, py, s.targetH,
                          chatwin::pointerOverChat() || windowstack::covers(int(px), int(py)));
    }
    const ULONGLONG now = GetTickCount64();
    if ((bar < 0) != (s.pointed < 0)) s.since = now;
    s.pointed = bar;
    if (bar < 0 || now - s.since < kTipMs) return;
    const bool job = s.strip.bars[size_t(bar)].job;
    hudtip::Tip tip =
        hudtip::of(s.strip.words ? cb::expWords(d, t, job).tip : cb::stripTip(d, t), s.strip.scale, true);
    const float w = float(s.targetW), h = float(s.strip.height);
    hudtip::under(tip, panel::Box{0, float(s.targetH) - h, w, h}, float(cx) * float(k) - tip.box.w / 2, s.targetW,
                  s.targetH);
    hudtipwin::say(tip);
}

}  // namespace

void frame(bool on, const Look& look, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (!s.told || on != s.on || look.look != s.look.look || look.size != s.look.size) {
        s.told = true, s.on = on, s.look = look;
        LOG_INFO("experience bars: [interface] exp_bars = %d, exp_bars_look = %s, exp_bars_size = %d", on ? 1 : 0,
                 expBarsLookToken(look.look), look.size);
    }
    cb::Data d;
    cb::Texts t;
    if (!on || k <= 0 || targetWidth <= 0 || targetHeight <= 0 || !uaui::ready() || !inGameWorld() ||
        !charpanel::expInfo(d, t) || cb::lastLevels(d) || (d.baseExp < 0 && d.jobExp < 0))
        return hide(s);
    const expdigits::Bars late = expgainwin::bars();  // 3.0.29-beta.74: what still flies to them waits
    cb::withhold(d, late.base, late.job);
    const float part = uistyle::partScale(k);
    s.shown = true;
    s.targetW = targetWidth, s.targetH = targetHeight;
    s.strip = xs::stripOf(look.look, d, targetWidth,
                          xs::scaleOf(look.look, part, float(double(targetHeight) / k), look.size));
    if (s.strip.bars.empty()) return hide(s);  // one at its last level, the other not known yet
    hudedit::setFoot(s.strip.words ? s.strip.height : 0);
    drawStrip(s, d, t, late, part);
    sayTip(s, d, t, k);
}

bool end(bool job, float& x, float& y) {
    const State& s = state();
    if (!s.shown) return false;
    const xs::Spot at = xs::endOf(s.strip, job, s.targetW, s.targetH);
    x = at.x, y = at.y;
    return true;
}

}  // namespace uagfx::win::expbars
