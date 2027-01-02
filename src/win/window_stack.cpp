#include "win/window_stack.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "core/hash64.hpp"
#include "core/window_sizes.hpp"
#include "pad/win/game_window.hpp"
#include "win/chat_window.hpp"
#include "win/game_camera.hpp"
#include "win/held_button.hpp"
#include "win/log.hpp"
#include "win/map_start.hpp"
#include "win/paths.hpp"
#include "win/reference_window.hpp"
#include "win/uaui.hpp"
#include "win/windows_table.hpp"

namespace uagfx::win::windowstack {
namespace {

using uapad::gamewindow::Blocker;
using windowstable::Corner;
using windowstable::of;
using winstack::Win;

constexpr int kMostTold = 40, kMostChangesTold = 5;

struct State {
    winstack::Stack stack;
    winstack::Docking docking;  // 3.0.11-beta.111: «Речі» and the one beside it
    winstack::MapChange change;  // 3.0.29-beta.85: those the game took with the map and puts up again
    std::optional<Win> told;  // the top the log named last
    std::array<bool, size_t(winstack::kWins)> back{};  // comesBack, this frame's
    int tells = 0, changesTold = 0;
};

// 3.0.18-beta.151: the windows one can size by their corner; 3.0.24-beta.48 (the audit 28.11, the owner's «сделать»:
// «растягиваешь инвентарь то становится большое все, а не увеличиваются количество ячеек»), .52: a grid's corner adds
// whole cells, a list's whole rows (core/window_sizes cellsPulled, rowsPulled), their scale by Ctrl and the wheel
const char* sizeKey(Win w) { return of(w).size; }
bool isGrid(Win w) { return of(w).corner == Corner::Cells; }
bool isList(Win w) { return of(w).corner == Corner::Rows; }
constexpr windowsizes::Cells kGridCells{8, 5};
struct Sizing {
    bool read = false;
    windowsizes::Sizes sizes;
    std::optional<Win> pulling;  // its corner held
    std::optional<Win> wheeled;  // sized by the wheel since the last frame
    float from = 1, w0 = 0, h0 = 0, x0 = 0, y0 = 0;
    windowsizes::Cells fromCells{};                    // 3.0.24-beta.48: a grid window's cells when pressed
    int fromRows = 0;                                  // 3.0.24-beta.52: a list window's rows when pressed
    std::array<float, size_t(winstack::kWins)> step{};  // 3.0.24-beta.48: a cell with its gap, as each window said
    int targetW = 0, targetH = 0;
    double k = 0;
    std::optional<Win> hot;  // the corner under the pointer
    winstack::Box hotBox{};
};

Sizing& sizing() {
    static Sizing z;
    if (!z.read) {
        z.read = true;
        std::string text;
        if (readTextFile(gameDir() + "\\uaro-graphics\\window-sizes.txt", text))
            z.sizes = windowsizes::Sizes::parse(text);
    }
    return z;
}

State& state() {
    static State s;
    return s;
}

const char* nameOf(Win w) { return of(w).name; }
bool shown(Win w) { return of(w).shown(); }
bool boxOf(Win w, winstack::Box& b) { return of(w).box(b.x, b.y, b.w, b.h); }

void tell(State& s, const char* what, Win w) {
    if (s.tells >= kMostTold) return;
    ++s.tells;
    LOG_INFO("windows: %s %s (%zu shown)", nameOf(w), what, s.stack.bottomUp().size());
}

// 3.0.11-beta.111 (question 1: «два окна вплотную друг к другу как одно окно»): what stands beside «Речі» as one window
// with it - «Спорядження», or «Склад» or «Обмін» while one of these is open (core/window_stack Docking)
Win partnerNow() { return shown(Win::Storage) ? Win::Storage : shown(Win::Trade) ? Win::Trade : Win::Equip; }

// Opened as one of the two, the other there: the docking places it, whichever of them came first
bool docks(Win w) {
    const Win partner = partnerNow();
    return (w == Win::Items && shown(partner)) || (w == partner && shown(Win::Items));
}

void dockFrame(State& s, bool opened, int targetW, int targetH) {
    winstack::Docking::Now now;
    now.partner = partnerNow();
    now.opened = opened;
    winstack::Box bag, beside;
    if (boxOf(Win::Items, bag)) now.bag = bag;
    if (boxOf(now.partner, beside)) now.beside = beside;
    now.bagDragged = of(Win::Items).moving(), now.besideDragged = of(now.partner).moving();
    now.besideSized = sizing().pulling == now.partner || sizing().wheeled == now.partner;
    sizing().wheeled.reset();
    now.apart = GetAsyncKeyState(VK_SHIFT) & 0x8000;
    const std::optional<winstack::Side> before = s.docking.side();
    for (const winstack::Docking::Move& m : s.docking.frame(now, targetW, targetH)) of(m.win).moveTo(m.x, m.y, m.keep);
    const std::optional<winstack::Side> side = s.docking.side();
    if (!now.bag || !now.beside || side.has_value() == before.has_value() || s.tells++ >= kMostTold) return;
    if (side)
        LOG_INFO("windows: %s docked %s of «Речі»", nameOf(now.partner),
                 side == winstack::Side::Left ? "left" : "right");
    else
        LOG_INFO("windows: %s and «Речі» apart (dragged with Shift)", nameOf(now.partner));
}

// 3.0.11-beta.109 (question 4 «ок»): a window just opened where another one stands - beside it (8 game pixels apart),
// else 24 down and right of it (core/window_stack place). For this once (3.0.29-beta.53): its own place stays its own
void placeNew(State& s, Win w, int targetW, int targetH, double k) {
    winstack::Box b;
    if (!of(w).moveTo || !boxOf(w, b) || targetW <= 0 || targetH <= 0) return;
    std::vector<winstack::Box> open;
    for (const Win o : s.stack.bottomUp()) {
        winstack::Box ob;
        if (boxOf(o, ob)) open.push_back(ob);
    }
    const int gap = int(std::lround(8 * k)), step = int(std::lround(24 * k));
    const winstack::Box to = winstack::place(b, open, targetW, targetH, gap, step);
    if (to.x == b.x && to.y == b.y) return;
    of(w).moveTo(to.x, to.y, false);
    if (s.tells < kMostTold) {
        ++s.tells;
        LOG_INFO("windows: %s opened where another stands - at %d, %d instead of %d, %d", nameOf(w), to.x, to.y, b.x,
                 b.y);
    }
}

}  // namespace

// 3.0.18-beta.151: the corner of a window one can size - the box's bottom right, 18 of the game's pixels
static bool inCorner(const winstack::Box& b, float x, float y, double k) {
    const float g = float(18 * (k > 0 ? k : 1));
    return x >= b.x + b.w - g && x <= b.x + b.w + 2 && y >= b.y + b.h - g && y <= b.y + b.h + 2;
}

static void gripDoc(const winstack::Box* b, double k) {
    static uaui::Doc doc;
    static float side = 0;
    if (!b || !uaui::ready()) {
        doc.show(false);
        return;
    }
    if (!doc.made()) {
        doc.passive = true;
        doc.top = true;
        if (!doc.make("window size grip", R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="wgr" data-model="wgrip" data-style-width="side + 'px'" data-style-height="side + 'px'"><div class="c"
  data-style-width="side + 'px'" data-style-height="side + 'px'"></div></body></rml>)RML",
                      [&](Rml::DataModelConstructor& m) { m.Bind("side", &side); }))
            return;
    }
    const float g = float(16 * (k > 0 ? k : 1));
    if (std::fabs(g - side) > 0.5f) side = g, doc.dirtyAll();
    doc.place(int(std::lround(b->x + b->w - g - 3)), int(std::lround(b->y + b->h - g - 3)));
    doc.show(true);
}

