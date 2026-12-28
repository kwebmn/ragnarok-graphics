#include "win/fast_clock.hpp"

#include <windows.h>
#include <x86intrin.h>

#include <atomic>
#include <cstring>

#include "core/fast_clock.hpp"
#include "win/iat.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

using CounterFn = BOOL(WINAPI*)(LARGE_INTEGER*);

// No lock: the profiler holds the game's thread anywhere, and asks the time meanwhile. A state is written into the
// next place of a ring and then shown; the ring goes round in over a second.
constexpr uint32_t kRing = 64;
CounterFn g_real = nullptr;
fastclock::State g_ring[kRing];
std::atomic<uint32_t> g_shown{0};
std::atomic<bool> g_renewing{false}, g_off{false};
uint64_t g_firstTsc = 0;
int64_t g_firstTicks = 0;
double g_perMs = 10000.0;
int g_wrong = 0;  // in a row; the renewing thread's

BOOL WINAPI counter(LARGE_INTEGER* out) {
    if (!out || g_off.load(std::memory_order_relaxed)) return g_real(out);
    const uint32_t shown = g_shown.load(std::memory_order_acquire);
    const fastclock::State s = g_ring[shown % kRing];
    std::atomic_thread_fence(std::memory_order_acquire);
    if (g_shown.load(std::memory_order_relaxed) - shown >= kRing - 1) return g_real(out);  // held that long
    const uint64_t tsc = __rdtsc();
    if (!fastclock::stale(s, tsc, g_perMs) || g_renewing.exchange(true, std::memory_order_acquire)) {
        out->QuadPart = fastclock::at(s, tsc);
        return TRUE;
    }
    const uint32_t last = g_shown.load(std::memory_order_acquire);  // another thread's renewal may have come between
    const fastclock::State was = g_ring[last % kRing];
    LARGE_INTEGER t{};
    uint64_t before = 0, now = 0;
    bool clean = false;
    for (int i = 0; i < 3 && !clean; ++i) {
        before = __rdtsc();
        g_real(&t);
        now = __rdtsc();
        clean = fastclock::clean(before, now, was.rate, g_perMs);
    }
    if (!clean) {  // the machine is that busy: the next one asks again
        g_renewing.store(false, std::memory_order_release);
        out->QuadPart = fastclock::at(was, now);
        return TRUE;
    }
    now = before + (now - before) / 2;
    const double rate = fastclock::rateOf(g_firstTsc, g_firstTicks, now, t.QuadPart);
    bool wrong = false;
    const fastclock::State n = fastclock::renew(was, now, t.QuadPart, rate, g_perMs, wrong);
    g_wrong = fastclock::wrongInRow(g_wrong, wrong);
    if (rate <= 0.0 || g_wrong >= fastclock::kMostWrong) {
        g_off = true;
    } else {
        g_ring[(last + 1) % kRing] = n;
        g_shown.store(last + 1, std::memory_order_release);
    }
    g_renewing.store(false, std::memory_order_release);
    out->QuadPart = n.ticks;
    return TRUE;
}

// This DLL's own import slot of `name`
IMAGE_THUNK_DATA* ownSlot(const char* name) {
    HMODULE own = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&counter), &own))
        return nullptr;
    auto* base = reinterpret_cast<uint8_t*>(own);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    for (auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (!d->OriginalFirstThunk) continue;
        auto* names = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const auto* n = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char*>(n->Name), name) == 0) return slots;
        }
    }
    return nullptr;
}

// Both clocks at one moment: the closest of a few tries (the start's two readings)
void both(uint64_t& tsc, LARGE_INTEGER& t) {
    uint64_t closest = ~uint64_t(0);
    for (int i = 0; i < 5; ++i) {
        LARGE_INTEGER q{};
        const uint64_t a = __rdtsc();
        QueryPerformanceCounter(&q);
        const uint64_t b = __rdtsc();
        if (b - a >= closest) continue;
        closest = b - a;
        tsc = a + (b - a) / 2;
        t = q;
    }
}

}  // namespace

void tellFastClock() {
    static bool told = false;
    if (told || !g_off.load(std::memory_order_relaxed)) return;
    told = true;
    LOG_ERROR("clock: the processor's counter went apart from Windows' clock - the driver's times by Windows' again, "
              "dear as they are here");
}

void installFastClock() {
    static bool done = false;
    if (done) return;
    done = true;
    LARGE_INTEGER f{}, from{}, to{};
    QueryPerformanceFrequency(&f);
    if (f.QuadPart <= 0) return;
    constexpr int kAsked = 64;
    QueryPerformanceCounter(&from);
    for (int i = 0; i < kAsked; ++i) QueryPerformanceCounter(&to);
    const double us = double(to.QuadPart - from.QuadPart) * 1e6 / double(f.QuadPart) / kAsked;
    if (!fastclock::slow(us)) {
        LOG_INFO("clock: a question to Windows' clock takes %.2f us", us);
        return;
    }
    // The counter's pace from two readings 30 ms apart, corrected at every renewal
    g_perMs = double(f.QuadPart) / 1000.0;
    both(g_firstTsc, from);
    g_firstTicks = from.QuadPart;
    Sleep(30);
    uint64_t tsc = 0;
    both(tsc, to);
    const double rate = fastclock::rateOf(g_firstTsc, g_firstTicks, tsc, to.QuadPart);
    g_ring[0] = fastclock::State{tsc, to.QuadPart, rate};
    void* was = nullptr;
    IMAGE_THUNK_DATA* slot = rate > 0.0 ? ownSlot("QueryPerformanceCounter") : nullptr;
    if (slot) g_real = reinterpret_cast<CounterFn>(slot->u1.Function);  // before the hook is in: asked at once
    const bool ok = slot && patchSlot(slot, reinterpret_cast<void*>(&counter), &was);
    LOG_INFO("clock: a question to Windows' clock takes %.1f us here (a virtual machine or an old timer chip) - %s", us,
             ok ? "the driver's times told by the processor's counter, put right by Windows' every 20 ms"
                : "and stays: no counter to tell them by");
}

}  // namespace uagfx::win
