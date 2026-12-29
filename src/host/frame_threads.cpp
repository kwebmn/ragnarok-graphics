#include "host/frame_threads.hpp"

#include <tlhelp32.h>
#include <x86intrin.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <cstring>
#include <memory>

#include "core/thread_shares.hpp"
#include "win/log.hpp"

namespace uagfx::host::framethreads {

namespace {

constexpr double kLongMs = 28.0;
constexpr int kMostLines = 300;

struct Thread {
    HANDLE handle = nullptr;
    std::string who;
    ULONG64 cycles = 0;
};

struct Watch {
    std::map<DWORD, Thread> threads;
    HANDLE game = nullptr;
    ULONGLONG listedAt = 0, toldAt = 0;
    uint64_t tsc = 0;
    LONGLONG at = 0;
    ULONG64 own = 0, gameCycles = 0, idle = 0;
    double usual = 0.0;
    int lines = 0, processors = 1;
    ~Watch() {
        for (auto& [id, t] : threads) CloseHandle(t.handle);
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

void list(Watch& w) {
    const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (s == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 e{};
    e.dwSize = sizeof e;
    const DWORD process = GetCurrentProcessId();
    for (BOOL more = Thread32First(s, &e); more; more = Thread32Next(s, &e)) {
        if (e.th32OwnerProcessID != process || w.threads.count(e.th32ThreadID)) continue;
        Thread t;
        t.handle = OpenThread(THREAD_QUERY_INFORMATION | SYNCHRONIZE, FALSE, e.th32ThreadID);
        if (!t.handle) continue;
        t.who = beganAt(t.handle);
        QueryThreadCycleTime(t.handle, &t.cycles);
        w.threads.emplace(e.th32ThreadID, std::move(t));
    }
    CloseHandle(s);
}

ULONG64 idleCycles(int processors) {
    ULONG64 each[64] = {}, sum = 0;
    ULONG bytes = ULONG(std::min(processors, 64) * int(sizeof each[0]));
    if (!QueryIdleProcessorCycleTime(&bytes, each)) return 0;
    for (ULONG k = 0; k < bytes / sizeof each[0]; ++k) sum += each[k];
    return sum;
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
    LOG_INFO("threads: a long frame's lines of who had the processor from now on");
}

void frame() {
    if (!g_watch) return;
    Watch& w = *g_watch;
    LARGE_INTEGER now, f;
    QueryPerformanceFrequency(&f);
    const double perMs = double(f.QuadPart) / 1000.0;
    const double probeUs = probe(perMs);
    QueryPerformanceCounter(&now);
    const uint64_t tsc = __rdtsc();
    const uint64_t span = tsc - w.tsc;
    threadshares::Frame out;
    out.ms = double(now.QuadPart - w.at) / perMs;
    out.processors = w.processors;
    out.probeUs = probeUs;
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
    const bool first = !w.at;
    w.at = now.QuadPart;
    w.tsc = tsc;
    const ULONGLONG ms = GetTickCount64();
    const bool isLong = out.ms >= kLongMs, plain = ms - w.toldAt >= 5000;
    if (!first && w.lines < kMostLines && (isLong || plain)) {
        ++w.lines;
        if (!isLong) w.toldAt = ms;
        LOG_INFO("threads: %s %s", isLong ? "a long frame," : "an ordinary one,", threadshares::words(out).c_str());
    }
    w.usual = w.usual > 0.0 ? w.usual + (probeUs - w.usual) * 0.01 : probeUs;
    if (ms - w.listedAt >= 700) {  // (after the frame's sums: its time falls to the next one)
        w.listedAt = ms;
        list(w);
    }
}

}  // namespace uagfx::host::framethreads
