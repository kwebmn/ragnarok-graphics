#include "host/hang_watch.hpp"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/bridge_protocol.hpp"
#include "core/hang_policy.hpp"
#include "core/stack_scan.hpp"
#include "win/crash.hpp"
#include "win/log.hpp"

namespace uagfx::host::hangwatch {
namespace {

constexpr size_t kWords = 8192;  // the stack's top 64 KB
constexpr DWORD kEveryMs = 250;  // 3.0.22-beta.8: the tells' moments by the message (core/hang_policy)
// the images' list read again so long after the watch's start (the renderer's own libraries, DLSS's some eight
// seconds in, what a map brings), then every two minutes
constexpr uint64_t kModulesAtMs[] = {3000, 12000, 40000};
constexpr uint64_t kModulesEveryMs = 120000;
constexpr size_t kMostCalls = 20, kMostNewImages = 16;  // a log's line holds 1023 characters

HANDLE g_main = nullptr, g_thread = nullptr, g_stop = nullptr;
DWORD g_mainId = 0;
uint64_t g_stackLow = 0, g_stackTop = 0;  // the watched thread's stack, the whole of its room
// 3.0.25-beta.18 (R-5CCAWA: the watch silent through 4.5 s in one CreateTexture): the look at the thread's registers
// taken by a thread of its own - GetThreadContext waits while the thread stands inside a system call that keeps it -,
// given up after hangpolicy::kTakeMs; the look's result (the taker's, read after its answer)
HANDLE g_taker = nullptr, g_take = nullptr, g_taken = nullptr;
DWORD g_takerId = 0;
std::atomic<bool> g_takerBusy{false};
CONTEXT g_context;
size_t g_count = 0;
bool g_lookOk = false;
// 3.0.25-beta.18: what the renderer's other thread does meanwhile (DLSS's start in the background: its step), told
// with a stand
std::atomic<const char*> g_side{nullptr};
std::atomic<uint64_t> g_sideSince{0};
std::atomic<uint32_t> g_sideThread{0};
std::atomic<uint64_t> g_since{0};  // the tick its message was taken at; 0: none
std::atomic<uint32_t> g_what{0}, g_serial{0}, g_toldSerial{0};
std::atomic<int32_t> g_width{0}, g_height{0}, g_levels{0};  // 3.0.22-beta.8: a texture's creation - its size
// the watch thread's own
std::vector<stackscan::Module> g_modules;
uint64_t g_words[kWords];

bool readSelf(void*, uint64_t at, uint8_t* out, size_t size) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(at)), out, size, &got) &&
           got == size;
}

bool wordAt(uint64_t at, uint64_t& out) { return readSelf(nullptr, at, reinterpret_cast<uint8_t*>(&out), 8); }

// The process's environment block (the 64-bit TEB's word at 0x60; NtCurrentTeb's intrinsic warns in GCC)
uint64_t pebNow() {
    uint64_t peb = 0;
    asm volatile("movq %%gs:0x60, %0" : "=r"(peb));
    return peb;
}

