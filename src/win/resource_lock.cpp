#include "win/resource_lock.hpp"

#include <windows.h>

#include <atomic>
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
// 3.0.24-beta.152: each load of a map's models told apart (core/res_lock Tally) - its waits per function, its sum at
// its end; all the counts under one lock (the game's thread and the loader's may both come here)
SRWLOCK g_tallyLock = SRWLOCK_INIT;
std::atomic<uint32_t> g_tallyLoader{0};  // the tally's loader: seen as it is with no lock taken
reslock::Tally g_tally;
uint32_t g_waits = 0, g_skips = 0, g_loadWaits = 0, g_loadSkips = 0;
SRWLOCK g_gateLock = SRWLOCK_INIT;
reslock::Gate g_gate;  // 3.0.28-beta.41
double g_waitMs = 0, g_longestMs = 0, g_loadMs = 0, g_loadLongestMs = 0;

// The loader seen now (its handle; 0: none) - a load gone by told in one line when anything waited in it
void noteLoader(uint32_t loader) {
    if (g_tallyLoader.load(std::memory_order_relaxed) == loader) return;
    AcquireSRWLockExclusive(&g_tallyLock);
    if (reslock::seen(g_tally, loader) && (g_loadWaits || g_loadSkips)) {
        LOG_INFO("resources: a map's model load gone by - the game's thread waited for its loader %u times, %.1f ms in "
                 "all, the longest %.2f ms; %u calls inside a DirectDraw call left as the game does; the loader held "
                 "back %.0f ms for the game's frames",
                 g_loadWaits, g_loadMs, g_loadLongestMs, g_loadSkips, g_gate.heldMs());
        g_loadWaits = g_loadSkips = 0;
        g_loadMs = g_loadLongestMs = 0;
    }
    g_tallyLoader.store(g_tally.loader, std::memory_order_relaxed);
    ReleaseSRWLockExclusive(&g_tallyLock);
}

struct Turn {
    uint32_t n = 0;    // this function's in this load (from 1)
    uint32_t all = 0;  // the waits (or the skips) since the start
    double allMs = 0, longestMs = 0;
};

// A wait (or a skip inside a DirectDraw call) counted - the log's lines by core/res_lock tell(n)
Turn turn(uint32_t loader, size_t i, bool waited, double ms) {
    AcquireSRWLockExclusive(&g_tallyLock);
    Turn t;
    t.n = reslock::count(g_tally, loader, i);
    g_tallyLoader.store(g_tally.loader, std::memory_order_relaxed);
    if (waited) {
        t.all = ++g_waits;
        g_waitMs += ms;
        if (ms > g_longestMs) g_longestMs = ms;
        ++g_loadWaits;
        g_loadMs += ms;
        if (ms > g_loadLongestMs) g_loadLongestMs = ms;
    } else {
        t.all = ++g_skips;
        ++g_loadSkips;
    }
    t.allMs = g_waitMs;
    t.longestMs = g_longestMs;
    ReleaseSRWLockExclusive(&g_tallyLock);
    return t;
}

// 3.0.28-beta.41: the loader stands before its next file while the game's thread makes its frame (core/res_lock Gate)
uintptr_t g_get = 0;
std::atomic<uint32_t> g_gameThread{0};  // of the frames' end: none known, nothing held
std::atomic<bool> g_held{false};
HANDLE g_open = nullptr;  // set: the loader goes on

double nowMs();

// The game's thread is to wait for the loader now
void holdLoader(uint32_t loader) {
    if (!g_open || GetCurrentThreadId() != g_gameThread.load(std::memory_order_relaxed)) return;
    AcquireSRWLockExclusive(&g_gateLock);
    if (g_gate.asked(loader, nowMs())) {
        ResetEvent(g_open);
        g_held.store(true, std::memory_order_release);
    }
    ReleaseSRWLockExclusive(&g_gateLock);
}

// The loader's thread before a file: holds none of the game's locks here (one taken - inside another file's reading)
void standHere(const CRITICAL_SECTION* lock) {
    const DWORD self = GetCurrentThreadId();
    if (self == g_gameThread.load(std::memory_order_relaxed) || uintptr_t(lock->OwningThread) == self ||
        Context::get().heldHere())
        return;
    AcquireSRWLockShared(&g_gateLock);
    const double left = g_gate.left(nowMs());
    ReleaseSRWLockShared(&g_gateLock);
    if (left > 0) WaitForSingleObject(g_open, DWORD(left) + 1);
}

