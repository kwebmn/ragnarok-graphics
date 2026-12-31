#include "host/frame_threads.hpp"

#include <tlhelp32.h>
#include <x86intrin.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <map>
#include <cstring>
#include <memory>

#include "core/thread_shares.hpp"
#include "win/log.hpp"
#include "win/threads.hpp"

namespace uagfx::host::framethreads {

namespace {

constexpr double kLongMs = 24.0;
constexpr int kMostLines = 300;
constexpr double kOthersMost = 2.5;  // of the processors: past it whose they are is asked

struct Thread {
    HANDLE handle = nullptr;
    std::string who;
    ULONG64 cycles = 0;
};

struct Watch {
    std::map<DWORD, Thread> threads;
    HANDLE game = nullptr;
    ULONGLONG toldAt = 0;
    uint64_t tsc = 0;
    LONGLONG at = 0;
    ULONG64 own = 0, gameCycles = 0, idle = 0;
    LONGLONG interrupts[64] = {};  // 3.0.29-beta.3: each processor's, at the last frame
    double usual = 0.0;
    int lines = 0, processors = 1;
    // the list of threads made on one of its own: some 80 ms of the system's a time (the whole computer's gone through)
    CRITICAL_SECTION lock;
    std::map<DWORD, Thread> come;  // found since the last frame, under the lock
    HANDLE stop = CreateEventA(nullptr, TRUE, FALSE, nullptr), lister = nullptr;
    // 3.0.28-beta.50 (the renderer's thread standing 40-65 ms now and then, nothing of ours at work): the computer's
    // other programs, asked for by a frame, and a thread that only wakes - silent too, the whole computer stood
    HANDLE ask = CreateEventA(nullptr, FALSE, FALSE, nullptr), beater = nullptr;
    std::atomic<LONGLONG> silence{0};  // the counter's ticks, the longest since the last frame
    Watch() { InitializeCriticalSection(&lock); }
    ~Watch() {
        if (stop) SetEvent(stop);
        for (HANDLE h : {lister, beater})
            if (h) WaitForSingleObject(h, INFINITE), CloseHandle(h);
        for (HANDLE h : {stop, ask})
            if (h) CloseHandle(h);
        for (auto* those : {&threads, &come})
            for (auto& [id, t] : *those) CloseHandle(t.handle);
        DeleteCriticalSection(&lock);
    }
};
std::unique_ptr<Watch> g_watch;

std::string beganAt(HANDLE thread) {
    using Query = LONG(WINAPI*)(HANDLE, int, void*, ULONG, ULONG*);
    static const Query query = reinterpret_cast<Query>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread")));
    void* start = nullptr;
    constexpr int kWin32StartAddress = 9;
    if (!query || query(thread, kWin32StartAddress, &start, sizeof start, nullptr) != 0 || !start) return "?";
    if (start == reinterpret_cast<void*>(&win::threads::run)) {  // 3.0.29-beta.47: ours, all of them begin there
        char name[64];
        win::threads::nameOf(thread, name);
        if (name[0]) return std::string("\"") + name + "\"";
    }
    HMODULE module = nullptr;
    char path[MAX_PATH] = "", out[MAX_PATH + 32];
    if (!GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            static_cast<const char*>(start), &module) ||
        !GetModuleFileNameA(module, path, sizeof path))
        return "?";
    path[sizeof path - 1] = 0;
    const char* name = std::max(std::strrchr(path, '\\'), static_cast<char*>(path));
    std::snprintf(out, sizeof out, "%s+0x%llx", *name == '\\' ? name + 1 : name,
                  static_cast<unsigned long long>(static_cast<char*>(start) - reinterpret_cast<char*>(module)));
    return out;
}

DWORD WINAPI beat(void* watch) {
    Watch& w = *static_cast<Watch*>(watch);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    LARGE_INTEGER last, now;
    QueryPerformanceCounter(&last);
    while (WaitForSingleObject(w.stop, 1) == WAIT_TIMEOUT) {
        QueryPerformanceCounter(&now);
        const LONGLONG gap = now.QuadPart - last.QuadPart;
        last = now;
        LONGLONG most = w.silence.load();
        while (gap > most && !w.silence.compare_exchange_weak(most, gap)) {}
    }
    return 0;
}

// The computer's programs but this one and the game: what each has had since the last look
class Others {
public:
    explicit Others(HANDLE game) : game_(game ? GetProcessId(game) : 0) {}
    ~Others() {
        for (auto& [id, p] : programs_)
            if (p.handle) CloseHandle(p.handle);
    }
    void find(const PROCESSENTRY32& e) {
        if (!e.th32ProcessID || e.th32ProcessID == GetCurrentProcessId() || e.th32ProcessID == game_) return;
        const auto [it, fresh] = programs_.try_emplace(e.th32ProcessID);
        if (!fresh) return;
        it->second.handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
        it->second.who = e.szExeFile;
        if (it->second.handle) QueryProcessCycleTime(it->second.handle, &it->second.cycles);
    }
    std::string look() {
        LARGE_INTEGER now, f;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&f);
        const uint64_t tsc = __rdtsc();
        std::vector<threadshares::Share> shares;
        for (auto& [id, p] : programs_) {
            ULONG64 cycles = 0;
            if (!p.handle || !QueryProcessCycleTime(p.handle, &cycles)) continue;
            if (cycles > p.cycles && tsc > tsc_)
                shares.push_back({p.who, double(cycles - p.cycles) / double(tsc - tsc_)});
            p.cycles = cycles;
        }
        const double ms = double(now.QuadPart - at_) * 1000.0 / double(f.QuadPart);
        at_ = now.QuadPart;
        tsc_ = tsc;
        return threadshares::othersWords(std::move(shares), ms);
    }

private:
    struct Program {
        HANDLE handle = nullptr;
        std::string who;
        ULONG64 cycles = 0;
    };
    DWORD game_;
    std::map<DWORD, Program> programs_;
    LONGLONG at_ = 0;
    uint64_t tsc_ = 0;
};

