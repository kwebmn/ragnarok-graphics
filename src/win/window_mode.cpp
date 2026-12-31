#include "win/window_mode.hpp"

#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/dpi_aware.hpp"
#include "core/layout.hpp"
#include "core/game_window.hpp"
#include "core/settings/screen.hpp"
#include "core/window_plan.hpp"
#include "win/dpi.hpp"
#include "win/game_screen_hook.hpp"
#include "win/iat.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/roext.hpp"

namespace uagfx::win {
namespace {

struct Monitor {
    RECT rect;
    bool primary;
};

BOOL CALLBACK addMonitor(HMONITOR m, HDC, LPRECT, LPARAM data) {
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoA(m, &mi))
        reinterpret_cast<std::vector<Monitor>*>(data)->push_back(Monitor{mi.rcMonitor, (mi.dwFlags & MONITORINFOF_PRIMARY) != 0});
    return TRUE;
}

RECT monitorRect(int index) {
    if (index > 0) {
        std::vector<Monitor> all;
        EnumDisplayMonitors(nullptr, nullptr, addMonitor, reinterpret_cast<LPARAM>(&all));
        std::vector<bool> primary;
        for (const Monitor& m : all) primary.push_back(m.primary);
        const int i = monitorIndex(primary, index);
        if (i >= 0) return all[size_t(i)].rect;
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoA(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi);
    return mi.rcMonitor;
}

// Borderless over the monitor in its real pixels. uaRO.exe is not DPI-aware: in its coordinates a 3840 x 2160 monitor
// at 175 % is 2194 x 1234, and a window of that size came out 3839 x 2159 (0.6.1). False when it did not land on the
// monitor's pixels - Windows before 10 1607, or one that placed it otherwise - and `got` is where it went.
bool placeInPixels(HWND hwnd, int monitor, RECT& got) {
    RealPixels real;
    if (!real.active()) return false;
    const RECT mon = monitorRect(monitor);  // EnumDisplayMonitors and GetMonitorInfo tell real pixels now
    SetWindowPos(hwnd, HWND_NOTOPMOST, mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top,
                 SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    GetWindowRect(hwnd, &got);
    return got.left == mon.left && got.top == mon.top && got.right == mon.right && got.bottom == mon.bottom;
}

const char* actionName(WindowAction a) {
    switch (a) {
        case WindowAction::Window: return "a normal window";
        case WindowAction::Borderless: return "borderless over the monitor";
        case WindowAction::Leave: break;
    }
    return "left as the game made it";
}

using MonitorDpiFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);  // shcore's GetDpiForMonitor
using SystemDpiFn = UINT(WINAPI*)();
using FrameForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
using WindowContextFn = DPI_AWARENESS_CONTEXT(WINAPI*)(HWND);
using AwarenessFn = DPI_AWARENESS(WINAPI*)(DPI_AWARENESS_CONTEXT);

template <typename Fn>
Fn user32(const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("user32.dll"), name)));
}

// The monitor's real pixels and its effective DPI, measured per-monitor aware (an unaware thread is told 96)
UINT monitorDpi(int monitor, RECT& mon) {
    RealPixels real;
    mon = monitorRect(monitor);
    UINT dpi = 0, dpiY = 0;
    static const HMODULE shcore = LoadLibraryA("shcore.dll");
    static const MonitorDpiFn ofMonitor =
        shcore ? reinterpret_cast<MonitorDpiFn>(reinterpret_cast<void*>(GetProcAddress(shcore, "GetDpiForMonitor")))
               : nullptr;
    if (ofMonitor && FAILED(ofMonitor(MonitorFromRect(&mon, MONITOR_DEFAULTTOPRIMARY), 0, &dpi, &dpiY))) dpi = 0;
    if (!dpi)
        if (const SystemDpiFn system = user32<SystemDpiFn>("GetDpiForSystem")) dpi = system();
    return dpi;
}

// 3.0.29-beta.30: a window's outer size in real pixels for a client of w x h points, its frame as that DPI draws it
bool outerPixels(int w, int h, DWORD style, DWORD ex, UINT dpi, SIZE& out) {
    static const FrameForDpiFn frame = user32<FrameForDpiFn>("AdjustWindowRectExForDpi");
    const settings::Size px = settings::pixelsOf({w, h}, MulDiv(int(dpi), 100, 96));
    RECT r{0, 0, px.width, px.height};
    if (!frame || !dpi || !frame(&r, style, FALSE, ex, dpi)) return false;
    out = SIZE{r.right - r.left, r.bottom - r.top};
    return true;
}

bool perMonitorAware(HWND hwnd) {
    static const WindowContextFn of = user32<WindowContextFn>("GetWindowDpiAwarenessContext");
    static const AwarenessFn awareness = user32<AwarenessFn>("GetAwarenessFromDpiAwarenessContext");
    return of && awareness && awareness(of(hwnd)) == DPI_AWARENESS_PER_MONITOR_AWARE;
}

