#include "pad/win/game_window.hpp"

#include <climits>

#include "pad/core/logic/mouse_gate.hpp"
#include "pad/win/remote.hpp"

namespace uapad::gamewindow {
namespace {

WNDPROC g_original = nullptr;
HWND g_subclassed = nullptr;

struct Framed {  // the window as the client made it, while it is borderless
    bool active = false;
    LONG style = 0;
    LONG exStyle = 0;
    RECT rect{};
};
Framed g_framed;
bool g_clipped = false;
// 3.0.3-beta.8: setBlocked; 3.0.9-beta.4: the panel's, the card's; 3.0.11-beta.1: the new minimap's; 3.0.11-beta.7:
// «Довідник»'s (in Blocker's order)
constexpr int kBlockers = kBlockerCount;
Blocked g_parts[kBlockers];
std::vector<int> g_order;  // 3.0.11-beta.108: the parts looked at first (the window stack's top first)
HWND g_partsWindow = nullptr;  // 3.0.11-beta.24: the window their rectangles are in
// 3.0.11-beta.292 ([display] dpi_aware): the client size each rectangle was made against. A DPI aware game window is
// measured in real pixels in its window procedure and in scaled ones on the game's thread: a rectangle is told again
// in the size the caller measures now.
SIZE g_partsIn[kBlockers] = {};

SIZE clientNow(HWND w) {
    RECT c{};
    if (!w || !GetClientRect(w, &c)) return SIZE{0, 0};
    return SIZE{c.right - c.left, c.bottom - c.top};
}

Blocked toNow(int i, SIZE now) {
    Blocked b = g_parts[i];
    const SIZE was = g_partsIn[i];
    if (!b.on || was.cx <= 0 || was.cy <= 0 || now.cx <= 0 || now.cy <= 0 || (was.cx == now.cx && was.cy == now.cy))
        return b;
    b.left = int(int64_t(b.left) * now.cx / was.cx);
    b.right = int(int64_t(b.right) * now.cx / was.cx);
    b.top = int(int64_t(b.top) * now.cy / was.cy);
    b.bottom = int(int64_t(b.bottom) * now.cy / was.cy);
    return b;
}

// every part told in the size measured now
void partsNow(Blocked (&out)[kBlockers], SIZE now) {
    for (int i = 0; i < kBlockers; ++i) out[i] = toNow(i, now);
}
uint8_t g_claimed = 0;          // 3.0.11-beta.33: claimPress's since the last poll

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_SETCURSOR && LOWORD(lp) != HTCLIENT) return DefWindowProcA(hwnd, msg, wp, lp);
    return CallWindowProcA(g_original, hwnd, msg, wp, lp);
}

constexpr UINT kMoveFlags = SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE;

}  // namespace

void subclass(HWND game) {
    if (!game || game == g_subclassed) return;
    const LONG_PTR prev = SetWindowLongPtrA(game, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&proc));
    if (prev == 0) return;
    g_original = reinterpret_cast<WNDPROC>(prev);
    g_subclassed = game;
}