// The loaded images, read while the watched thread moves. 3.0.25-beta.18 (R-5CCAWA: the watch silent through 4.5 s in
// one CreateTexture while DLSS started in the background): read from the loader's own list as a debugger reads it
// (the PEB's list of loaded images by ReadProcessMemory, its 64-bit layout of every Windows since XP), never by the
// loader's lock - a library's start holds that for seconds, and a watch waiting for it tells nothing
std::vector<stackscan::Module> modulesNow() {
    std::vector<stackscan::Module> now;
    uint64_t ldr = 0, link = 0;
    const uint64_t peb = pebNow();
    if (!peb || !wordAt(peb + 0x18, ldr) || !ldr) return now;
    const uint64_t head = ldr + 0x10;  // PEB_LDR_DATA's InLoadOrderModuleList
    if (!wordAt(head, link)) return now;
    for (int n = 0; link && link != head && n < 2048; ++n) {
        uint8_t e[0x68];  // LDR_DATA_TABLE_ENTRY: its links first; DllBase 0x30, SizeOfImage 0x40, BaseDllName 0x58
        if (!readSelf(nullptr, link, e, sizeof e)) break;
        uint64_t next = 0, base = 0, buffer = 0;
        uint32_t size = 0;
        uint16_t length = 0;
        std::memcpy(&next, e, 8), std::memcpy(&base, e + 0x30, 8), std::memcpy(&size, e + 0x40, 4);
        std::memcpy(&length, e + 0x58, 2), std::memcpy(&buffer, e + 0x60, 8);
        wchar_t wide[95] = {};
        char name[96] = {};
        const size_t chars = std::min<size_t>(length / 2, 95);
        if (buffer && chars && readSelf(nullptr, buffer, reinterpret_cast<uint8_t*>(wide), chars * 2))
            WideCharToMultiByte(CP_UTF8, 0, wide, int(chars), name, int(sizeof name) - 1, nullptr, nullptr);
        if (base && size) now.push_back(stackscan::Module{base, size, name});
        link = next;
    }
    return now;
}

// 3.0.25-beta.18: who holds the loader's lock (a library's start or end runs under it) - the PEB's LoaderLock (0x110),
// its owner's id (0x10), read as a debugger reads it
std::string loaderLock() {
    uint64_t lock = 0, owner = 0;
    const uint64_t peb = pebNow();
    if (!peb || !wordAt(peb + 0x110, lock) || !lock || !wordAt(lock + 0x10, owner)) return "";
    if (!owner) return "; the loader's lock free";
    if (owner == g_mainId) return "; the loader's lock held by the renderer's own thread";
    if (owner == g_sideThread.load()) return "; the loader's lock held by DLSS's start in the background";
    char out[80];
    std::snprintf(out, sizeof out, "; the loader's lock held by another thread (%llu)",
                  static_cast<unsigned long long>(owner));
    return out;
}

void readModules() {
    std::vector<stackscan::Module> now = modulesNow();
    if (!now.empty()) g_modules.swap(now);
}

bool known(uint64_t address, const std::vector<stackscan::Module>& modules) {
    for (const stackscan::Module& m : modules)
        if (address >= m.base && address - m.base < m.size) return true;
    return false;
}

// An image loaded since the list was read (the thread may stand in its very loading): by Windows' word of the
// address - no loader's list, no name
void addImageOf(uint64_t address, std::vector<stackscan::Module>& modules) {
    MEMORY_BASIC_INFORMATION at{};
    if (!VirtualQuery(reinterpret_cast<const void*>(uintptr_t(address)), &at, sizeof at) || at.Type != MEM_IMAGE ||
        !at.AllocationBase)
        return;
    const uint64_t base = uint64_t(uintptr_t(at.AllocationBase));
    uint64_t end = base;
    for (int regions = 0; regions < 64; ++regions) {
        MEMORY_BASIC_INFORMATION r{};
        if (!VirtualQuery(reinterpret_cast<const void*>(uintptr_t(end)), &r, sizeof r) ||
            r.AllocationBase != at.AllocationBase || !r.RegionSize)
            break;
        end = uint64_t(uintptr_t(r.BaseAddress)) + r.RegionSize;
    }
    if (end <= base) return;
    char name[48];
    std::snprintf(name, sizeof name, "(an image at 0x%llx)", static_cast<unsigned long long>(base));
    modules.push_back(stackscan::Module{base, end - base, name});
}

const char* nameOf(uint32_t what) {
    switch (bridge::Msg(what)) {
        case bridge::Msg::Execute: return "a frame's draws";
        case bridge::Msg::Present: return "a present";
        case bridge::Msg::Map: return "a map's name";
        case bridge::Msg::SetScale: return "the picture's size";
        case bridge::Msg::SetTarget: return "the target's size";
        case bridge::Msg::SetEffects: return "the effects' settings";
        case bridge::Msg::ReadTarget: return "a read of the picture";
        case bridge::Msg::CreateTexture: return "a texture's creation";  // 3.0.22-beta.8
        case bridge::Msg::ReleaseTexture: return "a texture's release";
        default: return what ? "another message" : "the work between messages (DLSS's start, a new map's world)";
    }
}

