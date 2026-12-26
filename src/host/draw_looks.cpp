#include "host/draw_looks.hpp"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "core/callers64.hpp"
#include "core/own_time.hpp"
#include "host/self_read.hpp"
#include "win/log.hpp"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace uagfx::host::drawlooks {
namespace {

constexpr size_t kWords = 8192;       // the stack's top 64 KB
constexpr size_t kMostCalls = 64;
constexpr uint64_t kToldMs = 10000;   // as the frames' spans are
constexpr uint64_t kListedMs = 1000;  // the images loaded, listed again

struct Looked {
    HANDLE thread = nullptr, stop = nullptr, timer = nullptr, watcher = nullptr;
    uint64_t low = 0, top = 0;  // its stack
    std::vector<uint64_t> words = std::vector<uint64_t>(kWords);
    ~Looked() {
        for (HANDLE h : {thread, stop, timer, watcher})
            if (h) CloseHandle(h);
    }
};
std::unique_ptr<Looked> g_looked;
std::atomic<uint32_t> g_message{0};  // 3.0.27-beta.75: a load's message under way by its number, 0 in none
std::atomic<uint32_t> g_loads{0};    // the loads over

double nowMs() {
    LARGE_INTEGER now, of;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&of);
    return double(now.QuadPart) * 1000.0 / double(of.QuadPart);
}

// Held still: no memory asked for, no lock, no line of the log till it runs on
bool look(Looked& l, CONTEXT& c, size_t& count, uint32_t& message) {
    if (SuspendThread(l.thread) == DWORD(-1)) return false;
    message = g_message.load(std::memory_order_relaxed);
    const bool taken = GetThreadContext(l.thread, &c) && c.Rsp >= l.low && c.Rsp < l.top;
    if (taken) {
        count = std::min<size_t>(size_t((l.top - c.Rsp) / 8), kWords);
        std::memcpy(l.words.data(), reinterpret_cast<const void*>(uintptr_t(c.Rsp)), count * 8);
    }
    ResumeThread(l.thread);
    return taken;
}

bool waited(const Looked& l) {  // about a millisecond; false: to stop
    LARGE_INTEGER in;
    in.QuadPart = -10000;
    const HANDLE both[2] = {l.stop, l.timer};
    if (l.timer && SetWaitableTimer(l.timer, &in, 0, nullptr, nullptr, FALSE))
        return WaitForMultipleObjects(2, both, FALSE, 50) != WAIT_OBJECT_0;
    return WaitForSingleObject(l.stop, 1) == WAIT_TIMEOUT;
}

DWORD WINAPI watch(void* looked) {
    Looked& l = *static_cast<Looked*>(looked);
    const uint64_t own = uint64_t(uintptr_t(GetModuleHandleW(nullptr)));
    callers64::Walker walker(selfread::readSelf, nullptr);
    owntime::Tally tally;
    owntime::Longest longest;
    uint32_t loads = g_loads.load(std::memory_order_relaxed);
    std::vector<stackscan::Module> images;
    int ours = -1;
    uint64_t from = GetTickCount64(), listed = 0;
    while (waited(l)) {
        const uint64_t now = GetTickCount64();
        if (now - listed >= kListedMs) {
            images = selfread::modulesNow(), listed = now, ours = -1;
            for (size_t i = 0; i < images.size(); ++i)
                if (images[i].base == own) ours = int(i);
        }
        CONTEXT c{};
        c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        size_t count = 0;
        uint32_t message = 0;
        if (look(l, c, count, message)) {
            callers64::Registers r;
            r.rip = c.Rip;
            std::memcpy(r.of, &c.Rax, sizeof r.of);  // rax to r15 lie in the instructions' order
            const std::vector<callers64::Caller> calls = walker.walk(r, l.words.data(), count, images, kMostCalls);
            tally.add(calls, images, ours);
            longest.add(message, nowMs(), calls, images, ours);
        }
        if (const uint32_t over = g_loads.load(std::memory_order_relaxed); over != loads) {
            loads = over;
            for (const std::string& line : longest.report())
                LOG_INFO("profile: the load's longest message on the renderer's thread - %s", line.c_str());
        }
        if (now - from < kToldMs) continue;
        for (const std::string& line : tally.report(double(now - from) / 1000.0))
            LOG_INFO("profile: the renderer's thread - %s", line.c_str());
        from = now;
    }
    return 0;
}

}  // namespace

void message(bool begins) {
    static uint32_t count = 0;
    g_message.store(begins ? ++count : 0, std::memory_order_relaxed);
}

void loaded() { g_loads.fetch_add(1, std::memory_order_relaxed); }

void set(bool on) {
    if (!on && g_looked) {
        SetEvent(g_looked->stop);
        WaitForSingleObject(g_looked->watcher, INFINITE);  // one more look at most, and it lets go
        g_looked.reset();
    }
    if (!on || g_looked) return;
    using LimitsFn = void(WINAPI*)(PULONG_PTR, PULONG_PTR);  // Windows 8 on, as Direct3D 12's
    const auto limits = reinterpret_cast<LimitsFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetCurrentThreadStackLimits")));
    if (!limits) return;
    std::unique_ptr<Looked> l(new Looked);
    ULONG_PTR low = 0, high = 0;
    limits(&low, &high);
    l->low = low, l->top = high;
    l->stop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    l->timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!l->stop || !DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &l->thread,
                                     THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0))
        return;
    l->watcher = CreateThread(nullptr, 0, watch, l.get(), 0, nullptr);
    if (!l->watcher) return;
    SetThreadPriority(l->watcher, THREAD_PRIORITY_ABOVE_NORMAL);  // as the game's profile
    g_looked = std::move(l);
}

}  // namespace uagfx::host::drawlooks
