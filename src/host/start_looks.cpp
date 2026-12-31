#include "host/start_looks.hpp"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/pe_exports.hpp"
#include "core/stack_scan.hpp"
#include "core/thread_looks.hpp"
#include "host/self_read.hpp"
#include "win/log.hpp"
#include "win/threads.hpp"

namespace uagfx::host::startlooks {
namespace {

constexpr DWORD kEveryMs = 100;
constexpr size_t kWords = 8192;       // the stack's top 64 KB
constexpr size_t kMostCalls = 48;
constexpr uint64_t kItsOwn = 0x400;   // a place so far past an export is the export's, farther a function's of no name
constexpr size_t kTold = 6, kStood = 4, kSilences = 4;

// what the watcher and Streamline's threads write: here for the renderer's whole run, whoever comes late
struct Told {
    CRITICAL_SECTION lock;
    bool on = false;
    threadlooks::Tally looks;
    threadlooks::Silences silences;
    Told() { InitializeCriticalSection(&lock); }
};

struct Locked {
    Told& t;
    explicit Locked(Told& of) : t(of) { EnterCriticalSection(&t.lock); }
    ~Locked() { LeaveCriticalSection(&t.lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
};

Told& all() {
    static Told* const t = new Told;
    return *t;
}

struct Looked {
    HANDLE thread = nullptr, stop = nullptr, watcher = nullptr;
    uint64_t low = 0, top = 0;  // its stack
    uint64_t cpuMs = 0, readBytes = 0;  // at the last told()
    // the watcher's own
    std::vector<uint64_t> words = std::vector<uint64_t>(kWords);
    std::map<std::pair<uint64_t, std::string>, std::vector<pe::Export>> exports;  // by the image's place and name
    ~Looked() {
        for (HANDLE h : {thread, stop, watcher})
            if (h) CloseHandle(h);
    }
};
std::unique_ptr<Looked> g_looked;  // the thread's that is looked at

uint64_t readSoFar() {
    IO_COUNTERS io{};
    return GetProcessIoCounters(GetCurrentProcess(), &io) ? io.ReadTransferCount : 0;
}

threadlooks::Call named(Looked& l, const stackscan::Module& m, uint64_t rva) {
    const auto made = l.exports.try_emplace({m.base, m.name});
    std::vector<pe::Export>& of = made.first->second;
    if (made.second)
        of = pe::exportsOf([&m](uint32_t at, void* out, size_t n) {
            return at <= m.size && n <= m.size - at &&
                   selfread::readSelf(nullptr, m.base + at, static_cast<uint8_t*>(out), n);
        });
    const pe::Export* e = pe::exportAt(of, uint32_t(rva));
    return {m.name, e && rva - e->rva < kItsOwn ? e->name : std::string()};
}

// The thread's registers and its stack's top. Held still: no memory asked for, no lock, no line of the log till it
// runs on. Inside a long system call its registers are given at that call's end - all that time is that look's
bool look(Looked& l, CONTEXT& c, size_t& count) {
    if (SuspendThread(l.thread) == DWORD(-1)) return false;
    const bool taken = GetThreadContext(l.thread, &c) && c.Rsp >= l.low && c.Rsp < l.top;
    if (taken) {
        count = std::min<size_t>(size_t((l.top - c.Rsp) / 8), kWords);
        std::memcpy(l.words.data(), reinterpret_cast<const void*>(uintptr_t(c.Rsp)), count * 8);
    }
    ResumeThread(l.thread);
    return taken;
}

DWORD WINAPI watch(void* looked) {
    Looked& l = *static_cast<Looked*>(looked);
    uint64_t last = GetTickCount64();
    while (WaitForSingleObject(l.stop, kEveryMs) == WAIT_TIMEOUT) {
        const std::vector<stackscan::Module> modules = selfread::modulesNow();
        CONTEXT c{};
        c.ContextFlags = CONTEXT_CONTROL;
        size_t count = 0;
        if (!look(l, c, count)) continue;
        std::vector<threadlooks::Call> calls;
        for (const stackscan::Module& m : modules)
            if (c.Rip >= m.base && c.Rip - m.base < m.size) calls.push_back(named(l, m, c.Rip - m.base));
        for (const stackscan::Frame& f :
             stackscan::scan(l.words.data(), count, modules, selfread::readSelf, nullptr, kMostCalls))
            if (f.module >= 0) calls.push_back(named(l, modules[size_t(f.module)], f.rva));
        const uint64_t now = GetTickCount64();
        const Locked held(all());
        held.t.looks.add(calls, now - last);
        last = now;
    }
    return 0;
}

}  // namespace

void begin() {
    using LimitsFn = void(WINAPI*)(PULONG_PTR, PULONG_PTR);  // Windows 8 on, as Direct3D 12's
    const auto limits = reinterpret_cast<LimitsFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetCurrentThreadStackLimits")));
    if (!limits || g_looked) return;
    std::unique_ptr<Looked> l(new Looked);
    ULONG_PTR low = 0, high = 0;
    limits(&low, &high);
    l->low = low, l->top = high;
    l->cpuMs = selfread::cpuMsOf(GetCurrentThread()), l->readBytes = readSoFar();
    l->stop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    if (!l->stop || !DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &l->thread,
                                     THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0))
        return;
    l->watcher = win::startThread("start looks watch", watch, l.get());
    if (!l->watcher) return;
    g_looked = std::move(l);
    const Locked held(all());
    held.t.on = true, held.t.looks = {};
    held.t.silences.begin(GetTickCount64());
}

void told(const char* what) {
    if (!g_looked) return;
    threadlooks::Tally looks;
    std::string silences;
    {
        const uint64_t now = GetTickCount64();
        const Locked held(all());
        std::swap(looks, held.t.looks);
        silences = held.t.silences.longest(now, kSilences);
        held.t.silences.begin(now);
    }
    const uint64_t cpu = selfread::cpuMsOf(GetCurrentThread()), read = readSoFar();
    if (looks.looks())
        LOG_INFO("DLSS: %s - where its time went by %zu looks: %s; it stood in %s; %.1f s of it on the processor, "
                 "%.0f MB read by the renderer meanwhile", what, looks.looks(), looks.askedMost(kTold).c_str(),
                 looks.stoodMost(kStood).c_str(), double(cpu - g_looked->cpuMs) / 1000.0,
                 double(read - g_looked->readBytes) / 1048576.0);
    if (!silences.empty()) LOG_INFO("DLSS: %s - its longest silences: %s", what, silences.c_str());
    g_looked->cpuMs = cpu, g_looked->readBytes = read;
}

void end() {
    if (!g_looked) return;
    {
        const Locked held(all());
        held.t.on = false;
    }
    SetEvent(g_looked->stop);
    WaitForSingleObject(g_looked->watcher, INFINITE);  // one more look at most, and it lets go
    g_looked.reset();
}

void said(const std::string& word) {
    const uint64_t now = GetTickCount64();
    const Locked held(all());
    if (held.t.on) held.t.silences.said(now, word);
}

}  // namespace uagfx::host::startlooks
