#include "win/loading_ahead.hpp"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core/bytes_mark.hpp"
#include "core/loading_picture.hpp"
#include "win/exe_call.hpp"
#include "win/game_files.hpp"
#include "win/log.hpp"
#include "win/map_start.hpp"
#include "win/paths.hpp"
#include "win/threads.hpp"

namespace uagfx::win::loadingahead {
namespace {

// uaRO.exe's: a bitmap's JPEG loader (ours stands before it), the loading window's rand(), the name of an interface
// picture in the skin worn, and the operator new the bitmap's texels come from (the game frees them itself)
using LoadFn = bool(__attribute__((thiscall)) *)(uint32_t bitmap, const uint8_t* jpg, uint32_t size);
using RandFn = int(__attribute__((cdecl)) *)();
using NameFn = const char*(__attribute__((cdecl)) *)(const char* name);
using NewFn = void*(__attribute__((cdecl)) *)(size_t bytes);
constexpr uint32_t kLoadCall = 0x42B37C, kRandCall = 0x46B5D0, kNameCall = 0x46B577, kNewCall = 0x42BFEE;
// the loading window's list - std::strings of 16 bytes, their characters by a pointer at 4 -, how many of it it has
// shown, whether /loading has it throw a die, and the name it takes after the last
constexpr uint32_t kFirst = 0x74AF84, kEnd = 0x74AF88, kShown = 0x727E68, kRandom = 0x772D4C, kDefaultName = 0x6B9A4C;
constexpr uint32_t kEntry = 16, kText = 4;
constexpr uint32_t kFlag = 0x110, kWidth = 0x114, kHeight = 0x118, kTexels = 0x11C;  // a bitmap's

const ExeBytes kKnown[] = {
    {0x42B372, "\x8B\x55\x10\x8B\x45\x0C\x52\x50\x8B\xCB\xE8", 11},   // the file's size, its bytes; the bitmap; call
    {0x42BFC0, "\x89\x83\x18\x01\x00\x00\x0F\xAF\xC1\x89\x8B\x14\x01\x00\x00", 15},  // its height and its width
    {0x42BFEE, "\xE8\xE8\x52\x24\x00\x8B", 6},                          // operator new: 0x6712DB
    {0x42BFF9, "\x89\x83\x1C\x01\x00\x00", 6},                         // its texels
    {0x42C15D, "\xC7\x83\x10\x01\x00\x00\x00\x00\x00\x00\xB0\x01", 12},  // its flag; made
    {0x46B4EF, "\x8B\x0D\x84\xAF\x74\x00", 6},                         // the list's first
    {0x46B4FD, "\x8B\x35\x88\xAF\x74\x00", 6},                         //   and its end
    {0x46B505, "\xC1\xFE\x04\x38\x1D\x4C\x2D\x77\x00", 9},              //   by 16 bytes; a die or in turn
    {0x46B50E, "\x0F\x85\xB2\x00\x00\x00\x8B\x15\x68\x7E\x72\x00", 12},  // how many shown
    {0x46B52C, "\x8B\x40\x04", 3},                                      // an entry's characters
    {0x46B54E, "\xBF\x4C\x9A\x6B\x00", 5},                             // loading00.jpg by a name of its own
    {0x46B577, "\xE8\xE4\x9D\x09\x00\x83", 6},                          // the skin's name of it: 0x505360
    {0x46B5D0, "\xE8\xF0\x66\x20\x00\x99\xF7\xFE", 8},                  // rand(); its remainder of the list's count
};

constexpr ULONGLONG kStartMs = 10000;  // of the game's: its archives' tables read by then (gamefiles::warmUp)
constexpr ULONGLONG kMapMs = 2000;     // of a map's: its own reads done, as win/read_ahead
constexpr int kNone = -2;              // no picture's number (core/loading_picture: -1 the default one's)

LoadFn g_load = nullptr;
RandFn g_rand = nullptr;
NameFn g_name = nullptr;
NewFn g_new = nullptr;
bool g_on = false;
DWORD g_thread = 0;       // the game's, where frame() runs
ULONGLONG g_from = 0;     // its first frame
int g_die = -1;           // thrown for the next loading window; -1 none

struct Picture {
    int number = kNone;   // of the window's list
    std::string dir, name;
    size_t size = 0;      // the file's bytes
    uint64_t mark = 0;    //   and what they are known by
    loadingpicture::Texels texels;  // none: not to be had, not asked for again
    double ms = 0.0;
};
Picture g_next;                      // the worker's while it makes it, the game's thread's else
std::atomic<bool> g_making{false};

template <class T>
T at(uint32_t address) {
    T value;
    std::memcpy(&value, reinterpret_cast<const void*>(uintptr_t(address)), sizeof value);
    return value;
}

double clockMs() {
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    return double(now.QuadPart) * 1000.0 / double(f.QuadPart);
}

const char* shortName(const std::string& name) {  // without its folder, whose letters are not ours to write
    const size_t slash = name.rfind('\\');
    return name.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}

void readAhead(Picture& p) {
    std::vector<uint8_t> jpg;
    static gamefiles::Reader reader(p.dir);  // one for all: archives opened under a lock the game's thread takes too
    if (!reader.read("data\\texture\\" + p.name, jpg)) {
        LOG_INFO("loading picture: %s not found ahead - the game reads it itself", shortName(p.name));
    } else if (!loadingpicture::unpack(jpg.data(), jpg.size(), p.texels)) {
        LOG_INFO("loading picture: %s cannot be unpacked ahead - left to the game", shortName(p.name));
    } else {
        p.size = jpg.size();
        p.mark = bytesMark(jpg.data(), jpg.size());
    }
}

DWORD WINAPI make(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
    const double from = clockMs();
    try {
        readAhead(g_next);
    } catch (...) {  // no memory for it (the game's address space): the game's own way
        g_next.texels = loadingpicture::Texels{};
    }
    g_next.ms = clockMs() - from;
    g_making.store(false, std::memory_order_release);
    SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
    return 0;
}

// The next loading window's picture. By a die: thrown here, that window is given it (loadingDie)
int nextNumber() {
    const bool random = at<uint8_t>(kRandom) != 0;
    if (random && g_die < 0) g_die = g_rand();
    const uint32_t first = at<uint32_t>(kFirst), count = first ? (at<uint32_t>(kEnd) - first) / kEntry : 0;
    return loadingpicture::next(int(count), at<int>(kShown), random, uint32_t(g_die));
}

int __attribute__((cdecl)) loadingDie() {
    const int die = g_die;
    g_die = -1;
    return die >= 0 ? die : g_rand();
}

// The game's bitmap filled as its own loader leaves it
bool give(uint32_t bitmap, const loadingpicture::Texels& t) {
    void* texels = g_new(t.bytes());
    if (!texels) return false;
    std::memcpy(texels, t.argb.get(), t.bytes());
    const auto put = [bitmap](uint32_t field, uint32_t value) {
        std::memcpy(reinterpret_cast<void*>(uintptr_t(bitmap + field)), &value, sizeof value);
    };
    put(kFlag, 0);
    put(kWidth, uint32_t(t.width));
    put(kHeight, uint32_t(t.height));
    put(kTexels, uint32_t(reinterpret_cast<uintptr_t>(texels)));
    return true;
}

bool __attribute__((thiscall)) loadJpeg(uint32_t bitmap, const uint8_t* jpg, uint32_t size) {
    // every JPEG of the game's comes here: its size tells the others apart
    if (GetCurrentThreadId() == g_thread && !g_making.load(std::memory_order_acquire) && g_next.texels.argb &&
        size == g_next.size) {
        const double from = clockMs();
        if (bytesMark(jpg, size) == g_next.mark && give(bitmap, g_next.texels)) {
            LOG_INFO("loading picture: %s, %dx%d, was unpacked ahead in %.0f ms - handed over in %.1f",
                     shortName(g_next.name), g_next.texels.width, g_next.texels.height, g_next.ms, clockMs() - from);
            g_next = Picture{};
            return true;
        }
    }
    return g_load(bitmap, jpg, size);
}

}  // namespace

bool install() {
    static int done = -1;  // once: 1 hooked, 0 not
    if (done >= 0) return done == 1;
    done = 0;
    for (const ExeBytes& k : kKnown) {
        if (!exeHas(k)) {
            LOG_INFO("loading picture: the game's code is not where this build of uaRO.exe has it (0x%X) - unpacked "
                     "when it is shown, as before", k.at);
            return false;
        }
    }
    g_load = reinterpret_cast<LoadFn>(uintptr_t(callTarget(kLoadCall)));
    g_rand = reinterpret_cast<RandFn>(uintptr_t(callTarget(kRandCall)));
    g_name = reinterpret_cast<NameFn>(uintptr_t(callTarget(kNameCall)));
    g_new = reinterpret_cast<NewFn>(uintptr_t(callTarget(kNewCall)));
    // the die first: with it alone the window's own is thrown, as before
    if (!sendCall(kRandCall, reinterpret_cast<const void*>(&loadingDie)) ||
        !sendCall(kLoadCall, reinterpret_cast<const void*>(&loadJpeg))) {
        LOG_INFO("loading picture: the game's code cannot be changed (error %lu) - unpacked when it is shown, as "
                 "before", GetLastError());
        return false;
    }
    done = 1;
    g_on = true;
    LOG_INFO("loading picture: the next one read and unpacked while a map is played (uaRO.exe 0x%X)", kLoadCall);
    return true;
}

void frame() {
    if (!g_on || g_making.load(std::memory_order_acquire) || mapStarting()) return;
    const ULONGLONG now = GetTickCount64();
    if (!g_from) {
        g_from = now;
        g_thread = GetCurrentThreadId();
    }
    if (now - g_from < kStartMs || now - arrivedAt() < kMapMs) return;
    const int number = nextNumber();
    if (number == g_next.number) return;
    g_next = Picture{};
    g_next.number = number;
    g_next.dir = gameDir();
    const char* name = reinterpret_cast<const char*>(uintptr_t(kDefaultName));
    if (number != loadingpicture::kDefault)
        name = at<const char*>(at<uint32_t>(kFirst) + uint32_t(number) * kEntry + kText);
    if (name) g_next.name = g_name(name);
    g_making.store(true, std::memory_order_relaxed);
    if (HANDLE t = win::startThread("loading picture", &make)) {
        CloseHandle(t);
        return;
    }
    LOG_INFO("loading picture: no thread to unpack %s ahead (error %lu)", shortName(g_next.name), GetLastError());
    g_making.store(false, std::memory_order_relaxed);
}

}  // namespace uagfx::win::loadingahead