// 3.0.29-beta.30: the aware window's client to the pixel (by points its frame, rounded, left it 4 too large)
bool placeAware(HWND hwnd, const Config& config, int w, int h, DWORD style, DWORD ex) {
    if (!perMonitorAware(hwnd)) return false;
    RECT mon{};
    const UINT dpi = monitorDpi(config.monitor, mon);
    RealPixels real;
    SIZE outer{};
    if (!real.active() || !outerPixels(w, h, style, ex, dpi, outer)) return false;
    SetWindowPos(hwnd, HWND_NOTOPMOST, mon.left + (mon.right - mon.left - outer.cx) / 2,
                 mon.top + (mon.bottom - mon.top - outer.cy) / 2, outer.cx, outer.cy,
                 SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    RECT c{};
    GetClientRect(hwnd, &c);
    LOG_INFO("window: a normal window (mode = %s), its picture %ldx%ld real pixels for %dx%d points at %u dpi",
             displayModeToken(config.mode), c.right, c.bottom, w, h, dpi);
    return true;
}

}  // namespace

void applyWindowMode(HWND hwnd, const Config& config, bool gameFullscreen, int gameWidth, int gameHeight) {
    if (!hwnd) return;
    const WindowAction action = windowAction(config, gameFullscreen);
    if (action == WindowAction::Leave) {  // ROExt's WindowLock and uaRO Pad keep their window: nothing to fight
        RECT client{};
        GetClientRect(hwnd, &client);
        LOG_INFO("window: %s (mode = %s), client area %ldx%ld, the game draws %dx%d", actionName(action),
                 displayModeToken(config.mode), client.right, client.bottom, gameWidth, gameHeight);
        return;
    }
    const RECT mon = monitorRect(config.monitor);
    const LONG style = GetWindowLongA(hwnd, GWL_STYLE);
    const LONG ex = GetWindowLongA(hwnd, GWL_EXSTYLE);
    const LONG visible = style & WS_VISIBLE;
    if (action == WindowAction::Borderless) {
        SetWindowLongA(hwnd, GWL_STYLE, LONG(WS_POPUP) | visible);
        SetWindowLongA(hwnd, GWL_EXSTYLE,
                       ex & ~LONG(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE | WS_EX_WINDOWEDGE | WS_EX_TOPMOST));
        RECT got{};
        if (placeInPixels(hwnd, config.monitor, got)) {
            LOG_INFO("window: %s (mode = %s), %ldx%ld real pixels at %ld,%ld", actionName(action),
                     displayModeToken(config.mode), got.right - got.left, got.bottom - got.top, got.left, got.top);
            return;
        }
        SetWindowPos(hwnd, HWND_NOTOPMOST, mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        // 3.0.25-beta.39: in the game's own points, the monitor's too, whoever draws the first frame (win/dpi
        // GamePoints: from one of the window's messages the thread was per-monitor aware - 1024 x 768 real pixels)
        GamePoints points;
        const RECT at = monitorRect(config.monitor);
        const ClientSize client = windowClient(config.windowWidth, config.windowHeight, gameWidth, gameHeight,
                                               at.right - at.left, at.bottom - at.top);
        const int w = client.width, h = client.height;
        const LONG ws = LONG(WS_OVERLAPPEDWINDOW) | visible;
        SetWindowLongA(hwnd, GWL_STYLE, ws);
        if (placeAware(hwnd, config, w, h, DWORD(ws), DWORD(ex))) return;
        RECT r{0, 0, w, h};
        AdjustWindowRectEx(&r, DWORD(ws), FALSE, DWORD(ex));
        const int ow = r.right - r.left;
        const int oh = r.bottom - r.top;
        SetWindowPos(hwnd, HWND_NOTOPMOST, at.left + (at.right - at.left - ow) / 2,
                     at.top + (at.bottom - at.top - oh) / 2, ow, oh, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        RECT now{};
        GetWindowRect(hwnd, &now);
        LOG_INFO("window: %s (mode = %s), %ldx%ld at %ld,%ld in the game's points%s", actionName(action),
                 displayModeToken(config.mode), now.right - now.left, now.bottom - now.top, now.left, now.top,
                 points.changed() ? " (its frame drawn from a window message: the thread in real pixels till now)"
                                  : "");
        return;
    }
    RECT now{};
    GetWindowRect(hwnd, &now);
    LOG_INFO("window: %s (mode = %s), %ldx%ld at %ld,%ld", actionName(action), displayModeToken(config.mode),
             now.right - now.left, now.bottom - now.top, now.left, now.top);
}

namespace {

struct Biggest {
    HWND hwnd = nullptr;
    LONG area = 0;
};

BOOL CALLBACK keepBiggest(HWND hwnd, LPARAM p) {
    RECT r;
    if (!IsWindowVisible(hwnd) || !GetWindowRect(hwnd, &r)) return TRUE;
    auto* b = reinterpret_cast<Biggest*>(p);
    const LONG area = (r.right - r.left) * (r.bottom - r.top);
    if (area > b->area) {
        b->area = area;
        b->hwnd = hwnd;
    }
    return TRUE;
}

}  // namespace

namespace {

using ShowFn = BOOL(WINAPI*)(HWND, int);
using PlaceFn = BOOL(WINAPI*)(HWND, HWND, int, int, int, int, UINT);
using MoveFn = BOOL(WINAPI*)(HWND, int, int, int, int, BOOL);
ShowFn g_show = nullptr;
PlaceFn g_place = nullptr;
MoveFn g_move = nullptr;
std::atomic<int> g_placesTold{0};

void tellPlace(const char* call, HWND w, const void* from) {
    if (g_placesTold.fetch_add(1) >= 12) return;
    RECT r{};
    {
        RealPixels real;
        GetWindowRect(w, &r);
    }
    LOG_INFO("window: the game's %s from uaRO.exe 0x%06lx - the window now %ldx%ld real pixels at %ld,%ld", call,
             static_cast<unsigned long>(reinterpret_cast<uintptr_t>(from)), r.right - r.left, r.bottom - r.top, r.left,
             r.top);
}

BOOL WINAPI showWindow(HWND w, int how) {
    const BOOL ok = g_show(w, how);
    char call[32];
    std::snprintf(call, sizeof call, "ShowWindow(%d)", how);
    tellPlace(call, w, __builtin_return_address(0));
    return ok;
}

BOOL WINAPI placeWindow(HWND w, HWND after, int x, int y, int cx, int cy, UINT flags) {
    const BOOL ok = g_place(w, after, x, y, cx, cy, flags);
    char call[96];
    std::snprintf(call, sizeof call, "SetWindowPos(%d, %d, %dx%d, flags 0x%X)", x, y, cx, cy, flags);
    tellPlace(call, w, __builtin_return_address(0));
    return ok;
}

BOOL WINAPI moveWindow(HWND w, int x, int y, int cx, int cy, BOOL repaint) {
    const BOOL ok = g_move(w, x, y, cx, cy, repaint);
    char call[64];
    std::snprintf(call, sizeof call, "MoveWindow(%d, %d, %dx%d)", x, y, cx, cy);
    tellPlace(call, w, __builtin_return_address(0));
    return ok;
}

}  // namespace

namespace {

using CreateFn = HWND(WINAPI*)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
using SetContextFn = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
CreateFn g_create = nullptr;
SetContextFn g_setContext = nullptr;
DpiAware g_dpiMode = DpiAware::Auto;
int g_dpiMonitor = 0;

gamewindow::Settings g_window;

// The outer size of a clientW x clientH points' picture, and its place, in the monitor's pixels
void inPixels(int clientW, int clientH, DWORD style, DWORD ex, UINT dpi, int& x, int& y, int& w, int& h) {
    SIZE outer{};
    if (!outerPixels(clientW, clientH, style, ex, dpi, outer)) return;
    LOG_INFO("window: a picture of %dx%d points at %u dpi - made %ldx%ld real pixels with its frame", clientW, clientH,
             dpi, outer.cx, outer.cy);
    w = outer.cx, h = outer.cy;
    if (x != CW_USEDEFAULT) x = dpiaware::toPixels(x, dpi);
    if (y != CW_USEDEFAULT) y = dpiaware::toPixels(y, dpi);
}

SIZE frameOf(DWORD style, DWORD ex) {
    RECT r{0, 0, 0, 0};
    AdjustWindowRectEx(&r, style, FALSE, ex);
    return {r.right - r.left, r.bottom - r.top};
}

// 3.0.29-beta.33: the game's window made - the one place that says its frame, place, size and DPI awareness
HWND WINAPI createGameWindow(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h, HWND parent,
                             HMENU menu, HINSTANCE inst, LPVOID param) {
    if (!gamewindow::isGameWindow(ex, style, parent != nullptr, menu != nullptr, param != nullptr))
        return g_create(ex, cls, name, style, x, y, w, h, parent, menu, inst, param);
    RECT mon{};
    const UINT dpi = monitorDpi(g_dpiMonitor, mon);
    const int full = gameFullScreen(), mw = int(mon.right - mon.left), mh = int(mon.bottom - mon.top);
    const bool aware = g_setContext && dpiaware::wanted(g_dpiMode, full, mw, mh, dpi);
    LOG_INFO("window: [display] dpi_aware = %s - %s, the monitor %dx%d at %u dpi%s: the game's window %s",
             dpiAwareToken(g_dpiMode), full == 1 ? "full screen" : full == 0 ? "a window" : "the mode not read",
             mw, mh, dpi, dpiaware::inexact(mw, mh, dpi) ? " (not whole points)" : "",
             aware ? "made per-monitor DPI aware" : "as Windows scales it");
    const SIZE asked = frameOf(style, ex);  // round the picture the game asks for
    const DPI_AWARENESS_CONTEXT old = aware ? g_setContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) : nullptr;
    int clientW = w - int(asked.cx), clientH = h - int(asked.cy);
    bool points = true;  // the size is in points; the work area comes in the window's own
    if (roextWorks()) {
        RECT work{};
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);  // after the awareness: in its pixels
        const int area[4] = {work.left, work.top, work.right, work.bottom};
        const SIZE frame = frameOf(gamewindow::styleOf(g_window), 0);
        const gamewindow::Plan p = gamewindow::plan(g_window, area, int(frame.cx), int(frame.cy));
        style = p.style, ex = p.exStyle;
        if (p.place) {
            x = p.x, y = p.y, w = p.width, h = p.height;
            clientW = g_window.width, clientH = g_window.height;
            points = g_window.sized();
        }
    }
    if (aware && points && full == 0 && dpi > 96) inPixels(clientW, clientH, style, ex, dpi, x, y, w, h);
    if (roextWorks()) roextTakes(nullptr);
    const HWND made = g_create(ex, cls, name, style, x, y, w, h, parent, menu, inst, param);
    if (roextWorks()) roextTakes(made);
    if (old) g_setContext(old);
    LOG_INFO("window: the game's window %s%s, %dx%d at %d,%d, %s", style & WS_CAPTION ? "with its frame" : "borderless",
             ex & WS_EX_TOPMOST ? ", above the others" : "", w, h, x, y, made ? windowDpiAwareness(made) : "not made");
    return made;
}

}  // namespace

