#include "win/exp_gain.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/exp_digits.hpp"
#include "core/ui_style.hpp"
#include "win/exp_bars.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/head_picture.hpp"
#include "win/log.hpp"
#include "win/ui_sheet.hpp"
#include "win/uaui.hpp"

namespace uagfx::win::expgainwin {
namespace {

constexpr uint32_t kOwnAccount = 0x771F7C, kActorFeet = 4;  // an actor's place in the world: x, y (down), z

// The digits' pictures (core/exp_digits): the game's own file read once in the world, then one glyph a frame made
// large - all of them there before a monster can die
struct Glyphs {
    bool asked = false, ok = false;
    size_t made = 0;
    std::array<spritefile::Image, expdigits::kGlyphs> small, big;
    expdigits::Dots dots{};

    bool ready() const { return ok && made == big.size(); }
    void step();
};

void Glyphs::step() {
    if (!asked) {
        asked = true;
        std::string file;
        spritefile::Sprite sprite;
        const bool read = headpicture::readFile("data\\sprite\\\xC0\xCC\xC6\xD1\xC6\xAE\\\xBC\xFD\xC0\xDA.spr", file) &&
                          spritefile::readSpr(file, sprite);  // data\sprite\이팩트\숫자.spr
        const std::vector<spritefile::Image>& digits = sprite.palette.size() >= 10 ? sprite.palette
                                                                                   : sprite.truecolour;
        ok = read && digits.size() >= 10;
        for (int g = 0; g < expdigits::kGlyphs && ok; ++g) {
            small[size_t(g)] = g < 10 ? digits[size_t(g)] : expdigits::sign(g);
            const spritefile::Image& s = small[size_t(g)];
            dots[size_t(g)] = {s.w, s.h};
            ok = s.w > 2 && s.h > 2 && s.w <= 32 && s.h <= 32;
        }
        LOG_INFO("experience gains: %s", ok ? "over the monsters in the game's own digits ([interface] exp_gain_look)"
                                            : "the game's digits not read - a line of words over the monsters");
    } else if (ok && made < big.size()) {
        big[made] = expdigits::enlarged(small[made]);
        ok = big[made].w > 0;
        ++made;
    }
}

// 3.0.18-beta.24 (the plan 2026-11-09-uaui-migration, stage 4 - by hand): the gains over the monsters
// in RmlUi's markup - each a gold word with its outline, its middle at the monster, rising and fading; drawn only
const char* kDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="xg" data-model="expgain" data-style-width="w + 'px'" data-style-height="h + 'px'">
<span class="gain" data-for="f : floaters" data-style-left="f.x - 300 * s + 'px'" data-style-top="f.y - 22 * s + 'px'"
  data-style-opacity="f.op">{{f.text}}</span>
</body></rml>)RML";

struct FloaterV {
    float x = 0, y = 0, op = 0;
    Rml::String text;
};

struct Ui {
    uaui::Doc doc;
    float w = 0, h = 0, s = 1;
    std::vector<FloaterV> floaters;
};

struct State {
    bool on = true, told = false;
    ExpGainLook look = ExpGainLook::Words;
    expgain::Tracker tracker;
    uint32_t me = 0;
    float k = 0;
    int targetW = 0, targetH = 0;
    bool camera = false;  // the view of this frame
    float view[12] = {};
    camera::Projection eye;
    uint64_t toldAt = 0;
    int gainsTold = 0;
    Ui words;
    Glyphs glyphs;
    uisheet::Sheet digits;
    uisheet::Sheet flying;  // 3.0.29-beta.74: on their way to the bars - over the panels and the chat
    int gen = 0;
};

State& state() {
    static State s;
    return s;
}

// The look in force: no digits before they are read, and none to the bars while there are no bars
ExpGainLook lookNow(const State& s) {
    float x = 0, y = 0;
    if (!s.glyphs.ready()) return ExpGainLook::Words;
    return s.look == ExpGainLook::Bar && !expbars::end(false, x, y) ? ExpGainLook::Heal : s.look;
}

// Where a number starts on the screen now, the target's pixels; false: behind the eye
bool placeNow(const State& s, const expgain::Floater& f, float& x, float& y) {
    if (!s.camera) x = f.at.x, y = f.at.y;
    else if (!expgain::seenAt(f.at, s.view, s.eye, x, y)) return false;
    x *= s.k, y *= s.k;
    return true;
}

void drawWords(State& s, bool on, uint64_t now) {
    Ui& u = s.words;
    std::vector<FloaterV> list;
    for (const expgain::Floater& f : s.tracker.floaters()) {
        const float op = expgain::opacity(f.ms, now, expgain::kFloatMs, expgain::kFadeMs);
        float x = 0, y = 0;
        if (!on || op <= 0 || !placeNow(s, f, x, y)) continue;
        list.push_back(FloaterV{std::round(x), std::round(y - expgain::rise(f, now) * s.k), op,
                                expgain::text(f.base, f.job, ',')});
    }
    if (!uaui::ready() || list.empty()) {
        u.doc.show(false);
        return;
    }
    if (!u.doc.made()) {
        u.doc.passive = true;
        if (!u.doc.make("exp gain", kDoc, [&](Rml::DataModelConstructor& m) {
                if (auto f = m.RegisterStruct<FloaterV>()) {
                    f.RegisterMember("x", &FloaterV::x);
                    f.RegisterMember("y", &FloaterV::y);
                    f.RegisterMember("op", &FloaterV::op);
                    f.RegisterMember("text", &FloaterV::text);
                }
                m.RegisterArray<std::vector<FloaterV>>();
                m.Bind("w", &u.w);
                m.Bind("h", &u.h);
                m.Bind("s", &u.s);
                m.Bind("floaters", &u.floaters);
            }))
            return;
    }
    // 3.0.18-beta.173 (R-AKUGNX: «exp gain» all its data said again each frame - up to 69 times a second): the
    // floaters each frame (they rise), the sizes on a change alone
    const float scale = uistyle::partScale(s.k);
    if (u.w != float(s.targetW)) u.w = float(s.targetW), u.doc.dirty("w");
    if (u.h != float(s.targetH)) u.h = float(s.targetH), u.doc.dirty("h");
    if (u.s != scale) u.s = scale, u.doc.dirty("s");
    u.floaters = std::move(list);
    u.doc.dirty("floaters");
    u.doc.place(0, 0);
    u.doc.show(true);
}

// One number as it is now: how it looks, its middle on the screen
struct Number {
    long long value = 0;
    bool job = false;
    expdigits::Moment at;
    float x = 0, y = 0, rest = 0;  // rest: its digits' height where it stands
};

Number numberNow(const State& s, ExpGainLook look, const expgain::Floater& f, bool job, float x, float y,
                 uint64_t now) {
    Number n;
    const bool alone = f.base <= 0 || f.job <= 0;
    const float scale = uistyle::partScale(s.k);
    n.value = job ? f.job : f.base, n.job = job;
    n.at = expdigits::at(look, job, alone, float(now - f.ms));
    n.rest = expdigits::restHigh(job, alone) * scale;
    n.x = x + n.at.x * scale, n.y = y + n.at.y * scale;
    float endX = 0, endY = 0;
    if (n.at.across > 0 && expbars::end(job, endX, endY))
        n.x += (endX - n.x) * n.at.across, n.y += (endY - n.y) * n.at.down;
    return n;
}

// ... its digits: each glyph's picture made as large as it stands, a falling one's twice that, a shrinking one's half
void drawNumber(State& s, uisheet::Sheet& sheet, uisheet::Content& c, const Number& n) {
    const expdigits::Moment& m = n.at;
    const float rest = n.rest, high = m.high * uistyle::partScale(s.k);
    const bool job = n.job, still = std::fabs(high - rest) < 0.5f;
    const float size = still || (m.across > 0 && high > 0.6f * rest) ? rest : m.across > 0 ? rest / 2 : 2 * rest;
    const std::vector<expdigits::Placed> at = expdigits::row(n.value, job, n.x, n.y, still ? rest : high,
                                                             s.glyphs.dots);
    const std::vector<expdigits::Placed> made = still ? at : expdigits::row(n.value, job, 0, 0, size, s.glyphs.dots);
    for (size_t i = 0; i < at.size(); ++i) {
        const expdigits::Placed& p = at[i];
        const int w = made[i].w, h = made[i].h;
        const std::string key = std::to_string(p.glyph) + (job ? "b" : "g") + std::to_string(w) + "x" +
                                std::to_string(h);
        const std::string source = sheet.made(key, w, h, [&](panel::Picture& to) {
            to.px = expdigits::coloured(s.glyphs.big[size_t(p.glyph)], job ? expdigits::kBlue : expdigits::kGold,
                                        to.width, to.height).argb;
        });
        c.icons.push_back(uisheet::Icon{float(p.x), float(p.y), float(p.w), float(p.h), m.opacity, source});
    }
}

void drawDigits(State& s, ExpGainLook look, uint64_t now) {
    std::vector<Number> over, flying;  // over the monsters; off to the bars
    if (look != ExpGainLook::Words)
        for (const expgain::Floater& f : s.tracker.floaters()) {
            float x = 0, y = 0;
            if (now < f.ms || !placeNow(s, f, x, y)) continue;
            for (const bool job : {false, true}) {
                const Number n = numberNow(s, look, f, job, x, y, now);
                if (n.value > 0 && n.at.opacity > 0) (n.at.across > 0 ? flying : over).push_back(n);
            }
        }
    const auto draw = [&](uisheet::Sheet& sheet, const char* name, const std::vector<Number>& all) {
        const bool on = !all.empty();
        return sheet.frame(name, on, false, 0, 0, on ? ++s.gen : s.gen, [&](uisheet::Content& c) {
            c.w = float(s.targetW), c.h = float(s.targetH);
            for (const Number& n : all) drawNumber(s, sheet, c, n);
        });
    };
    s.digits.world = true;
    draw(s.digits, "exp digits", over);
    if (draw(s.flying, "exp digits flying", flying)) s.flying.doc().raise(4);  // the panels' are at 3
}

// Where it died: over its head, and its feet in the world
expgain::Place placeOfDeath(const State& s, uint32_t id, const float box[4]) {
    const float x = (box[0] + box[2]) / 2, y = box[1];
    float feet[3] = {}, view[12];
    const uint32_t actor = actorAddress(id);
    if (actor && s.k > 0 && readGame(actor + kActorFeet, feet, sizeof feet) && readGameCamera(view))
        return expgain::placeOf(feet, x, y, view, s.eye);
    expgain::Place at;
    at.x = x, at.y = y;
    return at;
}

}  // namespace

