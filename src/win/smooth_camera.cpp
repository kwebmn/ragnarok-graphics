#include "win/smooth_camera.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "core/smooth_camera.hpp"
#include "win/log.hpp"

namespace uagfx::win::smoothcamwin {
namespace {

volatile float g_share = smoothcam::kGameShare;  // the three fmuls of the game's ease read it once changed
volatile float g_follow = smoothcam::kGameShare;  // 3.0.28-beta.5: likewise the three of its place
volatile bool g_on = false, g_even = false;
bool g_installed = false, g_failed = false;
LARGE_INTEGER g_last{};
double g_ticksMs = 0.0;

// In place of the view's call of the game's ease (FUN_004fa640 at 0x4fa662: thiscall, the view in ecx): its share of
// the way for this frame by the time since the last one, then the game's own
void __attribute__((thiscall)) ease(void* view) {
    double dt = -1.0;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (g_last.QuadPart != 0 && g_ticksMs > 0.0) dt = double(now.QuadPart - g_last.QuadPart) / g_ticksMs;
    g_last = now;
    g_share = g_on ? smoothcam::share(dt) : smoothcam::kGameShare;
    g_follow = g_even ? smoothcam::followShare(dt) : smoothcam::kGameShare;
    using Ease = void(__attribute__((thiscall)) *)(void*);
    reinterpret_cast<Ease>(uintptr_t(smoothcam::kEaseFn))(view);
}

bool same(uint32_t at, const uint8_t* code, size_t size) {
    uint8_t now[8] = {};
    SIZE_T got = 0;
    return size <= sizeof now &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(at)), now, size, &got) &&
           got == size && std::memcmp(now, code, size) == 0;
}

bool put(uint32_t at, const uint8_t* code, size_t size) {
    auto* p = reinterpret_cast<uint8_t*>(uintptr_t(at));
    DWORD old = 0;
    if (!VirtualProtect(p, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    std::memcpy(p, code, size);
    DWORD unused = 0;
    VirtualProtect(p, size, old, &unused);
    FlushInstructionCache(GetCurrentProcess(), p, size);
    return true;
}

bool install() {
    const auto call = smoothcam::callTo(smoothcam::kEaseCall, smoothcam::kEaseFn);
    const auto tenth = smoothcam::fmulAt(smoothcam::kGameTenth);
    bool known = same(smoothcam::kEaseCall, call.data(), call.size());
    for (uint32_t at : smoothcam::kShareSites) known = known && same(at, tenth.data(), tenth.size());
    for (uint32_t at : smoothcam::kFollowSites) known = known && same(at, tenth.data(), tenth.size());
    if (!known) {
        LOG_INFO("smooth camera: the game's camera ease is not where this build of uaRO.exe has it - the camera stays "
                 "the game's");
        return false;
    }
    LARGE_INTEGER f{};
    QueryPerformanceFrequency(&f);
    g_ticksMs = double(f.QuadPart) / 1000.0;
    // the shares first (they read 0.1 until the call is ours: the game's own), then the call
    const auto ours = smoothcam::fmulAt(uint32_t(reinterpret_cast<uintptr_t>(&g_share)));
    const auto follow = smoothcam::fmulAt(uint32_t(reinterpret_cast<uintptr_t>(&g_follow)));
    bool changed = true;
    for (uint32_t at : smoothcam::kShareSites) changed = changed && put(at, ours.data(), ours.size());
    for (uint32_t at : smoothcam::kFollowSites) changed = changed && put(at, follow.data(), follow.size());
    if (!changed) {
        LOG_INFO("smooth camera: the game's camera ease cannot be changed (error %lu) - the camera stays the game's",
                 GetLastError());
        return false;
    }
    const auto to = smoothcam::callTo(smoothcam::kEaseCall, uint32_t(reinterpret_cast<uintptr_t>(&ease)));
    if (!put(smoothcam::kEaseCall, to.data(), to.size())) {
        LOG_INFO("smooth camera: the view's call of the ease cannot be changed (error %lu) - the camera stays the "
                 "game's", GetLastError());
        return false;
    }
    LOG_INFO("smooth camera: the game's ease (uaRO.exe 0x%X) given its share by the time - the turn, the tilt, the "
             "zoom and its following", smoothcam::kEaseFn);
    return true;
}

}  // namespace

void set(bool on, bool even) {
    if ((on || even) && !g_installed && !g_failed) {
        g_installed = install();
        g_failed = !g_installed;
    }
    if (even != g_even) {
        g_even = even;
        LOG_INFO("smooth camera: [camera] even = %d - %s", even ? 1 : 0,
                 !even         ? "it follows the character by the game's steps of 16 ms"
                 : g_installed ? "it follows the character by the time"
                               : "not here (see above): by the game's steps");
    }
    if (on == g_on) return;
    g_on = on;
    LOG_INFO("smooth camera: [camera] smooth = %d - %s", on ? 1 : 0,
             !on            ? "the game's own ease, a tenth of the way a frame"
             : g_installed ? "the turn, the tilt and the zoom glide softer, the same at any frame rate"
                           : "not here (see above): the game's own");
}

}  // namespace uagfx::win::smoothcamwin
