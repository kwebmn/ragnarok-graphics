#include "win/dpi.hpp"

#include <algorithm>
#include <cmath>

#include "core/ui_style.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

using SetContextFn = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
using GetContextFn = DPI_AWARENESS_CONTEXT(WINAPI*)();
using SameFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT, DPI_AWARENESS_CONTEXT);

template <typename Fn>
Fn user32(const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("user32.dll"), name)));
}

// Windows 10 1607 and newer; without it the game's size is all there is.
SetContextFn setContext() {
    static const SetContextFn fn = user32<SetContextFn>("SetThreadDpiAwarenessContext");
    return fn;
}

DPI_AWARENESS_CONTEXT g_gamePoints = nullptr;  // the game's thread's awareness as it started

}  // namespace

void noteGamePoints() {
    if (const GetContextFn get = user32<GetContextFn>("GetThreadDpiAwarenessContext")) g_gamePoints = get();
}

GamePoints::GamePoints() {
    const SetContextFn set = setContext();
    if (!set || !g_gamePoints) return;
    old_ = set(g_gamePoints);
    static const SameFn same = user32<SameFn>("AreDpiAwarenessContextsEqual");
    changed_ = old_ && same && !same(old_, g_gamePoints);
}

GamePoints::~GamePoints() {
    if (old_) setContext()(old_);
}

SIZE clientPixels(HWND hwnd, bool physical) {
    const SetContextFn set = physical ? setContext() : nullptr;
    const DPI_AWARENESS_CONTEXT old = set ? set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) : nullptr;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    if (old) set(old);
    return SIZE{std::max<LONG>(1, rc.right - rc.left), std::max<LONG>(1, rc.bottom - rc.top)};
}

RealPixels::RealPixels() {
    if (const SetContextFn set = setContext()) old_ = set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

RealPixels::~RealPixels() {
    if (old_) setContext()(old_);
}

float windowsScaleLeft(HWND hwnd, int gameW, int gameH) {
    static float left = 1.0f;
    static ULONGLONG at = 0;
    static HWND of = nullptr;
    static int ofW = 0, ofH = 0;
    const ULONGLONG now = GetTickCount64();
    if (hwnd == of && gameW == ofW && gameH == ofH && at && now - at < 1000) return left;
    at = now, of = hwnd, ofW = gameW, ofH = gameH;
    using MonitorDpiFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);  // shcore's GetDpiForMonitor
    static const HMODULE shcore = LoadLibraryA("shcore.dll");
    static const MonitorDpiFn ofMonitor =
        shcore ? reinterpret_cast<MonitorDpiFn>(reinterpret_cast<void*>(GetProcAddress(shcore, "GetDpiForMonitor")))
               : nullptr;
    float found = 1.0f;
    UINT dpi = 0, dpiY = 0;
    SIZE real{};
    if (hwnd && gameW > 0 && gameH > 0 && ofMonitor && setContext()) {
        RealPixels pixels;  // the monitor's true DPI (an unaware thread is told 96) and the window's own pixels
        if (FAILED(ofMonitor(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), 0, &dpi, &dpiY))) dpi = 0;
        RECT rc{};
        GetClientRect(hwnd, &rc);
        real = SIZE{rc.right - rc.left, rc.bottom - rc.top};
        if (dpi && real.cx > 0 && real.cy > 0)
            found = uistyle::windowsLeft(int(dpi), std::min(double(real.cx) / gameW, double(real.cy) / gameH));
    }
    if (std::fabs(found - left) > 1e-3f)
        LOG_INFO("interface: the Windows scale left for the new interface %.0f %% (the monitor at %u dpi, the game's "
                 "%dx%d in %ldx%ld of the screen's pixels)",
                 found * 100.0, dpi, gameW, gameH, long(real.cx), long(real.cy));
    left = found;
    return left;
}

}  // namespace uagfx::win
