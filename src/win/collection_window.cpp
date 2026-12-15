#include "win/collection_window.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/collection_book.hpp"
#include "core/hunt_stats.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "pad/win/game_window.hpp"
#include "win/chat_window.hpp"
#include "win/collection_watch.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/uaui.hpp"
#include "win/window_input.hpp"
#include "win/words.hpp"

namespace uagfx::win::collectionwin {
namespace {

namespace col = uagfx::collection;
using uapad::gamewindow::Blocker;
constexpr uint64_t kReadMs = 2000;  // the pages read anew while it is open
constexpr int kWheelRows = 3;

struct State {
    bool open = false, shown = false;
    int tab = 0, top = 0;
    float k = 0;
    int targetW = 0, targetH = 0;
    col::Layout L;
    col::Hit hover;
    col::Shown pages[3];
    uint64_t readAt = 0;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// The card: its title and ✕, the tabs, the rows (a dot - held or not -, a name, a count), the lines shown and ▲ ▼
const char* kDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="hpn colbook" data-model="collection" data-style-width="w + 'px'" data-style-height="h + 'px'"
  data-style-border-radius="10 * s + 'px'" data-style-border-width="s + 'px'" data-style-background-color="ground">
<span class="title" data-style-left="10 * s + 'px'" data-style-top="10 * s + 'px'" data-style-width="w - 46 * s + 'px'"
  data-style-height="20 * s + 'px'" data-style-line-height="20 * s + 'px'" data-style-font-size="13 * s + 'px'"
  >{{title}}</span>
<span data-attr-class="closeHot ? 'ownx hot' : 'ownx'" data-style-left="w - 32 * s + 'px'"
  data-style-top="10 * s + 'px'" data-style-width="22 * s + 'px'" data-style-height="20 * s + 'px'"
  data-style-line-height="20 * s + 'px'" data-style-border-radius="6 * s + 'px'"
  data-style-font-size="12 * s + 'px'"><span class="cxa"></span><span class="cxb"></span></span>
<span data-for="t, i : tabs" data-attr-class="t.cls" data-style-left="t.x * s + 'px'" data-style-top="36 * s + 'px'"
  data-style-width="t.w * s + 'px'" data-style-height="22 * s + 'px'" data-style-line-height="22 * s + 'px'"
  data-style-border-radius="6 * s + 'px'" data-style-font-size="12 * s + 'px'">{{t.text}}</span>
<div data-for="r, i : rows" data-attr-class="r.cls" data-style-left="10 * s + 'px'"
  data-style-top="(64 + 19 * i) * s + 'px'" data-style-width="w - 20 * s + 'px'" data-style-height="19 * s + 'px'"
  data-style-line-height="19 * s + 'px'" data-style-font-size="12 * s + 'px'"><span class="cdot" data-if="r.dot"
  data-style-top="6.5 * s + 'px'" data-style-width="6 * s + 'px'" data-style-height="6 * s + 'px'"
  data-style-border-radius="3 * s + 'px'"></span><span class="cname" data-style-left="r.dot ? 14 * s + 'px' : '0px'"
  data-style-width="w - 110 * s + 'px'">{{r.name}}</span><span class="ccount" data-style-left="w - 100 * s + 'px'"
  data-style-width="80 * s + 'px'">{{r.count}}</span></div>
<span class="cfoot" data-style-left="10 * s + 'px'" data-style-top="foot * s + 'px'"
  data-style-width="w - 80 * s + 'px'" data-style-height="20 * s + 'px'" data-style-line-height="20 * s + 'px'"
  data-style-font-size="11.5 * s + 'px'"
  >{{lines}}</span>
<span data-attr-class="upCls" data-style-left="w - 58 * s + 'px'" data-style-top="foot * s + 'px'"
  data-style-width="22 * s + 'px'" data-style-height="20 * s + 'px'" data-style-border-radius="6 * s + 'px'"
  ><span class="cva"></span><span class="cvb"></span></span>
<span data-attr-class="downCls" data-style-left="w - 32 * s + 'px'" data-style-top="foot * s + 'px'"
  data-style-width="22 * s + 'px'" data-style-height="20 * s + 'px'" data-style-border-radius="6 * s + 'px'"
  ><span class="cva"></span><span class="cvb"></span></span>
</body></rml>)RML";

struct TabView {
    Rml::String text, cls;
    float x = 0, w = 0;
};
struct RowView {
    Rml::String name, count, cls;
    bool dot = false;
};

struct Ui {
    uaui::Doc doc;
    float w = 0, h = 0, s = 1, foot = 0;
    bool closeHot = false;
    Rml::String title, ground = "#00000000", lines, upCls, downCls;
    std::vector<TabView> tabs;
    std::vector<RowView> rows;
    std::string key;
};

Ui& ui() {
    static Ui u;
    return u;
}

void hide(State& s) {
    if (s.shown) uapad::gamewindow::setBlocked(Blocker::Collection, nullptr, nullptr, false);
    s.shown = false;
    ui().doc.show(false);
}

void read(State& s) {
    const auto ix = reference::index();
    const std::string account = collectionwatch::account(), character = collectionwatch::character();
    for (col::Shown& p : s.pages) p = col::Shown{};
    if (!ix) return;
    s.pages[0] = col::cards(*ix, collectionwatch::book(), account);
    s.pages[1] = col::pets(*ix, collectionwatch::book(), account);
    s.pages[2] = col::kills(*ix, collectionwatch::kills(), character);
}

void pick(State& s, int tab, const char* why) {
    if (tab == s.tab) return;
    s.tab = std::clamp(tab, 0, 2);
    s.top = 0;
    if (s.told++ < 20) LOG_INFO("collection: the tab %d (%s)", s.tab, why);
}

void scroll(State& s, int steps) {
    s.top = col::scrolled(s.top, steps, int(s.pages[s.tab].lines.size()));
}

}  // namespace

bool isOpen() { return state().open; }

void toggle(const char* why) {
    State& s = state();
    s.open = !s.open;
    s.readAt = 0;
    LOG_INFO("collection: «Колекція» %s (%s)", s.open ? "opened" : "closed", why);
}

void frame(HWND game, bool on, double k, int targetWidth, int targetHeight) {
    collectionwatch::tick();
    State& s = state();
    if (!on) s.open = false;
    if (!s.open || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0 || !uaui::ready()) return hide(s);
    const uint64_t now = GetTickCount64();
    if (!s.readAt || now - s.readAt >= kReadMs) {
        s.readAt = now;
        read(s);
        scroll(s, 0);
    }
    s.k = float(k);
    s.targetW = targetWidth, s.targetH = targetHeight;
    s.L = col::layout(targetWidth, targetHeight, uistyle::partScale(k));
    s.hover = col::Hit{};
    int cx = 0, cy = 0;
    if (readHoverCursor(cx, cy))
        s.hover = col::hitTest(s.L, float(cx) * float(k) - float(s.L.x), float(cy) * float(k) - float(s.L.y));
    Ui& u = ui();
    if (!u.doc.made()) {
        u.doc.passive = true;
        if (!u.doc.make("collection", kDoc, [&](Rml::DataModelConstructor& m) {
                if (auto t = m.RegisterStruct<TabView>()) {
                    t.RegisterMember("text", &TabView::text);
                    t.RegisterMember("cls", &TabView::cls);
                    t.RegisterMember("x", &TabView::x);
                    t.RegisterMember("w", &TabView::w);
                }
                if (auto r = m.RegisterStruct<RowView>()) {
                    r.RegisterMember("name", &RowView::name);
                    r.RegisterMember("count", &RowView::count);
                    r.RegisterMember("cls", &RowView::cls);
                    r.RegisterMember("dot", &RowView::dot);
                }
                m.RegisterArray<std::vector<TabView>>();
                m.RegisterArray<std::vector<RowView>>();
                m.Bind("w", &u.w);
                m.Bind("h", &u.h);
                m.Bind("s", &u.s);
                m.Bind("foot", &u.foot);
                m.Bind("closeHot", &u.closeHot);
                m.Bind("title", &u.title);
                m.Bind("ground", &u.ground);
                m.Bind("lines", &u.lines);
                m.Bind("upCls", &u.upCls);
                m.Bind("downCls", &u.downCls);
                m.Bind("tabs", &u.tabs);
                m.Bind("rows", &u.rows);
            }))
            return hide(s);
    }
    using settings::Text;
    const col::Shown& page = s.pages[s.tab];
    const int n = int(page.lines.size());
    std::vector<TabView> tabs(3);
    tabs[0].text = settings::fmt(say(Text::CollectionCards),
                                 {std::to_string(s.pages[0].have), std::to_string(s.pages[0].of)});
    tabs[1].text = settings::fmt(say(Text::CollectionPets),
                                 {std::to_string(s.pages[1].have), std::to_string(s.pages[1].of)});
    tabs[2].text = settings::fmt(say(Text::CollectionKills), {hunt::grouped(s.pages[2].of)});
    for (int i = 0; i < 3; ++i) {
        const bool hot = s.hover.part == col::Part::Tab && s.hover.index == i;
        tabs[i].cls = i == s.tab ? "ctab on" : hot ? "ctab hot" : "ctab";
        tabs[i].x = s.L.tabs[i].x / s.L.s;
        tabs[i].w = s.L.tabs[i].w / s.L.s;
    }
    std::vector<RowView> rows;
    if (n == 0) rows.push_back(RowView{say(Text::CollectionNone), "", "crow", false});
    for (int i = s.top; i < std::min(n, s.top + col::kRows); ++i) {
        const col::Line& l = page.lines[size_t(i)];
        RowView r;
        r.name = l.name;
        r.dot = s.tab != 2;
        r.count = s.tab == 2 ? hunt::grouped(l.count) : "";
        r.cls = l.have ? "crow have" : "crow";
        rows.push_back(r);
    }
    const std::string lines =
        n > 0 ? settings::fmt(say(Text::CollectionLines),
                              {std::to_string(s.top + 1), std::to_string(std::min(n, s.top + col::kRows)),
                               hunt::grouped(n)})
              : std::string();
    const bool canUp = s.top > 0, canDown = s.top + col::kRows < n;
    const std::string up = std::string("carrow up") + (!canUp ? " off" : s.hover.part == col::Part::Up ? " hot" : "");
    const std::string down =
        std::string("carrow down") + (!canDown ? " off" : s.hover.part == col::Part::Down ? " hot" : "");
    std::string key = std::to_string(s.L.w) + 'x' + std::to_string(s.L.h) +
                      (s.hover.part == col::Part::Close ? "c" : "") + up + down + lines + '#' +
                      std::to_string(uistyle::generation());
    for (const TabView& t : tabs) key += '|' + std::string(t.text) + t.cls;
    for (const RowView& r : rows) key += '|' + std::string(r.name) + r.count + r.cls;
    if (key != u.key) {
        u.key = key;
        u.w = float(s.L.w), u.h = float(s.L.h), u.s = s.L.s;
        u.foot = s.L.up.y / s.L.s;
        u.closeHot = s.hover.part == col::Part::Close;
        char g[16];
        std::snprintf(g, sizeof g, "#%06x%02x", unsigned(uaui::themed(0x10141C, uitheme::Group::Hud)),
                      int(std::lround(uistyle::panel() * 255)) & 0xFF);
        u.ground = g;
        u.title = say(Text::CharOwnCollection);
        u.lines = lines;
        u.upCls = up, u.downCls = down;
        u.tabs = std::move(tabs);
        u.rows = std::move(rows);
        u.doc.dirtyAll();
    }
    u.doc.place(s.L.x, s.L.y);
    u.doc.show(true);
    s.shown = true;
    RECT client{};
    if (!GetClientRect(game, &client)) return;
    const RECT r = clientBox(client, targetWidth, targetHeight, float(s.L.x), float(s.L.y), float(s.L.w),
                             float(s.L.h));
    uapad::gamewindow::setBlocked(Blocker::Collection, game, &r, false);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    if (!s.shown) return false;
    const bool button = mouseButton(m);
    if (!button && m != WM_MOUSEWHEEL) return false;
    float tx = 0, ty = 0;
    if (!pointerInTarget(game, m, lp, s.k, s.targetW, s.targetH, tx, ty, nullptr)) return false;
    const col::Hit h = col::hitTest(s.L, tx - float(s.L.x), ty - float(s.L.y));
    const float lx = tx - float(s.L.x), ly = ty - float(s.L.y);
    if (lx < 0 || ly < 0 || lx >= float(s.L.w) || ly >= float(s.L.h)) return false;
    result = 0;
    if (m == WM_MOUSEWHEEL) {
        const int notches = GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
        scroll(s, -notches * kWheelRows);
        return true;
    }
    if (m != WM_LBUTTONDOWN) return true;
    if (h.part == col::Part::Close) {
        s.open = false;
        LOG_INFO("collection: closed by its ✕");
    } else if (h.part == col::Part::Tab) {
        pick(s, h.index, "a click");
    } else if (h.part == col::Part::Up) {
        scroll(s, -col::kRows);
    } else if (h.part == col::Part::Down) {
        scroll(s, col::kRows);
    }
    return true;
}

bool key(UINT m, WPARAM wp, LPARAM) {
    State& s = state();
    if (!s.open || m != WM_KEYDOWN || wp != VK_ESCAPE) return false;
    if (chatwin::escForLine()) return false;  // 3.0.26-beta.34: this Esc lets the chat's line go - closed by the next
    s.open = false;
    LOG_INFO("collection: closed by Esc");
    return true;
}

std::vector<padpanels::Button> padButtons() {
    State& s = state();
    if (!s.shown) return {};
    const auto at = [&](const panel::Box& b) {
        return panel::Box{float(s.L.x) + b.x, float(s.L.y) + b.y, b.w, b.h};
    };
    std::vector<padpanels::Button> out;
    for (int i = 0; i < 3; ++i) out.push_back({at(s.L.tabs[i]), [i] { pick(state(), i, "the pad"); }});
    out.push_back({at(s.L.up), [] { scroll(state(), -col::kRows); }});
    out.push_back({at(s.L.down), [] { scroll(state(), col::kRows); }});
    out.push_back({at(s.L.close), [] { state().open = false; }});
    return out;
}

}  // namespace uagfx::win::collectionwin
