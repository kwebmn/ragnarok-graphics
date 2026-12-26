#include "win/whisper_window.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/card_place.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "core/window_stack.hpp"
#include "pad/win/game_window.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_edit.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/real_ddraw.hpp"
#include "win/talk_rows.hpp"
#include "win/uaui.hpp"
#include "win/ui_live.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_input.hpp"
#include "win/window_shadow.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"
// after win/uaui.hpp (its RmlUi)
#include "uikit/talk_log.hpp"

namespace uagfx::win::whisperwin {
namespace {

using uapad::gamewindow::Blocker;

// uaRO.exe's: the windows' list (a ring of {next, prev, window} at the manager's + 0x38), a whisper window's class,
// SendMsg, place, width, partner, edit and list box; the manager's keys and SetFocus
constexpr uint32_t kWindowMgr = 0x727ED8, kWindowsList = kWindowMgr + 0x38, kWhisperClass = 0x699BC8;
constexpr uint32_t kWhisperSend = 0x4869E0, kSendMsgSlot = 0x94, kRect = 0x14, kWidth = 0x1C, kPartner = 0x64;
constexpr uint32_t kEdit = 0x84, kLinesBox = 0x88, kFocus = kWindowMgr + 0x6C, kSetFocus = 0x4CE510;
constexpr int kButtonMsg = 6, kSend = 0x76, kClose = 0x87, kAway = -4000, kMostWindows = 512;
constexpr uint32_t kCard = 0x10141C, kText = 0xEEF2F8;
using SetFocusFn = void(__attribute__((thiscall)) *)(uint32_t manager, uint32_t control);

// 3.0.27-beta.85 (F204, F205): the card a live window as the others are - before, a sheet by core/whisper_card with the
// last eight rows of the talk, in the colours of the game's white window. wh_act: 0 its field, 1 «Надіслати», 2 its
// close
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw whw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="wh_act(2)"><span class="cxa"></span><span class="cxb"></span></span>
<div class="talk"><ua-log id="talk" class="lines"><div class="line" data-for="l : talk"
  data-style-color="l.colour">{{l.text}}</div></ua-log>
<div class="newer ctl" data-if="talk_newer != ''" data-event-click="talk_end()">{{talk_newer}}</div></div>
<div class="say"><ua-field class="field ctl" data-class-typing="focus" data-attr-caret="caret_at"
  data-attr-anchor="caret_from" data-event-click="wh_act(0)">{{input}}<span class="caret" data-if="focus"
  data-class-off="!caret"></span></ua-field><div class="btn main ctl" data-event-click="wh_act(1)">{{send}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";
enum Act { kTypeHere, kSendIt, kShutIt };

struct One {
    uint32_t window = 0;
    int slot = 0;  // its place in the cascade, kept while it lives
    int oldX = 0;
    bool moved = false;
};

// A place in the cascade: its document, a window of the game's shown by it after another (never let go - a uaUI
// document lives as long as the game)
struct Pane {
    uilive::Window live;
    uikit::TalkView talk;
    talk::Reader reader;
    uint32_t window = 0;
    Rml::String title, input, send, ground = "#10141cf0";
    bool focus = false;
    gamefield::Caret caret;
    WindowShadow shadow;
};

struct State {
    bool on = false;
    unsigned codePage = 0;
    float k = 0, scale = 1;
    int targetW = 0, targetH = 0;
    std::vector<One> cards;  // the oldest first; the last drawn on top
    std::map<int, std::unique_ptr<Pane>> panes;  // by the place in the cascade
    uint32_t front = 0;                          // the window whose card was brought to the front last
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

std::string text(const State& s, uint32_t at) {
    char buf[128] = {};
    if (!at || !readGame(at, buf, sizeof buf - 1)) return "";
    buf[sizeof buf - 1] = 0;
    return utf8Of(widened(buf, s.codePage));
}

// The game's whisper windows in its list now
std::vector<uint32_t> gameWhispers() {
    std::vector<uint32_t> out;
    const uint32_t head = read32(kWindowsList);
    size_t seen = 0;
    for (uint32_t node = head ? read32(head) : 0; node && node != head && seen < size_t(kMostWindows);
         node = read32(node)) {
        ++seen;
        const uint32_t w = read32(node + 8);
        if (w && read32(w) == kWhisperClass && read32(kWhisperClass + kSendMsgSlot) == kWhisperSend) out.push_back(w);
    }
    return out;
}

void hold(One& o, bool on) {
    const int32_t x = int32_t(read32(o.window + kRect));
    if (on && x != kAway) {
        o.oldX = x;
        write32(o.window + kRect, uint32_t(kAway));
        o.moved = true;
    } else if (!on && (o.moved || x == kAway)) {
        write32(o.window + kRect, uint32_t(o.moved && o.oldX != kAway ? o.oldX : 40));
        o.moved = false;
    }
}

// The cards follow the game's windows: gone ones out, new ones on top (each in the first free place of the cascade);
// the game's out of sight while the cards are on
void sync(State& s, bool on, bool world) {
    const std::vector<uint32_t> windows = world ? gameWhispers() : std::vector<uint32_t>{};
    std::vector<One> kept;
    for (One& o : s.cards)
        if (std::find(windows.begin(), windows.end(), o.window) != windows.end()) kept.push_back(o);
    for (const uint32_t w : windows)
        if (std::none_of(kept.begin(), kept.end(), [&](const One& o) { return o.window == w; })) {
            One o;
            o.window = w;
            while (std::any_of(kept.begin(), kept.end(), [&](const One& k) { return k.slot == o.slot; })) ++o.slot;
            kept.push_back(o);
            LOG_INFO("whispers: a whisper window (%zu now) - %s", windows.size(),
                     on ? "the new card shows it" : "the game's own");
        }
    s.cards = std::move(kept);
    for (One& o : s.cards) hold(o, on && world);
}

Pane* paneOf(State& s, const One& o) {
    const auto at = s.panes.find(o.slot);
    return at == s.panes.end() ? nullptr : at->second.get();
}

void act(int slot, int what) {
    State& s = state();
    const auto o = std::find_if(s.cards.begin(), s.cards.end(), [&](const One& c) { return c.slot == slot; });
    if (o == s.cards.end()) return;
    const uint32_t window = o->window;
    const std::vector<uint32_t> open = gameWhispers();  // closed by the last press, no frame since: nothing there
    if (std::find(open.begin(), open.end(), window) == open.end()) return;
    const auto button = [&](int id) {
        reinterpret_cast<SendMsgFn>(uintptr_t(kWhisperSend))(window, 0, kButtonMsg, id, 0, 0);
    };
    switch (what) {
        case kTypeHere:
            if (const uint32_t edit = read32(window + kEdit))
                reinterpret_cast<SetFocusFn>(uintptr_t(kSetFocus))(kWindowMgr, edit);
            break;
        case kSendIt:
            if (s.told++ < 30) LOG_INFO("whispers: sent (the window's 0x76)");
            button(kSend);
            break;
        case kShutIt:
            if (s.told++ < 30) LOG_INFO("whispers: a window closed (0x87)");
            button(kClose);
            break;
        default: break;
    }
}

// The cards' boxes as the game's mouse sees them (the topmost one's: the part takes the world's clicks under it)
void block(State& s, HWND game) {
    RECT client{};
    int x0 = 1 << 30, y0 = 1 << 30, x1 = 0, y1 = 0;
    for (const One& o : s.cards) {
        int x = 0, y = 0, w = 0, h = 0;
        const Pane* p = paneOf(s, o);
        if (!p || !p->live.box(x, y, w, h)) continue;
        x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x + w), y1 = std::max(y1, y + h);
    }
    if (x1 <= x0 || s.targetW <= 0 || s.targetH <= 0 || !GetClientRect(game, &client)) {
        uapad::gamewindow::setBlocked(Blocker::Whispers, nullptr, nullptr, false);
        return;
    }
    const RECT r = clientBox(client, s.targetW, s.targetH, float(x0), float(y0), float(x1 - x0), float(y1 - y0));
    uapad::gamewindow::setBlocked(Blocker::Whispers, game, &r, false);
}

void bindTo(Pane& p, int slot, Rml::DataModelConstructor& m) {
    p.talk.bind(m);
    m.Bind("title", &p.title);
    m.Bind("input", &p.input);
    m.Bind("send", &p.send);
    m.Bind("focus", &p.focus);
    m.Bind("ground", &p.ground);
    gameedit::bind(m, p.caret);
    m.BindEventCallback("wh_act", [slot](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
        if (!a.empty()) act(slot, a[0].Get<int>());
    });
}

// The game's window in the card of its place; the top one walked by the pad (A clicks)
void show(State& s, const One& o, bool top) {
    auto& pane = s.panes[o.slot];
    if (!pane) pane = std::make_unique<Pane>();
    Pane& p = *pane;
    p.live.make("whisper", kLive, [&](Rml::DataModelConstructor& m) { bindTo(p, o.slot, m); });
    if (!p.live.made()) return;
    uaui::Doc& d = p.live.doc;
    if (p.window != o.window) {  // another partner's
        p.window = o.window;
        p.live.drag = CardDrag{};
        p.reader = talk::Reader{};
        uikit::talkToEnd(*d.doc());
    }
    const std::string name = text(s, read32(o.window + kPartner));
    const std::string me = utf8Of(widened(readOwnName(), s.codePage));
    const std::vector<talk::Line>& said =
        readTalk(p.reader, read32(o.window + kLinesBox), int(read32(o.window + kWidth)), s.codePage, {name, me});
    constexpr auto kGroup = uitheme::Group::Chat;
    if (p.talk.frame(*d.doc(), said, uaui::themed(kCard, kGroup), uaui::themed(kText, kGroup), talkNewer))
        d.dirty("talk"), d.dirty("talk_newer");
    const uint32_t edit = read32(o.window + kEdit);
    const gamefield::Field typed = gameedit::read(edit, s.codePage);
    const auto told = [&](Rml::String& was, const std::string& now, const char* variable) {
        if (was != now) was = now, d.dirty(variable);
    };
    told(p.title, settings::fmt(say(settings::Text::WhisperCardWith), {name}), "title");
    told(p.input, typed.text, "input");
    told(p.send, say(settings::Text::WhisperCardSend), "send");
    told(p.ground, uisheet::Sheet::ground(kCard, uistyle::window(), kGroup), "ground");
    const bool focus = edit && read32(kFocus) == edit;
    if (focus != p.focus) p.focus = focus, d.dirty("focus");
    if (p.caret.renew(focus ? &typed : nullptr, GetTickCount64())) gameedit::dirty(d);
    const auto place = [&](int w, int h, int& x, int& y) {
        const cardplace::At at = cardplace::cascade(o.slot, w, h, s.targetW, s.targetH, s.scale);
        x = at.x, y = at.y;
    };
    constexpr int kWin = int(winstack::Win::Whispers);
    p.live.frame(true, place, kWin, top ? ".newer, .field, .btn, .x" : nullptr);
    if (!top) p.live.nav.set(kWin, {}, 0, 0);  // no gold ring left on one that was the top one
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    if (on != s.on) {
        s.on = on;
        LOG_INFO("whispers: [interface] whispers = %d", on ? 1 : 0);
    }
    sync(s, on, inGameWorld());
    if (!on) s.cards.clear();
    const bool shown = !s.cards.empty() && game && k > 0 && targetWidth > 0 && targetHeight > 0;
    for (auto& [slot, pane] : s.panes) {  // the places no card stands in: hidden, their windows gone
        const int at = slot;
        if (shown && std::any_of(s.cards.begin(), s.cards.end(), [&](const One& o) { return o.slot == at; })) continue;
        pane->live.frame(false, 0, 0, -1, nullptr);
        pane->window = 0;
    }
    if (!shown) {
        uapad::gamewindow::setBlocked(Blocker::Whispers, nullptr, nullptr, false);
        return;
    }
    s.k = float(k);
    s.scale = uistyle::partScale(k);
    s.targetW = targetWidth;
    s.targetH = targetHeight;
    for (const One& o : s.cards) show(s, o, &o == &s.cards.back());
    if (s.front != s.cards.back().window) {  // the cards share a z-index: the top one the last of their documents
        s.front = s.cards.back().window;
        if (Pane* p = paneOf(s, s.cards.back())) p->live.doc.front();
    }
    block(s, game);
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    State& s = state();
    if (s.k <= 0) return;
    const int rank = uaui::windowRank();
    const bool marked = uaui::windowMarked();
    for (const One& o : s.cards) {
        uaui::setWindowRank(rank, marked && &o == &s.cards.back());  // the gold edge: the top one's alone
        if (Pane* p = paneOf(s, o)) p->live.draw(p->shadow, record, renderer, s.scale, s.k);
    }
    uaui::setWindowRank(rank, marked);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    bool taken = false;
    for (size_t i = s.cards.size(); i-- > 0;) {  // the top one first
        Pane* p = paneOf(s, s.cards[i]);
        if (!p || !p->live.mouse(game, m, wp, lp)) continue;
        taken = true;
        if (m == WM_LBUTTONUP) continue;  // every card's: the pressed one lets go wherever the button comes up
        // the clicked one on top (its place in the cascade kept)
        if (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN)
            std::rotate(s.cards.begin() + long(i), s.cards.begin() + long(i) + 1, s.cards.end());
        break;
    }
    if (taken) result = 0;
    return taken;
}

bool shown() { return !state().cards.empty(); }

bool close() {
    const State& s = state();
    if (s.cards.empty()) return false;
    act(s.cards.back().slot, kShutIt);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) sync(s, true, true);  // a window made since the frame out of sight before its draw
}

bool box(int& x, int& y, int& w, int& h) {
    State& s = state();
    const Pane* p = s.cards.empty() ? nullptr : paneOf(s, s.cards.back());
    return p && p->live.box(x, y, w, h);
}

}  // namespace uagfx::win::whisperwin
