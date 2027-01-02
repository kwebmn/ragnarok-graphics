#include "win/exp_gain.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/exp_back.hpp"
#include "core/exp_digits.hpp"
#include "core/exp_sheet.hpp"
#include "core/ui_style.hpp"
#include "win/exp_bars.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/head_picture.hpp"
#include "win/log.hpp"
#include "win/uaui.hpp"
#include "uikit/triangles.hpp"

namespace uagfx::win::expgainwin {
namespace {

constexpr uint32_t kOwnAccount = 0x771F7C, kActorFeet = 4;  // an actor's place in the world: x, y (down), z

// 3.0.29-beta.76: the numbers and what is behind them drawn by the card - two lots of triangles a document: colours
// alone, and over them what comes from the one picture (core/exp_sheet)
const char* kDigits = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="xg"><ua-mesh id="plain" style="position: absolute; left: 0px; top: 0px;"></ua-mesh>
<ua-mesh id="pictured" style="position: absolute; left: 0px; top: 0px;"></ua-mesh></body></rml>)RML";

struct Layer {
    uaui::Doc doc;
    uagfx::uaui::Triangles plain, pictured;
};

// The digits' picture: the game's own files read once in the world, then one glyph a frame made as large as it is
// shown - all of it there before a monster can die
struct Digits {
    bool asked = false, ok = false;
    float unit = 0;  // the target's pixels to one of core/exp_digits' laws
    expsheet::Sheet sheet;
    Layer over, flying;  // flying, 3.0.29-beta.74: on their way to the bars - over the panels and the chat

