#include "win/dpi.hpp"

#include <algorithm>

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

}  // namespace uagfx::win
