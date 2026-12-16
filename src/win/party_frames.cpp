#include "win/party_frames.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "core/party_frames.hpp"
#include "core/party_panel.hpp"
#include "core/settings/strings.hpp"
#include "pad/win/game_window.hpp"
#include "win/card_drag.hpp"
#include "win/game_camera.hpp"
#include "win/hud_edit.hpp"
#include "win/log.hpp"
#include "win/party_panel.hpp"
#include "win/real_ddraw.hpp"
#include "win/uaui.hpp"
#include "win/window_input.hpp"

namespace uagfx::win::partyframeswin {
namespace {

namespace pf = uagfx::partyframes;
namespace pp = uagfx::partypanel;

constexpr int kLow = 30;  // per cent: red under it (as the panel's)

// The frame: the panel's row on its own glass - its face, its name with the class and level (or the cast), the HP bar
// with its numbers over it, the cast's line, the buffs under it; its cross takes it back
const char* kDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="pf" data-model="pf">
<div class="glass" data-class-buffs="buffs.size > 0" data-class-low="low" data-class-target="target"
     data-class-chosen="chosen" data-class-dead="dead" data-class-alarm="alarm">
 <div class="face" data-class-away="away"><img data-if="face != ''" data-attr-src="face"/><span class="letter"
   data-if="face == ''">{{letter}}</span></div>
 <span class="name" data-class-bad="bad" data-class-away="faint">{{name}}<span class="after"
   data-class-cast="casting" data-if="after != ''">{{after}}</span></span>
 <span class="x ctl" data-event-click="back()"><span class="cxa"></span><span class="cxb"></span></span>
 <div class="bar"><span class="fill" data-class-bad="low" data-style-width="pct + '%'"></span><span
   data-attr-class="'hp ' + tone">{{value}}</span></div>
 <div class="castline" data-if="cast >= 0"><span class="fill" data-style-width="cast + '%'"></span></div>
 <div class="bufrow" data-if="buffs.size > 0"><span data-for="b : buffs"><span class="buf"
  data-class-glow="b.glow != ''"><img data-attr-src="b.icon"/><span class="time" data-if="b.left >= 0"><span
   class="fill" data-class-end="b.left < 10" data-style-width="b.left + '%'"></span></span><span class="secs"
   data-if="b.secs != ''">{{b.secs}}</span></span></span></div>
</div>
</body></rml>)RML";

struct BuffView {
    Rml::String icon, glow, secs;
    float left = -1;
};
struct View {
    Rml::String name, letter, face, after, value, tone;
    bool low = false, bad = false, faint = false, away = false, dead = false, target = false, chosen = false,
         alarm = false, casting = false;
    float pct = 0, cast = -1;
    std::vector<BuffView> buffs;
};

struct Frame {
    uaui::Doc doc;
    View view;  // its model's (bound once: the frames stay where they are)
    uint32_t account = 0;
    CardDrag drag;  // moved from its slot's place, kept while the game runs
    std::string key;
    bool shown = false, pressed = false, dragged = false;
    float pressX = 0, pressY = 0;
};

struct State {
    bool on = false, shown = false;
    pf::Popped popped;
    std::array<Frame, pf::kMost> frames;  // by the slot
    std::map<const panel::Picture*, std::string> sources;  // the faces' and icons' <img> sources
    uint32_t puts = 0;
    int told = 0;
    bool blocking = false;
    // a press taken by a frame - its release ours, wherever it comes up (the left: that frame, -1 none; the right: it
    // took the frame back); let go when the button is up a while and its release never came (the game left between)
    int leftFrame = -1;
    bool rightTaken = false;
    uint32_t leftUpSince = 0, rightUpSince = 0;
};

State& state() {
    static State s;
    return s;
}

std::string sourceOf(State& s, const panel::Picture* p) {
    if (!p || p->width <= 0) return {};
    return uaui::picture(p, uaui::stamp(p), s.sources[p]);
}

void back(State& s, uint32_t account, const char* how) {
    if (!s.popped.has(account)) return;
    s.popped.toggle(account);
    for (Frame& f : s.frames)
        if (f.account == account) f.doc.show(false), f.shown = false, f.account = 0, f.pressed = false;
    LOG_INFO("party frames: a member's frame taken back by %s (%zu out)", how, s.popped.out.size());
}

View viewOf(State& s, const pp::Member& m, int hp, int most, bool targeting) {
    const settings::Lang lang = language();
    View v;
    const bool here = m.online && m.where.empty();
    v.low = pp::low(m, kLow);
    v.bad = v.low || m.dead;
    v.faint = !here && !v.bad;
    v.away = !here || m.dead;
    v.name = m.name;
    const bool wide = !m.name.empty() && (static_cast<unsigned char>(m.name[0]) & 0xE0) == 0xC0;
    v.letter = m.name.empty() ? "?" : m.name.substr(0, wide ? 2 : 1);
    v.face = sourceOf(s, m.face);
    v.casting = !m.casting.empty() && m.castPart >= 0;
    v.after = v.casting ? m.casting : m.job;
    if (m.dead && m.online) {
        v.value = settings::tr(lang, settings::Text::PartyDead), v.tone = "bad";
    } else if (!m.online) {
        v.value = settings::tr(lang, settings::Text::PartyOffline), v.tone = "muted";
    } else if (!m.where.empty()) {
        v.value = m.where, v.tone = "muted";
    } else {
        v.value = pf::hpText(hp, most);
        if (v.value.empty() && m.percent >= 0) v.value = std::to_string(m.percent) + " %";
        v.tone = v.low ? "bad" : "";
    }
    v.target = targeting && here;
    v.chosen = m.chosen;
    v.dead = m.dead;
    v.alarm = m.alarm > 0 && !m.dead && !m.chosen;
    v.pct = here && !m.dead ? float(std::clamp(m.percent, 0, 100)) : 0;
    v.cast = m.castPart >= 0 && here ? std::clamp(m.castPart, 0.0f, 1.0f) * 100 : -1;
    for (const pp::Buff& b : m.buffs) {
        BuffView bv;
        bv.icon = sourceOf(s, b.icon);
        bv.left = b.left >= 0 ? std::clamp(b.left, 0.0f, 1.0f) * 100 : -1;
        if (b.seconds >= 0) bv.secs = std::to_string(b.seconds);
        if (b.glow > 0.5f) bv.glow = "1";  // the panel's pulse as an edge on and off (no new words every frame)
        v.buffs.push_back(bv);
    }
    return v;
}

std::string keyOf(const View& v) {
    std::string k = v.name + '|' + v.face + '|' + v.after + '|' + v.value + '|' + v.tone + '|';
    k += std::string(v.low ? "l" : "") + (v.bad ? "b" : "") + (v.faint ? "f" : "") + (v.away ? "a" : "") +
         (v.dead ? "d" : "") + (v.target ? "t" : "") + (v.chosen ? "c" : "") + (v.alarm ? "!" : "") +
         (v.casting ? "s" : "") + std::to_string(int(v.pct)) + ',' + std::to_string(int(v.cast)) + ';';
    for (const BuffView& b : v.buffs) k += b.icon + ':' + std::to_string(int(b.left / 5)) + ':' + b.glow + b.secs + ',';
    return k;
}

bool make(State& s, int slot) {
    Frame& f = s.frames[size_t(slot)];
    if (f.doc.made()) return true;
    f.doc.passive = true;  // its mouse here: a press picks, a press moved drags (not uaUI's own)
    return f.doc.make("partyframe", kDoc, [&f, slot](Rml::DataModelConstructor& m) {
        if (auto b = m.RegisterStruct<BuffView>()) {
            b.RegisterMember("icon", &BuffView::icon);
            b.RegisterMember("glow", &BuffView::glow);
            b.RegisterMember("left", &BuffView::left);
            b.RegisterMember("secs", &BuffView::secs);
        }
        m.RegisterArray<std::vector<BuffView>>();
        View& v = f.view;
        m.Bind("name", &v.name), m.Bind("letter", &v.letter), m.Bind("face", &v.face), m.Bind("after", &v.after);
        m.Bind("value", &v.value), m.Bind("tone", &v.tone), m.Bind("low", &v.low), m.Bind("bad", &v.bad);
        m.Bind("faint", &v.faint), m.Bind("away", &v.away), m.Bind("dead", &v.dead), m.Bind("target", &v.target);
        m.Bind("chosen", &v.chosen), m.Bind("alarm", &v.alarm), m.Bind("casting", &v.casting);
        m.Bind("pct", &v.pct), m.Bind("cast", &v.cast), m.Bind("buffs", &v.buffs);
        m.BindEventCallback("back", [slot](Rml::DataModelHandle, Rml::Event& e, const Rml::VariantList&) {
            State& st = state();
            back(st, st.frames[size_t(slot)].account, "its cross");
            e.StopPropagation();
        });
    });
}

int buttonKey(bool left) {  // the physical button of the logical one (swapped for the left-handed)
    const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
    return left != swapped ? VK_LBUTTON : VK_RBUTTON;
}

// a press taken here whose release never came: its button up for 300 ms - not ours any more
bool lost(bool taken, int key, uint32_t& upSince) {
    if (!taken || GetAsyncKeyState(key) < 0) {
        upSince = 0;
        return false;
    }
    const uint32_t now = GetTickCount();
    if (!upSince) upSince = now | 1;
    return now - upSince > 300;
}

void letGoLeft(State& s) {
    if (s.leftFrame >= 0) {
        Frame& f = s.frames[size_t(s.leftFrame)];
        f.pressed = f.dragged = false;
        f.drag.end();
    }
    s.leftFrame = -1;
    s.leftUpSince = 0;
}

void hideAll(State& s) {
    for (Frame& f : s.frames) {
        if (f.shown) f.doc.show(false);
        f.shown = false;
        f.pressed = false;
    }
    if (s.blocking) uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::PartyFrames, nullptr, nullptr, false);
    s.blocking = false;
    s.shown = false;
}

}  // namespace