void installGameWindow() {
    if (!GetModuleHandleA("dinput.dll")) return;  // the game alone, as installRoext
    std::string text;
    readTextFile(ourFile(layout::File::Ini), text);
    noteGamePoints();  // 3.0.25-beta.39: the game's own awareness, on its thread before its window
    const Config c = parseConfig(text);
    g_dpiMode = c.dpiAware;
    g_dpiMonitor = c.monitor;
    g_window = c.gameWindow;
    // Windows before 10 1607 has none: the window as Windows scales it
    if (g_dpiMode != DpiAware::Off) g_setContext = user32<SetContextFn>("SetThreadDpiAwarenessContext");
    if (!g_setContext && !roextWorks()) return;  // nothing of it is ours
    hookImport("user32.dll", "CreateWindowExA", &createGameWindow, g_create);
}

const char* windowDpiAwareness(HWND hwnd) {
    static const WindowContextFn of = user32<WindowContextFn>("GetWindowDpiAwarenessContext");
    static const AwarenessFn awareness = user32<AwarenessFn>("GetAwarenessFromDpiAwarenessContext");
    if (!of || !awareness || !hwnd) return "of unknown DPI awareness (Windows before 10 1607)";
    switch (awareness(of(hwnd))) {
        case DPI_AWARENESS_UNAWARE: return "DPI unaware (Windows stretches it)";
        case DPI_AWARENESS_SYSTEM_AWARE: return "system DPI aware";
        case DPI_AWARENESS_PER_MONITOR_AWARE: return "per-monitor DPI aware (real pixels)";
        default: break;
    }
    return "of unknown DPI awareness";
}

void installWindowTrace() {
    hookImport("user32.dll", "ShowWindow", &showWindow, g_show);
    hookImport("user32.dll", "SetWindowPos", &placeWindow, g_place);
    hookImport("user32.dll", "MoveWindow", &moveWindow, g_move);
}

HWND findGameWindow() {
    Biggest found;
    EnumThreadWindows(GetCurrentThreadId(), keepBiggest, reinterpret_cast<LPARAM>(&found));
    return found.hwnd;
}

void blackenGameWindow() {
    const HWND window = findGameWindow();
    if (!window) return;
    // Black for every later erase too, and black now: nothing repaints it until the first present.
    SetClassLongPtrA(window, GCLP_HBRBACKGROUND, reinterpret_cast<LONG_PTR>(GetStockObject(BLACK_BRUSH)));
    RECT client;
    if (HDC dc = GetClientRect(window, &client) ? GetDC(window) : nullptr) {
        FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        ReleaseDC(window, dc);
    }
    ValidateRect(window, nullptr);  // painted: no WM_PAINT left to paint it white again
    LOG_DEBUG("the game's window 0x%p painted black until the first picture", static_cast<void*>(window));
}

}  // namespace uagfx::win