    bool ready() const { return ok && sheet.whole(); }
    void step(float size, bool stars);
    void read();
};

void Digits::read() {
    const auto frames = [](const char* file, size_t least) {
        std::string bytes;
        spritefile::Sprite sprite;
        if (!headpicture::readFile(file, bytes) || !spritefile::readSpr(bytes, sprite)) sprite = {};
        return sprite.palette.size() >= least ? sprite.palette : sprite.truecolour;
    };
    const std::vector<spritefile::Image> digits =
        frames("data\\sprite\\\xC0\xCC\xC6\xD1\xC6\xAE\\\xBC\xFD\xC0\xDA.spr", 10);  // data\sprite\이팩트\숫자.spr
    const std::vector<spritefile::Image> marks =
        frames("data\\sprite\\\xC0\xCC\xC6\xD1\xC6\xAE\\msg.spr", 4);  // ... msg.spr: the fourth a critical hit's star
    expsheet::Sheet::Glyphs glyphs;
    ok = digits.size() >= 10;
    for (int g = 0; g < expdigits::kGlyphs && ok; ++g) {
        spritefile::Image& to = glyphs[size_t(g)];
        to = g < 10 ? digits[size_t(g)] : expdigits::sign(g);
        ok = to.w > 2 && to.h > 2 && to.w <= 32 && to.h <= 32;
    }
    const bool star = marks.size() >= 4 && marks[3].w > 20 && marks[3].h > 20 && marks[3].w <= 128 && marks[3].h <= 128;
    if (ok) sheet.give(std::move(glyphs), star ? marks[3] : spritefile::Image{});
    LOG_INFO("experience gains: %s%s", ok ? "over the monsters in the game's own digits ([interface] exp_gain_look)"
                                          : "the game's digits not read - a line of words over the monsters",
             star ? "" : "; no critical hit's star read");
}

void Digits::step(float size, bool stars) {
    unit = size;
    if (!asked) asked = true, read();
    else if (ok) sheet.make(unit, stars);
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
    Look look;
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
    Digits digits;
};

State& state() {
    static State s;
    return s;
}

// The look in force: no digits before they are read, and none to the bars while there are no bars
ExpGainLook lookNow(const State& s) {
    float x = 0, y = 0;
    if (!s.digits.ready()) return ExpGainLook::Words;
    return s.look.look == ExpGainLook::Bar && !expbars::end(false, x, y) ? ExpGainLook::Heal : s.look.look;
}

// 3.0.29-beta.78: how near one another two of these numbers can start, the game's pixels
expgain::Room roomNow(const State& s, long long base, long long job) {
    if (s.k <= 0) return {};
    const ExpGainLook look = lookNow(s);
    if (look != ExpGainLook::Words) {
        const expgain::Room room = expdigits::roomOf(look, base, job, s.digits.unit, s.digits.sheet.dots());
        return {room.across / s.k, room.down / s.k};
    }
    const float scale = uistyle::partScale(s.k);
    const float wide = uaui::textWidth(expgain::text(base, job, ','), 15 * scale, true);
    return {std::max(0.0f, wide) / s.k, 20 * scale / s.k};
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

void showLayer(State& s, Layer& l, const char* name, bool world) {
    if (!uaui::ready() || (l.plain.indices.empty() && l.pictured.indices.empty())) {
        l.doc.show(false);
        return;
    }
    if (!l.doc.made()) {
        l.doc.passive = true;
        l.doc.world = world;
        if (!l.doc.make(name, kDigits, {})) return;
        if (!world) l.doc.raise(4);  // the panels' are at 3
    }
    uikit::showTriangles(l.doc.byId("plain"), "", l.plain);
    uikit::showTriangles(l.doc.byId("pictured"), uaui::live(s.digits.sheet.picture()), l.pictured);
    l.doc.prop("width", std::to_string(s.targetW) + "px");
    l.doc.prop("height", std::to_string(s.targetH) + "px");
    l.doc.place(0, 0);
    l.doc.show(true);
}

void drawDigits(State& s, ExpGainLook look, uint64_t now) {
    Digits& d = s.digits;
    for (Layer* l : {&d.over, &d.flying}) l->plain.clear(), l->pictured.clear();
    std::vector<std::array<expdigits::Number, 2>> kills;
    std::vector<expback::Place> places;
    if (look != ExpGainLook::Words)
        for (const expgain::Floater& f : s.tracker.floaters()) {
            float x = 0, y = 0;
            if (now < f.ms || !placeNow(s, f, x, y)) continue;
            kills.push_back(expdigits::numbers(look, f.base, f.job, float(now - f.ms), x, y, d.unit, d.sheet.dots()));
            places.push_back({x, y, (kills.back()[0].value > 0 ? kills.back()[0] : kills.back()[1]).since});
            for (expdigits::Number& n : kills.back()) {
                float endX = 0, endY = 0;
                if (n.across > 0 && expbars::end(n.job, endX, endY))
                    n.x += (endX - n.x) * n.across, n.y += (endY - n.y) * n.down;
            }
        }
    const std::array<expback::Star, 2> stars = d.sheet.stars();
    for (size_t i = 0; i < kills.size(); ++i)
        expback::behind(s.look.back, look, kills[i], expback::dimmed(places, i, expback::kApart * d.unit), stars,
                        d.over.plain, d.over.pictured);
    for (const std::array<expdigits::Number, 2>& kill : kills)
        for (const expdigits::Number& n : kill)
            if (n.value > 0) d.sheet.draw((n.across > 0 ? d.flying : d.over).pictured, n);
    showLayer(s, d.over, "exp digits", true);
    showLayer(s, d.flying, "exp digits flying", false);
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
        // 3.0.29-beta.77: one's homunculus and mercenary too - what they kill is their master's experience
        if ((h->source == me || h->companion) && h->target && h->target != me)
            s.tracker.hit(h->target, now + h->delay);
    } else if (const auto* v = std::get_if<packets::Vanish>(&e)) {
        uint64_t shownAt = 0;
        if (v->type != 1 || v->id == me || !s.tracker.died(v->id, &shownAt)) return;
        float box[4] = {};
        if (readActorBox(v->id, box)) s.tracker.killedAt(placeOfDeath(s, v->id, box), now, shownAt);
    } else if (const auto* x = std::get_if<packets::StatusLong>(&e)) {
        if (x->type == 1 || x->type == 2) s.tracker.gained(x->type == 2, x->gained, now);
    }
}

void frame(bool on, const Look& look, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (on != s.on || look.look != s.look.look || look.back != s.look.back || look.size != s.look.size || !s.told) {
        s.told = true;
        s.on = on, s.look = look;
        LOG_INFO("experience gains: [interface] exp_gain = %d, exp_gain_look = %s, exp_gain_back = %s, "
                 "exp_gain_size = %d", on ? 1 : 0, expGainLookToken(look.look), expGainBackToken(look.back), look.size);
    }
    const uint64_t now = GetTickCount64();
    const bool world = on && k > 0 && targetWidth > 0 && targetHeight > 0 && inGameWorld();
    if (world) {
        s.k = float(k), s.targetW = targetWidth, s.targetH = targetHeight;
        s.eye = camera::projectionFor(int(std::lround(double(targetWidth) / k)),
                                      int(std::lround(double(targetHeight) / k)));
        if (look.look != ExpGainLook::Words)
            s.digits.step(expdigits::unitOf(targetHeight, look.size),
                          look.back == ExpGainBack::Stars || look.back == ExpGainBack::Star);
    }
    s.tracker.step(now, [&](long long base, long long job) { return roomNow(s, base, job); });
    if (world) {
        const std::vector<expgain::Floater>& all = s.tracker.floaters();
        s.camera = !all.empty() && readGameCamera(s.view);
        if (!all.empty() && all.back().ms > s.toldAt && s.gainsTold < 30) {
            ++s.gainsTold;
            s.toldAt = all.back().ms;
            LOG_INFO("experience gains: %s over the monster (%zu in sight, this one of %d)",
                     expgain::text(all.back().base, all.back().job, ',').c_str(), all.size(), all.back().kills);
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