bool on() { return state().on; }

bool any() {
    const State& s = state();
    return s.on && !s.popped.out.empty();
}

void toggle(uint32_t account) {
    State& s = state();
    if (!s.on) return;
    const bool was = s.popped.has(account);
    if (was) {
        back(s, account, "a right click on its row");
        return;
    }
    if (!s.popped.toggle(account)) {
        LOG_INFO("party frames: %d out already - no more", pf::kMost);
        return;
    }
    ++s.puts;
    LOG_INFO("party frames: a member's frame put out (%zu out; [interface] party_frames)", s.popped.out.size());
}

uint32_t puts() { return state().puts; }

void frame(HWND game, bool on, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (lost(s.leftFrame >= 0, buttonKey(true), s.leftUpSince)) letGoLeft(s);
    if (lost(s.rightTaken, buttonKey(false), s.rightUpSince)) s.rightTaken = false;
    if (on != s.on) {
        s.on = on;
        if (!on) s.popped.out.clear();
        LOG_INFO("party frames: [interface] party_frames = %d", on ? 1 : 0);
    }
    {  // the members gone from the party (its list, kept over the maps' loads) take their frames with them
        std::vector<uint32_t> still;
        for (const pf::Out& o : s.popped.out)
            if (partywin::inParty(o.account)) still.push_back(o.account);
        if (s.popped.keepOnly(still)) LOG_INFO("party frames: a member left the party - its frame with it");
    }
    if (!on || s.popped.out.empty() || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0 || !inGameWorld() ||
        !uaui::ready()) {
        hideAll(s);
        return;
    }
    const float zoom = hudedit::sizeOf(hudlayout::Part::Party);  // the panel's size in «Розміщення інтерфейсу»
    const float d = uaui::dp() * zoom;
    const int slotW = int(std::lround(198 * d)), slotH = int(std::lround(66 * d)), gap = int(std::lround(6 * d));
    const int right = int(targetWidth * 0.40f), top = int(targetHeight * 0.30f), bottom = int(targetHeight * 0.85f);
    const bool targeting = partywin::targeting();
    const double scale = uaui::targetScale();
    std::array<bool, pf::kMost> used{};
    for (const pf::Out& o : s.popped.out) {
        if (o.slot < 0 || o.slot >= pf::kMost) continue;
        Frame& f = s.frames[size_t(o.slot)];
        used[size_t(o.slot)] = true;
        if (f.account != o.account) {  // a new one in this slot: from the slot's own place
            f.account = o.account;
            f.drag = CardDrag{};
            f.key.clear();
            f.pressed = f.dragged = false;
        }
        pp::Member m;
        int hp = -1, most = 0;
        if (!partywin::memberOf(o.account, m, hp, most) || !make(s, o.slot)) {
            if (f.shown) f.doc.show(false);
            f.shown = false;
            continue;
        }
        View v = viewOf(s, m, hp, most, targeting);
        const std::string key = keyOf(v);
        if (key != f.key) {
            f.key = key;
            f.view = std::move(v);
            f.doc.dirtyAll();
        }
        f.doc.zoom(zoom);
        // a press held and moved past a few pixels: its drag from where it was pressed (CardDrag ends it when the
        // button is up; the release, its own message, tells a click from a drag)
        if (f.pressed && !f.dragged) {
            int cx = 0, cy = 0;
            if (readGameCursor(cx, cy) && std::hypot(float(cx * scale) - f.pressX, float(cy * scale) - f.pressY) >
                                              5 * d) {
                f.dragged = true;
                f.drag.begin(f.pressX, f.pressY);
            }
        }
        const pf::Place base = pf::placeOf(o.slot, right, top, slotW, slotH, gap, bottom);
        int x = base.x, y = base.y, bx = 0, by = 0, bw = slotW, bh = slotH;
        if (!f.doc.box(bx, by, bw, bh)) bw = slotW, bh = slotH;
        f.drag.apply(x, y, bw, bh, targetWidth, targetHeight, scale, 48 * d);
        f.doc.place(x, y);
        f.doc.show(true);
        f.shown = true;
    }
    for (int i = 0; i < pf::kMost; ++i)
        if (!used[size_t(i)] && s.frames[size_t(i)].shown) {
            s.frames[size_t(i)].doc.show(false);
            s.frames[size_t(i)].shown = false;
            s.frames[size_t(i)].account = 0;
        }
    s.shown = true;
    // the frame under the game's cursor a window for the game (win/world_mouse): no world's hover or wheel under it
    RECT client{};
    bool blocked = false;
    for (Frame& f : s.frames) {
        int x = 0, y = 0, w = 0, h = 0;
        if (!f.shown || !f.doc.hoverIn() || !f.doc.box(x, y, w, h) || !GetClientRect(game, &client)) continue;
        const RECT r = clientBox(client, targetWidth, targetHeight, float(x), float(y), float(w), float(h));
        uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::PartyFrames, game, &r, false);
        blocked = true;
        break;
    }
    if (!blocked && s.blocking)
        uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::PartyFrames, nullptr, nullptr, false);
    s.blocking = blocked;
    if (s.told < 3 && !s.popped.out.empty()) {
        ++s.told;
        LOG_INFO("party frames: %zu shown, the first at %d, %d", s.popped.out.size(),
                 pf::placeOf(s.popped.out[0].slot, right, top, slotW, slotH, gap, bottom).x,
                 pf::placeOf(s.popped.out[0].slot, right, top, slotW, slotH, gap, bottom).y);
    }
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    // a release is ours only when its press was: another's (a walk held in the world, the camera turned by the right
    // button) comes up over a frame and goes on to the game
    if (m == WM_RBUTTONUP) {
        if (!s.rightTaken) return false;
        s.rightTaken = false;
        result = 0;
        return true;
    }
    if (m == WM_LBUTTONUP) {
        if (s.leftFrame < 0) return false;
        Frame& f = s.frames[size_t(s.leftFrame)];
        const bool ground = f.pressed, dragged = f.dragged;
        letGoLeft(s);
        bool control = false;
        f.doc.pointer(game, m, wp, lp, control);  // RmlUi's own release (its cross's click)
        if (ground && !dragged && !control && f.account) {  // not moved: as a press on its row
            partywin::pick(f.account);
            if (s.told < 30) ++s.told, LOG_INFO("party frames: a member's frame pressed - as its row");
        }
        result = 0;
        return true;
    }
    if (!s.shown) return false;
    for (int i = 0; i < pf::kMost; ++i) {
        Frame& f = s.frames[size_t(i)];
        if (!f.shown) continue;
        bool control = false;
        if (!f.doc.pointer(game, m, wp, lp, control)) continue;
        result = 0;  // the wheel too: not the camera's under a frame
        if (m == WM_RBUTTONDOWN) {
            s.rightTaken = true;
            s.rightUpSince = 0;
            back(s, f.account, "a right click on it");
        } else if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) {
            letGoLeft(s);
            s.leftFrame = i;
            int tw = 0, th = 0;
            uaui::targetSize(tw, th);
            float tx = 0, ty = 0;
            if (!control && pointerInTarget(game, m, lp, uaui::targetScale(), tw, th, tx, ty, nullptr)) {
                f.pressed = true;  // its ground: a click or a drag, told at the release
                f.dragged = false;
                f.pressX = tx, f.pressY = ty;
            }
        }
        return true;
    }
    return false;
}

}  // namespace uagfx::win::partyframeswin
