#include "win/map_start.hpp"

#include <windows.h>

#include <cstdint>

#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/profiler.hpp"

namespace uagfx::win {
namespace {

// uaRO.exe's: CGameMode's map start (the mode in ECX, the map's file name; ret 4), and its place in the vtable
using StartFn = uint32_t(__attribute__((thiscall)) *)(void* mode, const char* map);
constexpr uint32_t kSlot = 0x69F38C, kStart = 0x559030;
// 3.0.11-beta.184 (R-ANMTEJ): its exit (the vtable's fourth: the camera's slot kept, the world let go), called by the
// mode manager 0x4F6AE0 after the map's frames, before the next map's start
using ExitFn = void(__attribute__((thiscall)) *)(void* mode);
constexpr uint32_t kExitSlot = 0x69F394, kExit = 0x559B60;

volatile LONG g_starting = 0;
volatile LONG g_starts = 0;
volatile ULONGLONG g_endedAt = 0;  // 3.0.26-beta.7 (the game's thread alone writes these)
volatile LONG g_moves = 0;
volatile ULONGLONG g_movedAt = 0;
MapTimes g_times;  // 3.0.27-beta.75 (the game's thread's)

double clockMs() {
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    return double(now.QuadPart) * 1000.0 / double(f.QuadPart);
}

uint32_t __attribute__((thiscall)) mapStart(void* mode, const char* map) {
    InterlockedIncrement(&g_starts);
    InterlockedIncrement(&g_starting);
    g_times.began = clockMs();
    cameraBeforeMapStart();  // 3.0.11-beta.184: the camera as left last time into the game's slots, once
    const uint32_t result = reinterpret_cast<StartFn>(uintptr_t(kStart))(mode, map);
    InterlockedDecrement(&g_starting);
    g_endedAt = GetTickCount64();
    cameraAfterMapStart(uint32_t(reinterpret_cast<uintptr_t>(mode)));  // the map's own outdoor flag known now
    return result;
}

void __attribute__((thiscall)) mapExit(void* mode) {
    const uint32_t at = uint32_t(reinterpret_cast<uintptr_t>(mode));
    g_times.left = clockMs();
    Profiler::get().leaving(GetCurrentThreadId());
    cameraBeforeMapExit(at);  // a building held free: its flag the game's again, its camera kept with the buildings'
    reinterpret_cast<ExitFn>(uintptr_t(kExit))(mode);
    cameraAfterMapExit(at);
}

// A slot of the game mode's vtable sent to ours when it holds `was`.
bool hookSlot(uint32_t at, uint32_t was, const void* ours, const char* what) {
    uint32_t now = 0;
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(at)), &now, sizeof now, &got) ||
        got != sizeof now || now != was) {
        LOG_INFO("%s: not watched - this build of uaRO.exe has another function in its game mode's table", what);
        return false;
    }
    auto* slot = reinterpret_cast<uint32_t*>(uintptr_t(at));
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old)) {
        LOG_INFO("%s: not watched - the game mode's table cannot be changed (error %lu)", what, GetLastError());
        return false;
    }
    *slot = uint32_t(reinterpret_cast<uintptr_t>(ours));
    DWORD unused = 0;
    VirtualProtect(slot, sizeof *slot, old, &unused);
    return true;
}

}  // namespace

bool installMapStartHook() {
    static int done = -1;  // once: 1 hooked, 0 not
    if (done >= 0) return done == 1;
    done = 0;
    if (!hookSlot(kSlot, kStart, reinterpret_cast<const void*>(&mapStart), "map loads")) return false;
    done = 1;
    LOG_INFO("map loads: the game mode's map start watched (uaRO.exe 0x%X)", kStart);
    if (hookSlot(kExitSlot, kExit, reinterpret_cast<const void*>(&mapExit), "map exits"))  // 3.0.11-beta.184
        LOG_INFO("map exits: the game mode's exit watched (uaRO.exe 0x%X) - the camera's slots kept right", kExit);
    return true;
}

bool mapStarting() { return g_starting != 0; }

unsigned mapStarts() { return unsigned(g_starts); }

MapTimes mapTimes() { return g_times; }

void noteMapMove() {
    InterlockedIncrement(&g_moves);
    g_movedAt = GetTickCount64();
}

unsigned arrivals() { return unsigned(g_starts) + unsigned(g_moves); }

unsigned long long arrivedAt() { return g_endedAt > g_movedAt ? g_endedAt : g_movedAt; }

}  // namespace uagfx::win