static void sizingFrame(State& s, int targetWidth, int targetHeight, double k) {
    Sizing& z = sizing();
    z.targetW = targetWidth, z.targetH = targetHeight, z.k = k;
    int cx = 0, cy = 0;
    if (z.pulling) {
        const bool held = buttonHeld();
        const char* key = sizeKey(*z.pulling);
        const bool grid = isGrid(*z.pulling), list = isList(*z.pulling);
        if (!key || !shown(*z.pulling) || !readGameCursor(cx, cy) || !held) {
            if (key) {
                writeFileAtomic(gameDir() + "\\uaro-graphics\\window-sizes.txt", z.sizes.text());
                const windowsizes::Cells c = z.sizes.cells(key, kGridCells);
                if (grid)
                    LOG_INFO("windows: %s sized to %d x %d cells", key, c.columns, c.rows);
                else if (list)
                    LOG_INFO("windows: %s sized to %d rows", key, z.sizes.rows(key, of(*z.pulling).rows));
                else
                    LOG_INFO("windows: %s sized to %.0f %%", key, double(z.sizes.of(key) * 100));
            }
            z.pulling.reset();
        } else {
            const float x = float(cx * k), y = float(cy * k);
            if (grid)  // 3.0.24-beta.48: whole cells, their size kept
                z.sizes.setCells(key, windowsizes::cellsPulled(z.fromCells, z.step[size_t(*z.pulling)], x - z.x0,
                                                               y - z.y0));
            else if (list)  // 3.0.24-beta.52: whole rows, their size kept
                z.sizes.setRows(key, windowsizes::rowsPulled(z.fromRows, z.step[size_t(*z.pulling)], y - z.y0,
                                                              of(*z.pulling).least));
            else
                z.sizes.set(key, windowsizes::pulled(z.from, z.w0, z.h0, z.w0 + (x - z.x0), z.h0 + (y - z.y0)));
        }
    }
    z.hot.reset();
    if (!z.pulling && readHoverCursor(cx, cy)) {
        const float x = float(cx * k), y = float(cy * k);
        for (const Win w : s.stack.topDown()) {
            winstack::Box b{};
            if (!boxOf(w, b) || x < b.x || y < b.y || x > b.x + b.w + 2 || y > b.y + b.h + 2) continue;
            if (sizeKey(w) && inCorner(b, x, y, k)) z.hot = w, z.hotBox = b;
            break;  // the top one under the pointer alone
        }
    } else if (z.pulling) {
        winstack::Box b{};
        if (boxOf(*z.pulling, b)) z.hot = z.pulling, z.hotBox = b;
    }
    gripDoc(z.hot ? &z.hotBox : nullptr, k);
}