// 3.0.22-beta.8: the message's own words - a texture's creation with its size
std::string named(uint32_t what) {
    std::string out = nameOf(what);
    if (what == uint32_t(bridge::Msg::CreateTexture)) {
        char size[64];
        std::snprintf(size, sizeof size, " %dx%d, %d level(s)", int(g_width.load()), int(g_height.load()),
                      int(g_levels.load()));
        out += size;
    }
    return out;
}

// 3.0.25-beta.18: the thread's processor time so far (kernel and user), ms
uint64_t cpuMsOf(HANDLE thread) {
    FILETIME made{}, ended{}, kernel{}, user{};
    if (!GetThreadTimes(thread, &made, &ended, &kernel, &user)) return 0;
    const auto ticks = [](const FILETIME& f) { return (uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return (ticks(kernel) + ticks(user)) / 10000;
}

// 3.0.25-beta.18: the other thread's step, for a stand's line ("" when none)
std::string side() {
    const char* step = g_side.load();
    if (!step) return "";
    char out[200];
    std::snprintf(out, sizeof out, "; meanwhile DLSS's start in the background: %s for %.1f s", step,
                  double(GetTickCount64() - g_sideSince.load()) / 1000.0);
    return out;
}

// The look itself, on its own thread: the thread held still for the copy alone - nothing here may wait for a lock it
// could hold (no memory asked, no log line) - its registers and its stack's top, then it runs on
DWORD WINAPI taker(void*) {
    const HANDLE waits[2] = {g_take, g_stop};
    while (WaitForMultipleObjects(2, waits, FALSE, INFINITE) == WAIT_OBJECT_0) {
        CONTEXT c{};
        c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        size_t count = 0;
        bool taken = false;
        if (SuspendThread(g_main) != DWORD(-1)) {
            if (GetThreadContext(g_main, &c) && c.Rsp >= g_stackLow && c.Rsp < g_stackTop) {  // its top to its start
                count = std::min<size_t>(size_t((g_stackTop - c.Rsp) / 8), kWords);
                std::memcpy(g_words, reinterpret_cast<const void*>(uintptr_t(c.Rsp)), count * 8);
                taken = true;
            }
            ResumeThread(g_main);
        }
        g_context = c, g_count = count, g_lookOk = taken;
        SetEvent(g_taken);  // before it is free: a free taker's answer is never a late one
        g_takerBusy.store(false);
    }
    return 0;
}

// A stand told; false when the thread's look could not be had (it stands inside a system call)
bool tell(uint64_t forMs, uint32_t what, uint64_t cpuMs, uint64_t wallMs) {
    bool answered = false;
    if (g_taker && !g_takerBusy.load()) {
        ResetEvent(g_taken);
        g_takerBusy.store(true);
        SetEvent(g_take);
        answered = WaitForSingleObject(g_taken, DWORD(hangpolicy::kTakeMs)) == WAIT_OBJECT_0;
    }
    if (!answered && g_taker) {
        const bool busy = hangpolicy::insideBy(cpuMs, wallMs) == hangpolicy::Inside::Busy;
        LOG_ERROR("hang: the renderer's thread has been in one message (%s, type %u) for %.1f s - it stands inside a "
                  "system call (Windows or the graphics driver: its registers cannot be read while it is there), %s: "
                  "%.2f s of the last %.2f s on the processor%s%s",
                  named(what).c_str(), unsigned(what), double(forMs) / 1000.0, busy ? "busy there" : "waiting there",
                  double(cpuMs) / 1000.0, double(wallMs) / 1000.0, loaderLock().c_str(), side().c_str());
        return false;
    }
    const CONTEXT c = g_context;
    const size_t count = g_count;
    if (!answered || !g_lookOk) {
        LOG_ERROR("hang: the renderer's thread has been in one message (%s, type %u) for %.1f s - its stack could "
                  "not be read%s%s", named(what).c_str(), unsigned(what), double(forMs) / 1000.0,
                  loaderLock().c_str(), side().c_str());
        return true;
    }
    std::vector<stackscan::Module> modules = g_modules;
    size_t added = 0;
    if (!known(c.Rip, modules)) addImageOf(c.Rip, modules), ++added;
    for (size_t i = 0; i < count && added < kMostNewImages; ++i) {
        const uint64_t w = g_words[i];
        if (w < 0x10000 || w >= 0x7FFFFFFF0000ull || known(w, modules)) continue;
        const size_t before = modules.size();
        addImageOf(w, modules);
        if (modules.size() != before) ++added;
    }
    const std::vector<stackscan::Frame> frames =
        stackscan::scan(g_words, count, modules, readSelf, nullptr, kMostCalls);
    LOG_ERROR("hang: the renderer's thread has been in one message (%s, type %u) for %.1f s - it stands at %s; the "
              "calls on its stack, the newest first: %s%s%s",
              named(what).c_str(), unsigned(what), double(forMs) / 1000.0, stackscan::place(c.Rip, modules).c_str(),
              stackscan::calls(frames, modules).c_str(), loaderLock().c_str(), side().c_str());
    return true;
}

DWORD WINAPI watch(void*) {
    readModules();
    const uint64_t started = GetTickCount64();
    uint64_t modulesAt = started;
    size_t reads = 0;
    uint32_t serial = 0;
    size_t told = 0;
    bool dumped = false;  // 3.0.22-beta.8: the renderer's own minidump written this game
    uint32_t sampled = 0;  // 3.0.25-beta.18: the stand whose processor time was taken at its first look
    uint64_t cpuAt = 0, cpuWhen = 0;
    while (WaitForSingleObject(g_stop, kEveryMs) == WAIT_TIMEOUT) {
        const uint64_t since = g_since.load(), now = GetTickCount64();
        const uint32_t current = g_serial.load();
        if (!since || now - since < 500) {  // it moves: the images' list kept fresh
            const size_t early = sizeof kModulesAtMs / sizeof kModulesAtMs[0];
            if (reads < early ? now - started >= kModulesAtMs[reads] : now - modulesAt >= kModulesEveryMs) {
                readModules();
                modulesAt = now;
                ++reads;
            }
            continue;
        }
        if (current != serial) serial = current, told = 0;
        if (sampled != current) sampled = current, cpuAt = cpuMsOf(g_main), cpuWhen = now;
        const uint32_t what = g_what.load();
        const std::vector<uint64_t>& at = hangpolicy::tellsFor(what);
        if (told < at.size() && now - since >= at[told]) {
            g_toldSerial.store(serial);
            const uint64_t cpuNow = cpuMsOf(g_main);
            const bool looked = tell(now - since, what, cpuNow > cpuAt ? cpuNow - cpuAt : 0, now - cpuWhen);
            // 3.0.22-beta.8 (R-JW5W4N): a texture's creation standing a second - the renderer's own minidump while
            // the thread still stands there (the fast fail that may follow leaves none)
            if (hangpolicy::dumpAt(what, told, dumped)) {
                dumped = true;
                // 3.0.25-beta.18: the thread that stands inside a system call left out - its look would wait there
                if (win::writeHangDump(looked ? 0 : g_mainId, looked ? 0 : g_takerId))
                    LOG_ERROR("hang: a minidump of the renderer as its thread stands there%s - "
                              "uaro-graphics\\crash-render64.dmp", looked ? "" : " (its other threads)");
                else
                    LOG_ERROR("hang: the renderer's minidump could not be written");
            }
            ++told;
        }
    }
    return 0;
}

}  // namespace

void start() {
    if (g_thread) return;
    // the stack's room by Windows' own word (Windows 8 on; the 64-bit renderer draws by Direct3D 12)
    using LimitsFn = void(WINAPI*)(PULONG_PTR, PULONG_PTR);
    const auto limits = reinterpret_cast<LimitsFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetCurrentThreadStackLimits")));
    if (!limits) return;
    ULONG_PTR low = 0, high = 0;
    limits(&low, &high);
    if (!low || high <= low) return;
    g_stackLow = low, g_stackTop = high;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main,
                         THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0)) {
        g_main = nullptr;
        return;
    }
    win::prepareHangDump();  // 3.0.22-beta.8: dbghelp found now, not while a thread stands in the loader
    g_mainId = GetCurrentThreadId();
    g_stop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    g_take = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    g_taken = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (g_stop && g_take && g_taken) g_taker = CreateThread(nullptr, 0, taker, nullptr, 0, &g_takerId);
    g_thread = g_stop ? CreateThread(nullptr, 0, watch, nullptr, 0, nullptr) : nullptr;
    if (g_thread)
        LOG_INFO("hang watch: the renderer's thread watched - a message it stays in for over 2 s is told with where "
                 "the thread stands; a texture's creation or release from 1 s, with the renderer's minidump");
}