DWORD WINAPI list(void* watch) {
    Watch& w = *static_cast<Watch*>(watch);
    const DWORD process = GetCurrentProcessId();
    std::map<DWORD, bool> known;
    Others others(w.game);
    const HANDLE wake[] = {w.stop, w.ask};
    int sweeps = 0;
    for (DWORD why = WAIT_TIMEOUT; why == WAIT_TIMEOUT || why == WAIT_OBJECT_0 + 1;
         why = WaitForMultipleObjects(2, wake, FALSE, 400)) {
        const std::string theirs = others.look();
        if (why != WAIT_TIMEOUT) {
            LOG_INFO("threads: the computer's other programs round that frame: %s", theirs.c_str());
            continue;
        }
        const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (s == INVALID_HANDLE_VALUE) continue;
        THREADENTRY32 e{};
        e.dwSize = sizeof e;
        for (BOOL more = Thread32First(s, &e); more; more = Thread32Next(s, &e)) {
            if (e.th32OwnerProcessID != process || known.count(e.th32ThreadID)) continue;
            Thread t;
            t.handle = OpenThread(THREAD_QUERY_INFORMATION | SYNCHRONIZE, FALSE, e.th32ThreadID);
            if (!t.handle) continue;
            known[e.th32ThreadID] = true;
            t.who = beganAt(t.handle);
            QueryThreadCycleTime(t.handle, &t.cycles);
            EnterCriticalSection(&w.lock);
            if (!w.come.emplace(e.th32ThreadID, t).second) CloseHandle(t.handle);
            LeaveCriticalSection(&w.lock);
        }
        CloseHandle(s);
        if (sweeps++ % 12 != 0) continue;  // a program begun is rare, the list of them dear
        const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (all == INVALID_HANDLE_VALUE) continue;
        PROCESSENTRY32 p{};
        p.dwSize = sizeof p;
        for (BOOL more = Process32First(all, &p); more; more = Process32Next(all, &p)) others.find(p);
        CloseHandle(all);
    }
    return 0;
}

ULONG64 idleCycles(int processors) {
    ULONG64 each[64] = {}, sum = 0;
    ULONG bytes = ULONG(std::min(processors, 64) * int(sizeof each[0]));
    if (!QueryIdleProcessorCycleTime(&bytes, each)) return 0;
    for (ULONG k = 0; k < bytes / sizeof each[0]; ++k) sum += each[k];
    return sum;
}

// 3.0.29-beta.3: the most of the frame a processor gave to interrupts and their calls, ms; `was` moved on
double interruptsMost(LONGLONG (&was)[64], int processors, int& on) {
    struct Times {  // SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION, 100 ns
        LARGE_INTEGER idle, kernel, user, dpc, interrupt;
        ULONG count;
    } all[64] = {};
    using Query = LONG(WINAPI*)(int, void*, ULONG, ULONG*);
    static const Query query = reinterpret_cast<Query>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation")));
    constexpr int kProcessorTimes = 8;
    const int n = std::min(processors, 64);
    if (!query || query(kProcessorTimes, all, ULONG(sizeof all[0]) * ULONG(n), nullptr) != 0) return -1.0;
    double most = -1.0;
    for (int k = 0; k < n; ++k) {
        const LONGLONG now = all[k].dpc.QuadPart + all[k].interrupt.QuadPart;
        const double ms = double(now - was[k]) / 10000.0;
        was[k] = now;
        if (ms > most) most = ms, on = k;
    }
    return most;
}

