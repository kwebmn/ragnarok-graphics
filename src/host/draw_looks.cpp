#include "host/draw_looks.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/callers64.hpp"
#include "core/own_time.hpp"
#include "host/self_read.hpp"
#include "win/log.hpp"
#include "win/threads.hpp"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace uagfx::host::drawlooks {
namespace {

constexpr size_t kWords = 8192;       // the stack's top 64 KB
constexpr size_t kMostCalls = 64;
constexpr uint64_t kToldMs = 10000;   // as the frames' spans are
constexpr uint64_t kListedMs = 1000;  // the images loaded, listed again
constexpr double kStandMs = 6.0;      // 3.0.28-beta.53: at one place so long in a message - a stand
constexpr int kUsual = 6;             // so many at one place: a wait of every frame's (the limit's), told no more
constexpr uint64_t kThreadsMs = 5000;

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
std::atomic<bool> g_busy{false};     // 3.0.28-beta.53: in a message, not waiting for the game's next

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

std::string told(const std::vector<callers64::Caller>& calls, const std::vector<stackscan::Module>& images,
                 size_t most) {
    std::string out;
    char s[24];
    for (size_t i = 0; i < calls.size() && i < most; ++i) {
        std::snprintf(s, sizeof s, "+0x%x", calls[i].place);
        out += (i ? " < " : "") + images[size_t(calls[i].image)].name + s;
    }
    return out;
}

// 3.0.28-beta.53 (15-20 ms of the renderer's now and then, the processor free): a stand of its thread told with what
// the program's other threads do meanwhile
class Stands {
public:
    ~Stands() { drop(); }
    void listThreads(DWORD renderers) {
        drop();
        const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (s == INVALID_HANDLE_VALUE) return;
        THREADENTRY32 e{};
        e.dwSize = sizeof e;
        for (BOOL more = Thread32First(s, &e); more; more = Thread32Next(s, &e)) {
            if (e.th32OwnerProcessID != GetCurrentProcessId() || e.th32ThreadID == GetCurrentThreadId() ||
                e.th32ThreadID == renderers)
                continue;
            constexpr DWORD kAsked = THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION;
            if (HANDLE t = OpenThread(kAsked, FALSE, e.th32ThreadID)) threads_.push_back({t, e.th32ThreadID});
        }
        CloseHandle(s);
    }
    void look(const CONTEXT& c, bool busy, const std::vector<callers64::Caller>& calls, callers64::Walker& walker,
              const std::vector<stackscan::Module>& images, int ours) {
        const double now = nowMs();
        if (busy && c.Rip == rip_ && c.Rsp == rsp_) {
            if (seen_ || now - since_ < kStandMs) return;
            seen_ = true;
            uint32_t key = 0;
            for (const callers64::Caller& one : calls)
                if (one.image == ours) {
                    key = one.place;
                    break;
                }
            if (++usual_[key] > kUsual) return;
            at_ = told(calls, images, 24);
            others(walker, images, ours);
            return;
        }
        if (!at_.empty()) {
            LOG_INFO("profile: the renderer's thread stood %.1f ms at %s", now - since_, at_.c_str());
            for (const std::string& line : others_) LOG_INFO("profile: meanwhile %s", line.c_str());
        }
        at_.clear(), others_.clear();
        rip_ = c.Rip, rsp_ = c.Rsp, since_ = now, seen_ = false;
    }

private:
    struct Thread {
        HANDLE handle;
        DWORD id;
    };
    void drop() {
        for (const Thread& t : threads_) CloseHandle(t.handle);
        threads_.clear();
    }
    void others(callers64::Walker& walker, const std::vector<stackscan::Module>& images, int ours) {
        for (const Thread& t : threads_) {
            CONTEXT c{};
            c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
            if (SuspendThread(t.handle) == DWORD(-1)) continue;
            size_t count = 0;
            if (GetThreadContext(t.handle, &c))
                for (size_t n = kWords; n >= 64 && !count; n /= 2)
                    if (selfread::readSelf(nullptr, c.Rsp, reinterpret_cast<uint8_t*>(words_.data()), n * 8)) count = n;
            ResumeThread(t.handle);
            if (!count) continue;
            callers64::Registers r;
            r.rip = c.Rip;
            std::memcpy(r.of, &c.Rax, sizeof r.of);
            const std::vector<callers64::Caller> calls = walker.walk(r, words_.data(), count, images, kMostCalls);
            size_t of = 0;  // ours beside the thread's own first function
            for (const callers64::Caller& one : calls) of += one.image == ours;
            if (of) others_.push_back("thread " + std::to_string(t.id) + ": " + told(calls, images, 14));
        }
    }
    std::vector<Thread> threads_;
    std::vector<uint64_t> words_ = std::vector<uint64_t>(kWords);
    std::map<uint32_t, int> usual_;
    std::vector<std::string> others_;
    std::string at_;
    uint64_t rip_ = 0, rsp_ = 0;
    double since_ = 0;
    bool seen_ = false;
};

DWORD WINAPI watch(void* looked) {
    Looked& l = *static_cast<Looked*>(looked);
    const uint64_t own = uint64_t(uintptr_t(GetModuleHandleW(nullptr)));
    callers64::Walker walker(selfread::readSelf, nullptr);
    owntime::Tally tally;
    owntime::Longest longest;
    uint32_t loads = g_loads.load(std::memory_order_relaxed);
    std::vector<stackscan::Module> images;
    int ours = -1;
    uint64_t from = GetTickCount64(), listed = 0, threads = 0;
    Stands stands;
    while (waited(l)) {
        const uint64_t now = GetTickCount64();
        if (now - listed >= kListedMs) {
            images = selfread::modulesNow(), listed = now, ours = -1;
            for (size_t i = 0; i < images.size(); ++i)
                if (images[i].base == own) ours = int(i);
        }
        if (now - threads >= kThreadsMs) stands.listThreads(GetThreadId(l.thread)), threads = GetTickCount64();
        CONTEXT c{};
        c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        size_t count = 0;
        uint32_t message = 0;
        const bool busy = g_busy.load(std::memory_order_relaxed);
        if (look(l, c, count, message)) {
            callers64::Registers r;
            r.rip = c.Rip;
            std::memcpy(r.of, &c.Rax, sizeof r.of);  // rax to r15 lie in the instructions' order
            const std::vector<callers64::Caller> calls = walker.walk(r, l.words.data(), count, images, kMostCalls);
            tally.add(calls, images, ours);
            longest.add(message, nowMs(), calls, images, ours);
            stands.look(c, busy, calls, walker, images, ours);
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

void busy(bool now) { g_busy.store(now, std::memory_order_relaxed); }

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
    l->watcher = win::startThread("looks file watch", watch, l.get());
    if (!l->watcher) return;
    SetThreadPriority(l->watcher, THREAD_PRIORITY_ABOVE_NORMAL);  // as the game's profile
    g_looked = std::move(l);
}

}  // namespace uagfx::host::drawlooks
