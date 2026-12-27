#include "win/fine_clock.hpp"

#include <windows.h>

#include <atomic>

#include "core/fine_clock.hpp"
#include "win/iat.hpp"
#include "win/log.hpp"

namespace uagfx::win::fineclockwin {
namespace {

using TimeFn = DWORD(WINAPI*)();
TimeFn g_windows = nullptr;  // winmm's own, or what another hook left there
SRWLOCK g_lock = SRWLOCK_INIT;  // the game reads it from its sound's thread too
fineclock::Clock* g_clock = nullptr;
std::atomic<bool> g_on{false};

TimeFn windowsOwn() {
    const HMODULE winmm = GetModuleHandleA("winmm.dll");
    const auto fn = winmm ? reinterpret_cast<TimeFn>(reinterpret_cast<void*>(GetProcAddress(winmm, "timeGetTime")))
                          : nullptr;
    return fn ? fn : &GetTickCount;
}

DWORD WINAPI gameClock() {
    LARGE_INTEGER ticks;
    AcquireSRWLockExclusive(&g_lock);
    const DWORD windows = g_windows();
    QueryPerformanceCounter(&ticks);
    const DWORD given = g_clock->at(windows, ticks.QuadPart, g_on.load(std::memory_order_relaxed));
    ReleaseSRWLockExclusive(&g_lock);
    return given;
}

}  // namespace

void install() {
    if (g_clock) return;
    LARGE_INTEGER perSecond;
    QueryPerformanceFrequency(&perSecond);
    static fineclock::Clock clock(perSecond.QuadPart);
    readImport("winmm.dll", "timeGetTime", g_windows);
    if (!g_windows) {
        LOG_INFO("the game's clock: uaRO.exe has no timeGetTime to replace - Windows' own, by its timer's ticks");
        return;
    }
    g_clock = &clock;  // before the game can come through the hook
    TimeFn was = nullptr;
    if (!hookImport("winmm.dll", "timeGetTime", &gameClock, was)) {
        g_clock = nullptr;
        LOG_INFO("the game's clock: not replaced (error %lu) - Windows' own, by its timer's ticks", GetLastError());
    }
}

void set(bool on) {
    if (!g_clock || g_on.exchange(on) == on) return;
    LOG_INFO("the game's clock: [frames] fine_clock = %d - %s", on ? 1 : 0,
             on ? "moved on every millisecond, the walk's steps even" : "Windows' own, by its timer's ticks");
}

uint32_t now() {
    if (g_clock) return gameClock();
    static const TimeFn fn = windowsOwn();
    return fn();
}

}  // namespace uagfx::win::fineclockwin