double probe(double perMs) {  // some 20 us of sums that touch no memory
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    static volatile uint64_t sink = 1;
    uint64_t v = sink;
    for (int k = 0; k < 20000; ++k) v = v * 6364136223846793005ull + 1442695040888963407ull;
    sink = v;
    QueryPerformanceCounter(&b);
    return double(b.QuadPart - a.QuadPart) * 1000.0 / perMs;
}

}  // namespace

void set(bool on, HANDLE game) {
    if (on == bool(g_watch)) return;
    g_watch.reset(on ? new Watch : nullptr);
    if (!on) return;
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    g_watch->processors = std::max(int(si.dwNumberOfProcessors), 1);
    g_watch->game = game;
    if (g_watch->stop) g_watch->lister = win::startThread("thread list", &list, g_watch.get());
    if (g_watch->stop) g_watch->beater = win::startThread("beat", &beat, g_watch.get());
    LOG_INFO("threads: a long frame's lines of who had the processor from now on");
}

void frame() {
    if (!g_watch) return;
    Watch& w = *g_watch;
    LARGE_INTEGER now, f;
    QueryPerformanceFrequency(&f);
    const double perMs = double(f.QuadPart) / 1000.0;
    const int probeOn = int(GetCurrentProcessorNumber());
    const double probeUs = probe(perMs);
    QueryPerformanceCounter(&now);
    const uint64_t tsc = __rdtsc();
    const uint64_t span = tsc - w.tsc;
    threadshares::Frame out;
    out.ms = double(now.QuadPart - w.at) / perMs;
    out.processors = w.processors;
    out.probeUs = probeUs;
    out.probeOn = probeOn;
    out.interruptMs = interruptsMost(w.interrupts, w.processors, out.interruptOn);
    out.probeUsual = w.usual;
    const auto share = [span](ULONG64 later, ULONG64& before) {
        const double cores = later > before && span ? double(later - before) / double(span) : 0.0;
        before = later;
        return cores;
    };
    ULONG64 cycles = 0;
    for (auto it = w.threads.begin(); it != w.threads.end();) {
        Thread& t = it->second;
        if (QueryThreadCycleTime(t.handle, &cycles)) out.threads.push_back({t.who, share(cycles, t.cycles)});
        if (WaitForSingleObject(t.handle, 0) == WAIT_OBJECT_0) {
            CloseHandle(t.handle);
            it = w.threads.erase(it);
        } else {
            ++it;
        }
    }
    if (QueryProcessCycleTime(GetCurrentProcess(), &cycles)) out.own = share(cycles, w.own);
    if (w.game && QueryProcessCycleTime(w.game, &cycles)) out.game = share(cycles, w.gameCycles);
    if (const ULONG64 idle = idleCycles(w.processors)) out.busy = w.processors - share(idle, w.idle);
    if (w.beater) out.beatMs = double(w.silence.exchange(0)) / perMs;
    const bool first = !w.at;
    w.at = now.QuadPart;
    w.tsc = tsc;
    const ULONGLONG ms = GetTickCount64();
    const bool isLong = out.ms >= kLongMs, plain = ms - w.toldAt >= 5000;
    if (!first && w.lines < kMostLines && (isLong || plain)) {
        ++w.lines;
        if (!isLong) w.toldAt = ms;
        LOG_INFO("threads: %s %s", isLong ? "a long frame," : "an ordinary one,", threadshares::words(out).c_str());
        if (isLong && w.ask && out.busy - std::max(out.game, 0.0) - out.own >= kOthersMost) SetEvent(w.ask);
    }
    w.usual = w.usual > 0.0 ? w.usual + (probeUs - w.usual) * 0.01 : probeUs;
    if (TryEnterCriticalSection(&w.lock)) {
        for (auto& [id, t] : w.come)
            if (!w.threads.emplace(id, t).second) CloseHandle(t.handle);
        w.come.clear();
        LeaveCriticalSection(&w.lock);
    }
}

}  // namespace uagfx::host::framethreads