static std::vector<winstack::Box> boxesOf(const std::vector<Win>& windows) {
    std::vector<winstack::Box> open;
    for (const Win w : windows) {
        winstack::Box b{};
        if (shown(w) && boxOf(w, b)) open.push_back(b);
    }
    return open;
}

std::vector<winstack::Box> boxes() { return boxesOf(state().stack.topDown()); }

bool covers(int x, int y) { return at(x, y).has_value(); }

std::optional<winstack::Win> at(int x, int y) {
    for (const Win w : state().stack.topDown()) {
        winstack::Box b{};
        if (shown(w) && boxOf(w, b) && winstack::covers({b}, x, y)) return w;
    }
    return std::nullopt;
}

bool hudCursor(int& x, int& y) {  // 3.0.27-beta.67
    return readHoverCursor(x, y) && !covers(int(x * sizing().k), int(y * sizing().k));
}

bool cursorIn(winstack::Win w, int& x, int& y) {
    return readHoverCursor(x, y) &&
           !winstack::covers(boxesOf(state().stack.above(w)), int(x * sizing().k), int(y * sizing().k));
}

json::Value describe() {
    State& s = state();
    const Sizing& z = sizing();
    json::Value out = json::Value::object();
    json::Value list = json::Value::array();
    const auto boxed = [](json::Value& v, const winstack::Box& b) {
        v.set("x", b.x);
        v.set("y", b.y);
        v.set("w", b.w);
        v.set("h", b.h);
    };
    for (const Win w : s.stack.topDown()) {
        json::Value one = json::Value::object();
        one.set("name", std::string(nameOf(w)));
        one.set("shown", shown(w));
        winstack::Box b{};
        if (boxOf(w, b)) boxed(one, b);
        if (sizeKey(w)) one.set("size", double(sizeOf(w)));
        list.push(one);
    }
    out.set("stack", list);
    if (z.hot) {
        json::Value g = json::Value::object();
        g.set("window", std::string(nameOf(*z.hot)));
        boxed(g, z.hotBox);
        out.set("grip", g);
    }
    if (z.pulling) out.set("pulling", std::string(nameOf(*z.pulling)));
    int cx = 0, cy = 0;
    if (readHoverCursor(cx, cy)) {
        json::Value p = json::Value::object();
        p.set("x", int(std::lround(cx * z.k)));
        p.set("y", int(std::lround(cy * z.k)));
        out.set("cursor", p);
    }
    return out;
}

bool pulled(winstack::Win w) { return sizing().pulling == w; }

float sizeOf(winstack::Win w) {
    const char* key = sizeKey(w);
    return key ? sizing().sizes.of(key) : 1.0f;
}