double msSince(const LARGE_INTEGER& a, const LARGE_INTEGER& b) {
    static const double hz = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f.QuadPart > 0 ? double(f.QuadPart) : 1.0;
    }();
    return double(b.QuadPart - a.QuadPart) * 1000.0 / hz;
}

double nowMs() {
    static const LARGE_INTEGER from = [] {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        return t;
    }();
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return msSince(from, t);
}

// The game's lock for the call's time, as core/res_lock tells
class Held {
public:
    Held(uint32_t self, size_t i) {
        if (self != kResMgr) return;
        const uint32_t loaderNow = *reinterpret_cast<volatile uint32_t*>(uintptr_t(kLoader));
        noteLoader(loaderNow);
        const bool loader = loaderNow != 0;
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
            const Turn t = turn(loaderNow, i, false, 0);
            if (reslock::tell(t.n))
                LOG_INFO("resources: %s inside a DirectDraw call while the map's model loader had the cache - left "
                         "as the game does (its %u in this load; %u since the start)", g_what[i], t.n, t.all);
            return;
        }
        holdLoader(loaderNow);
        LARGE_INTEGER a{}, b{};
        QueryPerformanceCounter(&a);
        EnterCriticalSection(lock);
        QueryPerformanceCounter(&b);
        lock_ = lock;
        const double ms = msSince(a, b);
        const Turn t = turn(loaderNow, i, true, ms);
        if (reslock::tell(t.n))
            LOG_INFO("resources: %s waited %.2f ms for the map's model loader (its %u in this load; since the start %u "
                     "times, %.1f ms in all, the longest %.2f ms)", g_what[i], ms, t.n, t.all, t.allMs, t.longestMs);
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

// Get 0x5131F0: the game's own, with its own lock - the loader's stands before it while held; the game's thread finding
// the lock busy holds the loader back too
uint32_t __attribute__((thiscall)) getOne(uint32_t self, uint32_t arg) {
    if (self == kResMgr) {
        CRITICAL_SECTION* const lock = reinterpret_cast<CRITICAL_SECTION*>(uintptr_t(self + kLock));
        if (g_held.load(std::memory_order_acquire)) {
            standHere(lock);
        } else if (const uint32_t loader = *reinterpret_cast<volatile uint32_t*>(uintptr_t(kLoader));
                   loader && GetCurrentThreadId() == g_gameThread.load(std::memory_order_relaxed)) {
            if (TryEnterCriticalSection(lock)) LeaveCriticalSection(lock);
            else holdLoader(loader);
        }
    }
    return reinterpret_cast<OneFn>(g_get)(self, arg);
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
    const reslock::Fn& get = reslock::getter();
    g_open = CreateEventW(nullptr, TRUE, TRUE, nullptr);
    if (g_open) g_get = codedetour::detour(get.at, get.code, get.size, reinterpret_cast<const void*>(&getOne));
    LOG_INFO("resources: the map's model loader %s",
             g_get ? "stands back while the game's thread makes a frame that waited for it"
                   : "not held back - another build of uaRO.exe");
    LOG_INFO("resources: %u of the game's %u cache functions with no lock take its lock while a map's models load",
             unsigned(caught), unsigned(count));
}

void frameEnd() {
    g_gameThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
    if (!g_get) return;
    const bool gone = *reinterpret_cast<volatile uint32_t*>(uintptr_t(kLoader)) == 0;
    if (gone && g_tallyLoader.load(std::memory_order_relaxed)) noteLoader(0);
    if (!gone && !g_held.load(std::memory_order_relaxed)) return;
    AcquireSRWLockExclusive(&g_gateLock);
    g_gate.frameEnd(nowMs());
    if (gone) g_gate.gone();
    if (g_held.exchange(false, std::memory_order_release)) SetEvent(g_open);
    ReleaseSRWLockExclusive(&g_gateLock);
}

}  // namespace uagfx::win::resourcelock