bool setBorderless(HWND game, bool on, const WindowPlacement& where) {
    if (!game || IsIconic(game)) return false;
    if (!on) {
        if (!g_framed.active) return true;
        g_framed.active = false;
        SetWindowLongA(game, GWL_STYLE, g_framed.style);
        SetWindowLongA(game, GWL_EXSTYLE, g_framed.exStyle);
        const RECT& r = g_framed.rect;
        return SetWindowPos(game, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, kMoveFlags) != 0;
    }
    if (!g_framed.active) {
        const LONG style = GetWindowLongA(game, GWL_STYLE);
        if ((style & WS_CAPTION) != WS_CAPTION) return false;  // full screen, or no frame to take away
        g_framed.style = style;
        g_framed.exStyle = GetWindowLongA(game, GWL_EXSTYLE);
        if (!GetWindowRect(game, &g_framed.rect)) return false;
    }
    RECT client{};
    if (!GetClientRect(game, &client)) return false;
    const int w = client.right - client.left;
    const int h = client.bottom - client.top;
    POINT origin{0, 0};  // where the picture is now
    ClientToScreen(game, &origin);
    int x = origin.x;
    int y = origin.y;
    if (where.kind == WindowPlacement::Kind::Center) {
        MONITORINFO mi{};
        mi.cbSize = sizeof mi;
        if (GetMonitorInfoA(MonitorFromWindow(game, MONITOR_DEFAULTTONEAREST), &mi)) {
            const RECT& m = mi.rcMonitor;
            x = w >= m.right - m.left ? m.left : m.left + (m.right - m.left - w) / 2;
            y = h >= m.bottom - m.top ? m.top : m.top + (m.bottom - m.top - h) / 2;
        }
    } else if (where.kind == WindowPlacement::Kind::At) {
        x = where.x;
        y = where.y;
    }
    // The minimize box stays: without it the taskbar button cannot minimize the window.
    const LONG frame = WS_CAPTION | WS_THICKFRAME | WS_MAXIMIZEBOX;
    SetWindowLongA(game, GWL_STYLE, (g_framed.style & ~frame) | WS_POPUP);
    SetWindowLongA(game, GWL_EXSTYLE,
                   g_framed.exStyle &
                       ~LONG(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
    g_framed.active = true;
    return SetWindowPos(game, nullptr, x, y, w, h, kMoveFlags) != 0;
}

void lockCursor(HWND game, bool on) {
    if (!on || !game) {
        releaseCursor();
        return;
    }
    RECT client{};
    if (!GetClientRect(game, &client) || client.right <= client.left || client.bottom <= client.top) return;
    POINT tl{client.left, client.top};
    POINT br{client.right, client.bottom};
    ClientToScreen(game, &tl);
    ClientToScreen(game, &br);
    const RECT want{tl.x, tl.y, br.x, br.y};
    RECT now{};
    if (g_clipped && GetClipCursor(&now) && EqualRect(&now, &want)) return;
    g_clipped = ClipCursor(&want) != 0;
}

void releaseCursor() {
    if (!g_clipped) return;
    ClipCursor(nullptr);
    g_clipped = false;
}

void setBlocked(Blocker who, HWND game, const RECT* rect, bool all) {
    Blocked& b = g_parts[static_cast<int>(who)];
    b.on = rect != nullptr;
    b.all = all;
    if (rect) {
        b.left = rect->left;
        b.top = rect->top;
        b.right = rect->right;
        b.bottom = rect->bottom;
        if (game) g_partsWindow = game;
        g_partsIn[static_cast<int>(who)] = clientNow(game ? game : g_partsWindow);
    }
}

bool blockerRect(Blocker who, RECT& out) {
    if (!g_parts[static_cast<int>(who)].on) return false;
    const Blocked b = toNow(static_cast<int>(who), clientNow(g_partsWindow));
    out = RECT{b.left, b.top, b.right, b.bottom};
    return true;
}

int blockedUnder(int x, int y, int width, int height) {
    RECT client{};
    if (!g_partsWindow || !GetClientRect(g_partsWindow, &client)) return -1;
    Blocked now[kBlockers];
    partsNow(now, SIZE{client.right, client.bottom});
    return blockedAtGame(now, kBlockers, client.right, client.bottom, x, y, width, height, g_order);
}

bool overPanels(int x, int y, int width, int height) {
    RECT client{};
    if (!g_partsWindow || !GetClientRect(g_partsWindow, &client) || width <= 0 || height <= 0) return false;
    Blocked now[kBlockers];
    partsNow(now, SIZE{client.right, client.bottom});
    return uapad::overPanels(now, kBlockers, int(int64_t(x) * client.right / width),
                             int(int64_t(y) * client.bottom / height));
}

void setOrder(const std::vector<Blocker>& topFirst) {
    g_order.clear();
    for (const Blocker b : topFirst) g_order.push_back(static_cast<int>(b));
}

void claimPress(uint8_t buttons) {
    g_claimed |= buttons;
    remote::claim(buttons);
}

uint8_t takeClaimed() {
    const uint8_t was = g_claimed;
    g_claimed = 0;
    return was;
}

bool cursorOverGame(HWND game, POINT screen) {
    RECT client{};
    POINT p = screen;
    if (!game || !GetClientRect(game, &client) || !ScreenToClient(game, &p) || !PtInRect(&client, p)) return false;
    // 3.0.3-beta.8: the driver's panel of the game windows drawn in the game's picture - a click on it is the
    // panel's, and while it is dragged the held button is not the game's anywhere
    Blocked now[kBlockers];
    partsNow(now, SIZE{client.right, client.bottom});
    if (blockedAtOrdered(now, kBlockers, g_order, p.x, p.y) >= 0) return false;
    // Any window of the client's own process counts: a graphics wrapper may present the picture in a window
    // of its own over the game's. A window of another program on top does not. 3.0.18-beta.176 (R-XZGR7R:
    // NtUserWindowFromPoint 1.4 % of the game's thread - asked at each mouse poll): asked again when the cursor
    // moved, else every 100 ms
    static POINT askedAt{LONG_MIN, LONG_MIN};
    static ULONGLONG askedMs = 0;
    static bool ours = false;
    const ULONGLONG nowMs = GetTickCount64();
    if (screen.x != askedAt.x || screen.y != askedAt.y || nowMs - askedMs >= 100) {
        const HWND under = WindowFromPoint(screen);
        DWORD pid = 0;
        if (under) GetWindowThreadProcessId(under, &pid);
        ours = pid == GetCurrentProcessId();
        askedAt = screen;
        askedMs = nowMs;
    }
    return ours;
}

void sendFKey(int key, bool down) {
    if (key < 1 || key > 9) return;
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = WORD(VK_F1 + key - 1);
    in.ki.wScan = WORD(MapVirtualKeyA(in.ki.wVk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &in, sizeof in);
}

}  // namespace uapad::gamewindow