void busy(uint32_t what, int width, int height, int levels) {
    g_width.store(width), g_height.store(height), g_levels.store(levels);
    g_what.store(what);
    g_serial.fetch_add(1);
    g_since.store(GetTickCount64());
}

void sideStep(const char* step) {
    g_sideThread.store(step ? GetCurrentThreadId() : 0);
    g_sideSince.store(GetTickCount64());
    g_side.store(step);
}

void idle() {
    const uint64_t since = g_since.exchange(0);
    if (since && g_toldSerial.load() == g_serial.load())
        LOG_INFO("hang: the renderer's thread moved on after %.1f s (%s)",
                 double(GetTickCount64() - since) / 1000.0, nameOf(g_what.load()));
}

// 3.0.20-beta.83 (host/faults.cpp): the calling thread's own stack - read in place, no other thread held
std::string callsHere() {
    volatile uint64_t mark = 0;
    const uint64_t here = uint64_t(uintptr_t(&mark));
    // the stack's top: the end of the reservation the word lies in (its regions on up, committed, in use)
    MEMORY_BASIC_INFORMATION at{};
    if (!VirtualQuery(const_cast<const uint64_t*>(&mark), &at, sizeof at) || !at.AllocationBase)
        return "(its stack not found)";
    uint64_t top = uint64_t(uintptr_t(at.BaseAddress)) + at.RegionSize;
    for (int regions = 0; regions < 64; ++regions) {
        MEMORY_BASIC_INFORMATION r{};
        if (!VirtualQuery(reinterpret_cast<const void*>(uintptr_t(top)), &r, sizeof r) ||
            r.AllocationBase != at.AllocationBase || !r.RegionSize)
            break;
        top = uint64_t(uintptr_t(r.BaseAddress)) + r.RegionSize;
    }
    if (here >= top) return "(its stack not found)";
    const size_t count = std::min<size_t>(size_t((top - here) / 8), kWords);
    std::vector<uint64_t> words(count);
    std::memcpy(words.data(), reinterpret_cast<const void*>(uintptr_t(here)), count * 8);
    const std::vector<stackscan::Module> modules = modulesNow();
    const std::vector<stackscan::Frame> frames =
        stackscan::scan(words.data(), count, modules, readSelf, nullptr, kMostCalls);
    return stackscan::calls(frames, modules);
}

void stop() {
    if (!g_thread) return;
    SetEvent(g_stop);
    WaitForSingleObject(g_thread, 1000);  // one that waits for the log's lock is left
    CloseHandle(g_thread);
    g_thread = nullptr;
}

}  // namespace uagfx::host::hangwatch
