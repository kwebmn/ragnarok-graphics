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
#include "core/ui_style.hpp"
#include "win/char_block.hpp"
#include "win/chat_window.hpp"
#include "win/exp_gain.hpp"
#include "win/game_camera.hpp"
#include "win/hud_edit.hpp"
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

// 3.0.26-beta.33 (the MCP check 15.12: the tip drawn under the chat's bottom line): the tip in a document of its own on
// the top layer - the strip's is the parts' (z 3), drawn before the chat and the windows. Over the strip, at the cursor
const char* kTipDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="xb" data-style-width="w + 'px'" data-style-height="h + 'px'">
<div class="tip" data-style-left="tip_x + 'px'" data-style-bottom="sh + 'px'" data-style-width="tip_w + 'px'">
 <div class="line" data-for="l : lines">{{l}}</div>
</div>
</body></rml>)RML";

struct Tip {
    uaui::Doc doc;
    bool failed = false;
    float w = 0, h = 0, sh = 0, x = 0, width = 0;
    std::vector<Rml::String> lines;
    uint64_t key = 0;
    ULONGLONG since = 0;
    int bar = -1;  // the one pointed at
};

struct State {
    bool told = false, on = false, shown = false;
    Look look;
    int targetW = 0, targetH = 0;
    xs::Strip strip;
    uaui::Doc doc;
    live::Model model;
    uint64_t key = 0;
    Tip tip;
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
    s.tip.bar = -1;
    s.doc.show(false);
    s.tip.doc.show(false);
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

void drawTip(State& s, const cb::Data& d, const cb::Texts& t, double k, float part) {
    Tip& u = s.tip;
    int cx = 0, cy = 0, bar = -1;
    if (readHoverCursor(cx, cy)) {
        const float px = float(cx) * float(k), py = float(cy) * float(k);
        bar = xs::pointed(s.strip, px, py, s.targetH,
                          chatwin::pointerOverChat() || windowstack::covers(int(px), int(py)));
    }
    const ULONGLONG now = GetTickCount64();
    if ((bar < 0) != (u.bar < 0)) u.since = now;
    u.bar = bar;
    std::vector<std::string> lines;
    if (bar >= 0 && now - u.since >= kTipMs)
        lines = s.strip.words ? cb::expWords(d, t, s.strip.bars[size_t(bar)].job).tip : cb::stripTip(d, t);
    if (lines.empty() || u.failed) return u.doc.show(false);
    if (!u.doc.made()) {
        u.doc.passive = true;
        u.doc.top = true;  // over the chat, the windows and the panels
        u.failed = !u.doc.make("exp bars tip", kTipDoc, [&](Rml::DataModelConstructor& m) {
            m.RegisterArray<std::vector<Rml::String>>();
            m.Bind("w", &u.w);
            m.Bind("h", &u.h);
            m.Bind("sh", &u.sh);
            m.Bind("tip_x", &u.x);
            m.Bind("tip_w", &u.width);
            m.Bind("lines", &u.lines);
        });
        if (u.failed) return;  // the strip without its tip (the log has why)
    }
    const float scale = s.strip.scale;
    float w = 0;
    for (const std::string& l : lines) w = std::max(w, uaui::textWidth(l, 13 * scale, true));
    const float width = std::ceil(w + 24 * scale);
    const float x = std::clamp(std::round(float(cx) * float(k) - width / 2), 0.0f,
                               std::max(0.0f, float(s.targetW) - width));
    Key64 all;
    all.all(s.targetW, s.targetH, s.strip.height, scale, x, width);
    for (const std::string& l : lines) all.add(l);
    if (all.value() != u.key) {
        u.key = all.value();
        u.w = float(s.targetW), u.h = float(s.targetH), u.sh = float(s.strip.height), u.x = x, u.width = width;
        u.lines.assign(lines.begin(), lines.end());
        u.doc.dirtyAll();
    }
    u.doc.zoom(scale / part);
    u.doc.place(0, 0);
    u.doc.show(true);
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
    drawTip(s, d, t, k, part);
}

bool end(bool job, float& x, float& y) {
    const State& s = state();
    if (!s.shown) return false;
    const xs::Spot at = xs::endOf(s.strip, job, s.targetW, s.targetH);
    x = at.x, y = at.y;
    return true;
}

}  // namespace uagfx::win::expbars
