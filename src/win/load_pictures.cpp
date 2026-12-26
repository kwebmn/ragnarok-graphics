#include "win/load_pictures.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "win/context.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

// uaRO.exe's: the windows' manager's draw (its faces filed; the driver's own before it - win/windows_draw), the
// renderer's scene of what was filed (a bool in AL: made), and what empties its lists - a scene that cannot begin
// does that and answers no (0x40D912)
using DrawFn = void(__attribute__((thiscall)) *)(uint32_t manager);
using SceneFn = bool(__attribute__((thiscall)) *)(uint32_t renderer);
using EmptyFn = void(__attribute__((thiscall)) *)(uint32_t renderer);
constexpr uint32_t kDrawCall = 0x4EAD24, kSceneCall = 0x4EAD2F, kEmpty = 0x40E220;

// The loop's bytes round the two calls in the build this knows
struct Known {
    uint32_t at;
    const char* bytes;
    size_t size;
};
const Known kKnown[] = {
    {0x4EACFD, "\x3B\xC8\x74\x49", 4},                          // cmp ecx, eax; je: the same per cent
    {0x4EAD1F, "\xB9\xD8\x7E\x72\x00\xE8", 6},                   // mov ecx, the manager; call (whoever has it now)
    {0x4EAD29, "\x8B\x0D\xD8\xE3\x6E\x00\xE8\x9C\x2B\xF2\xFF", 11},  // mov ecx, the renderer; call 0x40D8D0
    {0x4EAD34, "\x84\xC0\x74\x0D", 4},                          // test al, al; je past the flip
    {0x40D912, "\xE8\x09\x09\x00\x00\x32\xC0", 7},                // the scene that did not begin: call 0x40E220; al 0
};

DrawFn g_draw = nullptr;
SceneFn g_scene = nullptr;
bool g_drawn = true;  // this per cent's picture (the game's thread alone)

void __attribute__((thiscall)) loadingDraw(uint32_t manager) {
    g_drawn = Context::get().drawsLoadingPicture();
    if (g_drawn) g_draw(manager);
}

bool __attribute__((thiscall)) loadingScene(uint32_t renderer) {
    if (g_drawn) return g_scene(renderer);
    reinterpret_cast<EmptyFn>(uintptr_t(kEmpty))(renderer);
    Context::get().loadingPictureLeft();
    return false;
}

uint32_t targetOf(uint32_t call) {
    int32_t by = 0;
    std::memcpy(&by, reinterpret_cast<const void*>(uintptr_t(call + 1)), sizeof by);
    return call + 5 + uint32_t(by);
}

bool sendCall(uint32_t call, const void* to) {
    auto* at = reinterpret_cast<uint8_t*>(uintptr_t(call + 1));
    DWORD old = 0, unused = 0;
    if (!VirtualProtect(at, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    const int32_t by = int32_t(reinterpret_cast<uintptr_t>(to) - (uintptr_t(call) + 5));
    std::memcpy(at, &by, sizeof by);
    VirtualProtect(at, 4, old, &unused);
    FlushInstructionCache(GetCurrentProcess(), at, 4);
    return true;
}

}  // namespace

bool installLoadPictures() {
    static int done = -1;  // once: 1 hooked, 0 not
    if (done >= 0) return done == 1;
    done = 0;
    for (const Known& k : kKnown) {
        uint8_t bytes[16] = {};
        SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(k.at)), bytes, k.size,
                               &got) ||
            got != k.size || std::memcmp(bytes, k.bytes, k.size) != 0) {
            LOG_INFO("loading pictures: the game's code is not where this build of uaRO.exe has it (0x%X) - one drawn "
                     "for each per cent, as before", k.at);
            return false;
        }
    }
    g_draw = reinterpret_cast<DrawFn>(uintptr_t(targetOf(kDrawCall)));
    g_scene = reinterpret_cast<SceneFn>(uintptr_t(targetOf(kSceneCall)));
    // the scene first: with it alone each is drawn as before (g_drawn)
    if (!sendCall(kSceneCall, reinterpret_cast<const void*>(&loadingScene)) ||
        !sendCall(kDrawCall, reinterpret_cast<const void*>(&loadingDraw))) {
        LOG_INFO("loading pictures: the game's code cannot be changed (error %lu) - one drawn for each per cent, as "
                 "before", GetLastError());
        return false;
    }
    done = 1;
    LOG_INFO("loading pictures: the game draws ten a second at most, not one for each per cent (uaRO.exe 0x%X)",
             kDrawCall);
    return true;
}

}  // namespace uagfx::win