windowsizes::Cells cellsOf(winstack::Win w) {  // 3.0.24-beta.48
    const char* key = sizeKey(w);
    return key && isGrid(w) ? sizing().sizes.cells(key, kGridCells) : kGridCells;
}

int rowsOf(winstack::Win w) {  // 3.0.24-beta.52
    const char* key = sizeKey(w);
    return key && isList(w) ? std::max(of(w).least, sizing().sizes.rows(key, of(w).rows)) : of(w).rows;
}

uint64_t sizeStamp(winstack::Win w) {
    const windowsizes::Cells c = cellsOf(w);
    return Key64().all(sizeOf(w), c.columns, c.rows, rowsOf(w)).value();
}

void setCellStep(winstack::Win w, float px) {
    if (size_t(w) < size_t(winstack::kWins)) sizing().step[size_t(w)] = px;
}

void frame(int targetWidth, int targetHeight, double k) {
    State& s = state();
    s.change.frame(mapStarting(), GetTickCount64());
    bool pairOpened = false;  // 3.0.11-beta.111: «Речі» or the one beside it opened this frame
    std::string again;
    for (int i = 0; i < winstack::kWins; ++i) {
        const Win w = Win(i);
        const bool now = shown(w), took = s.change.back(w, now), back = took || s.back[size_t(i)];
        const auto& order = s.stack.bottomUp();
        if (now && !back && std::find(order.begin(), order.end(), w) == order.end()) {
            if (docks(w)) pairOpened = true;
            else placeNew(s, w, targetWidth, targetHeight, k);  // the others' places before it joins them
        }
        s.stack.see(w, now, back);
        if (took) again += again.empty() ? nameOf(w) : std::string(", ") + nameOf(w);
    }
    s.back = {};
    if (!again.empty() && s.changesTold++ < kMostChangesTold)
        LOG_INFO("windows: as they were before the map's change - %s", again.c_str());
    if (!s.change.pairWaits(s.docking.partner())) dockFrame(s, pairOpened, targetWidth, targetHeight);
    std::vector<Blocker> order;
    for (const Win w : s.stack.topDown()) order.push_back(of(w).blocker);
    uapad::gamewindow::setOrder(order);
    const std::optional<Win> t = s.stack.top();
    if (t != s.told && t && s.stack.bottomUp().size() >= 2) tell(s, "on top", *t);
    s.told = t;
    sizingFrame(s, targetWidth, targetHeight, k);  // 3.0.18-beta.151
}

void comesBack(winstack::Win w) {
    if (size_t(w) < size_t(winstack::kWins)) state().back[size_t(w)] = true;
}

