#include "win/resource_lock.hpp"

#include <windows.h>

#include <cstdint>

#include "core/res_lock.hpp"
#include "win/code_detour.hpp"
#include "win/context.hpp"
#include "win/log.hpp"

namespace uagfx::win::resourcelock {
namespace {

constexpr uint32_t kResMgr = 0x74BAD8;  // g_resMgr; its lock at +0x40 (Get 0x5131F0 takes it)
constexpr uint32_t kLock = 0x40;
constexpr uint32_t kMade = 0x74BB84;    // bit 0: the manager made (FUN_00512B70)
// The map's model loader thread's handle: stored by FUN_004EA9A0 after CreateThread, cleared by FUN_004EB280 (the
// world's clean-up) after it ended - the loader's first steps before the store (microseconds) not covered
constexpr uint32_t kLoader = 0x74A874;
constexpr size_t kMost = 5;

using OneFn = uint32_t(__attribute__((thiscall)) *)(uint32_t self, uint32_t arg);
using NoneFn = uint32_t(__attribute__((thiscall)) *)(uint32_t self);

uintptr_t g_fn[kMost] = {};
const char* g_what[kMost] = {};
uint32_t g_waits = 0;
uint32_t g_skips = 0;
double g_waitMs = 0;
double g_longestMs = 0;

double msSince(const LARGE_INTEGER& a, const LARGE_INTEGER& b) {
    static const double hz = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f.QuadPart > 0 ? double(f.QuadPart) : 1.0;
    }();
    return double(b.QuadPart - a.QuadPart) * 1000.0 / hz;
}

// The game's lock for the call's time, as core/res_lock tells
class Held {
public:
    Held(uint32_t self, size_t i) {
        if (self != kResMgr) return;
        const bool loader = *reinterpret_cast<volatile uint32_t*>(uintptr_t(kLoader)) != 0;
        const bool made = (*reinterpret_cast<volatile uint32_t*>(uintptr_t(kMade)) & 1) != 0;
        const bool inCall = loader && made && Context::get().heldHere();
        const reslock::Take take = reslock::take(loader, made, inCall);
        if (take == reslock::Take::No) return;
        CRITICAL_SECTION* const lock = reinterpret_cast<CRITICAL_SECTION*>(uintptr_t(self + kLock));
        if (TryEnterCriticalSection(lock)) {
            lock_ = lock;
            return;
        }
        if (take == reslock::Take::Try) {
            if (reslock::tell(++g_skips))
                LOG_INFO("resources: %s inside a DirectDraw call while the map's model loader had the cache - left "
                         "as the game does (%u)", g_what[i], g_skips);
            return;
        }
        LARGE_INTEGER a{}, b{};
        QueryPerformanceCounter(&a);
        EnterCriticalSection(lock);
        QueryPerformanceCounter(&b);
        lock_ = lock;
        const double ms = msSince(a, b);
        g_waitMs += ms;
        if (ms > g_longestMs) g_longestMs = ms;
        if (reslock::tell(++g_waits))
            LOG_INFO("resources: %s waited %.2f ms for the map's model loader (%u times, %.1f ms in all, the longest "
                     "%.2f ms)", g_what[i], ms, g_waits, g_waitMs, g_longestMs);
    }
    ~Held() {
        if (lock_) LeaveCriticalSection(lock_);
    }
    Held(const Held&) = delete;
    Held& operator=(const Held&) = delete;

private:
    CRITICAL_SECTION* lock_ = nullptr;
};

template <size_t I>
uint32_t __attribute__((thiscall)) one(uint32_t self, uint32_t arg) {
    Held held(self, I);
    return reinterpret_cast<OneFn>(g_fn[I])(self, arg);
}

template <size_t I>
uint32_t __attribute__((thiscall)) none(uint32_t self) {
    Held held(self, I);
    return reinterpret_cast<NoneFn>(g_fn[I])(self);
}

const void* const kOne[kMost] = {
    reinterpret_cast<const void*>(&one<0>), reinterpret_cast<const void*>(&one<1>),
    reinterpret_cast<const void*>(&one<2>), reinterpret_cast<const void*>(&one<3>),
    reinterpret_cast<const void*>(&one<4>)};
const void* const kNone[kMost] = {
    reinterpret_cast<const void*>(&none<0>), reinterpret_cast<const void*>(&none<1>),
    reinterpret_cast<const void*>(&none<2>), reinterpret_cast<const void*>(&none<3>),
    reinterpret_cast<const void*>(&none<4>)};

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    size_t count = 0;
    const reslock::Fn* fns = reslock::functions(count);
    size_t caught = 0;
    for (size_t i = 0; i < count && i < kMost; ++i) {
        g_what[i] = fns[i].what;
        g_fn[i] = codedetour::detour(fns[i].at, fns[i].code, fns[i].size, fns[i].args ? kOne[i] : kNone[i]);
        if (g_fn[i]) ++caught;
        else LOG_INFO("resources: %s (0x%X) not caught - another build of uaRO.exe", fns[i].what, fns[i].at);
    }
    LOG_INFO("resources: %u of the game's %u cache functions with no lock take its lock while a map's models load",
             unsigned(caught), unsigned(count));
}

}  // namespace uagfx::win::resourcelock