void packet(const packets::Event& e) {
    State& s = state();
    const uint32_t me = read32(kOwnAccount);
    if (!me) return;
    if (me != s.me) {  // another character
        s.me = me;
        s.tracker.reset();
    }
    const uint64_t now = GetTickCount64();
    if (const auto* h = std::get_if<packets::Hit>(&e)) {
        if (h->source == me && h->target && h->target != me) s.tracker.hit(h->target, now + h->delay);
    } else if (const auto* v = std::get_if<packets::Vanish>(&e)) {
        uint64_t shownAt = 0;
        if (v->type != 1 || v->id == me || !s.tracker.died(v->id, &shownAt)) return;
        float box[4] = {};
        if (readActorBox(v->id, box)) s.tracker.killedAt(placeOfDeath(s, v->id, box), now, shownAt);
    } else if (const auto* x = std::get_if<packets::StatusLong>(&e)) {
        if (x->type == 1 || x->type == 2) s.tracker.experience(x->type, x->value, now);
    }
}

void frame(bool on, ExpGainLook look, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (on != s.on || look != s.look || !s.told) {
        s.told = true;
        s.on = on, s.look = look;
        LOG_INFO("experience gains: [interface] exp_gain = %d, exp_gain_look = %s", on ? 1 : 0, expGainLookToken(look));
    }
    const uint64_t now = GetTickCount64();
    s.tracker.step(now);
    const bool world = on && k > 0 && targetWidth > 0 && targetHeight > 0 && inGameWorld();
    if (world) {
        s.k = float(k), s.targetW = targetWidth, s.targetH = targetHeight;
        s.eye = camera::projectionFor(int(std::lround(double(targetWidth) / k)),
                                      int(std::lround(double(targetHeight) / k)));
        if (look != ExpGainLook::Words) s.glyphs.step();
        const std::vector<expgain::Floater>& all = s.tracker.floaters();
        s.camera = !all.empty() && readGameCamera(s.view);
        if (!all.empty() && all.back().ms > s.toldAt && s.gainsTold < 10) {
            ++s.gainsTold;
            s.toldAt = all.back().ms;
            LOG_INFO("experience gains: %s over the monster",
                     expgain::text(all.back().base, all.back().job, ',').c_str());
        }
    }
    const ExpGainLook shown = lookNow(s);
    drawWords(s, world && shown == ExpGainLook::Words, now);
    drawDigits(s, world ? shown : ExpGainLook::Words, now);
}

expgain::Label label() {
    const State& s = state();
    return s.on ? s.tracker.label() : expgain::Label{};
}

expdigits::Bars bars() {
    const State& s = state();
    return s.on && lookNow(s) == ExpGainLook::Bar ? expdigits::bars(s.tracker, GetTickCount64()) : expdigits::Bars{};
}

}  // namespace uagfx::win::expgainwin