bool tookByMap(winstack::Win w) { return size_t(w) < size_t(winstack::kWins) && state().change.waits(w); }

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    int rank = 0;  // 3.0.18-beta.43: uaUI's windows raised to their places too
    for (const Win w : state().stack.bottomUp()) {
        uaui::setWindowRank(rank++, marked(w));
        of(w).draw(record, renderer);
    }
    uaui::setWindowRank(90);  // the windows outside the stack (the controller's tiles, the cards) over them
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    {  // 3.0.18-beta.151: a press on a window's corner - its size pulled till let go
        Sizing& z = sizing();
        if (z.pulling) {
            result = 0;
            return true;
        }
        // 3.0.24-beta.48 (the audit 28.11, the owner's «сделать»): Ctrl and the wheel over a sized window - its scale,
        // 5 % a notch (the grid windows' corner adds cells now)
        int hx = 0, hy = 0;
        if (m == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL) && z.k > 0 && readHoverCursor(hx, hy)) {
            const float x = float(hx * z.k), y = float(hy * z.k);
            for (const Win w : s.stack.topDown()) {
                winstack::Box b{};
                if (!boxOf(w, b) || x < b.x || y < b.y || x > b.x + b.w || y > b.y + b.h) continue;
                const char* key = sizeKey(w);
                if (!key) break;
                const int notches = GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
                z.sizes.set(key, windowsizes::wheeled(z.sizes.of(key), notches));
                z.wheeled = w;
                writeFileAtomic(gameDir() + "\\uaro-graphics\\window-sizes.txt", z.sizes.text());
                LOG_INFO("windows: %s scaled to %.0f %% (Ctrl and the wheel)", key, double(z.sizes.of(key) * 100));
                result = 0;
                return true;
            }
        }
        float x = 0, y = 0;
        if (m == WM_LBUTTONDOWN && z.k > 0 &&
            pointerInTarget(game, m, lp, z.k, z.targetW, z.targetH, x, y, nullptr))
            for (const Win w : s.stack.topDown()) {
                winstack::Box b{};
                if (!boxOf(w, b) || x < b.x || y < b.y || x > b.x + b.w + 2 || y > b.y + b.h + 2) continue;
                if (sizeKey(w) && inCorner(b, x, y, z.k)) {
                    z.pulling = w;
                    z.from = z.sizes.of(sizeKey(w));
                    z.fromCells = z.sizes.cells(sizeKey(w), kGridCells);  // 3.0.24-beta.48
                    z.fromRows = rowsOf(w);  // 3.0.24-beta.52
                    z.w0 = b.w, z.h0 = b.h, z.x0 = x, z.y0 = y;
                    s.stack.raise(w);
                    result = 0;
                    return true;
                }
                break;
            }
    }
    const bool press = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDOWN || m == WM_RBUTTONDBLCLK ||
                       m == WM_MBUTTONDOWN;
    for (const Win w : s.stack.topDown()) {
        if (!of(w).mouse(game, m, wp, lp, result)) continue;
        if (press && s.stack.top() != w) {
            s.stack.raise(w);
            s.told = w;
            tell(s, "raised by a click", w);
        }
        // 3.0.11-beta.229 (R-ZUY4CM: «описание под плашкой меню»): a right click that showed a card (a skill's, a
        // thing's) keeps the card over the window clicked, also when the card was open already and only changed
        if (m == WM_RBUTTONDOWN)
            for (const Win card : {Win::SkillCard, Win::ItemCard, Win::SlotCard})
                if (card != w && shown(card) && s.stack.top() != card) {
                    s.stack.raise(card);
                    s.told = card;
                    tell(s, "on top after a right click", card);
                }
        return true;
    }
    return false;
}

bool key(UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    // 3.0.24-beta.56 (the owner's «давай», item 6): Alt+` - the open windows' round (the keys' frame to the top one)
    if (m == WM_SYSKEYDOWN && ((lp >> 16) & 0xFF) == 0x29) {
        if ((lp >> 30) & 1) return true;  // held: once a press
        std::vector<Win> open;
        for (const Win w : s.stack.topDown())
            if (shown(w)) open.push_back(w);
        if (const std::optional<Win> next = winstack::roundNext(open)) {
            s.stack.raise(*next);
            tell(s, "raised by Alt+` (the open windows' round)", *next);
        }
        return !open.empty();
    }
    if (m == WM_SYSCHAR && wp == '`') return true;  // its letter: no beep
    const std::optional<Win> t = s.stack.top();
    const auto taken = [&](Win w) { return of(w).key && of(w).key(m, wp, lp); };
    if (t && taken(*t)) return true;  // the top's own keys first
    // 3.0.26-beta.34 (the owner 15.12 «да»): not the Esc that lets the chat's line go - the top one with the next
    if (t && m == WM_KEYDOWN && wp == VK_ESCAPE && chatwin::escToWindows() && of(*t).close && of(*t).close()) {
        tell(s, "closed by Esc (the top one)", *t);
        return true;
    }
    for (const Win w : s.stack.topDown())
        if ((!t || w != *t) && taken(w)) return true;
    return !referencewin::isOpen() && referencewin::key(m, wp, lp);  // Ctrl+F opens it
}

std::optional<winstack::Win> top() { return state().stack.top(); }

bool padCross(winstack::Win from, bool right) {
    State& s = state();
    // «Склад» or «Обмін» and «Речі» (the gear's slots go round with left and right of their own: no way back yet)
    const Win partner = s.docking.partner();
    if (!s.docking.side() || partner == Win::Equip || !shown(Win::Items) || !shown(partner)) return false;
    const bool partnerLeft = s.docking.side() == winstack::Side::Left;
    const Win to = from == Win::Items && right != partnerLeft ? partner
                   : from == partner && right == partnerLeft  ? Win::Items
                                                              : from;
    if (to == from) return false;
    s.stack.raise(to);
    tell(s, "raised by the controller's D-pad past its neighbour's edge", to);
    return true;
}

bool marked(winstack::Win w) { return state().stack.marked(w); }

}  // namespace uagfx::win::windowstack
