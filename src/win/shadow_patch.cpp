#include "win/shadow_patch.hpp"

#include <windows.h>

#include <array>
#include <cstring>

#include "core/shadow_exe.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

volatile LONG g_none[shadow_exe::kSiteCount] = {};

// 3.0.24-beta.152 (R-SF57VE): a guard met no game mode - its place, the thread and the mode manager's bytes to the log
// (core/shadow_exe tellNoMode: the first three of a place, then by tens); its mode's table read safely: CGameMode's is
// 0x0069F388. The game leaves the manager's mode and kind as they are while its game mode runs - the line tells why
// none
void __attribute__((stdcall)) noteNoMode(uint32_t place) {
    if (place >= shadow_exe::kSiteCount) return;
    const uint32_t n = uint32_t(InterlockedIncrement(&g_none[place]));
    if (!shadow_exe::tellNoMode(n)) return;
    uint8_t m[shadow_exe::kManagerSize] = {};
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(shadow_exe::kManager)), m,
                           sizeof m, &got) ||
        got != sizeof m)
        return;
    uint32_t mode = 0, table = 0;
    std::memcpy(&mode, m + 4, 4);
    if (mode &&
        (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(mode)), &table, 4, &got) ||
         got != 4))
        table = 0;
    LOG_INFO("mode guard: %s met no game mode (%u times; thread %lu) - the mode manager: %s; its mode's table "
             "0x%08X (the game mode's 0x0069F388)",
             shadow_exe::kSites[place].what, n, GetCurrentThreadId(), shadow_exe::managerState(m).c_str(), table);
}

// 3.0.27-beta.65 (R-3CEZMV): shadow.spr with no picture of the kind its shadow asks for - how many it has of each kind
// (the vectors at +0x510 and +0x520, a pointer a picture), its beginnings and ends read safely
void __attribute__((stdcall)) noteNoShadow(uint32_t sprite) {
    static volatile LONG times = 0;
    const uint32_t n = uint32_t(InterlockedIncrement(&times));
    if (!shadow_exe::tellNoMode(n)) return;
    uint32_t v[8] = {};
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(sprite + 0x510)), v, sizeof v,
                           &got) ||
        got != sizeof v)
        return;
    LOG_ERROR("a character's shadow: shadow.spr has no picture for it - %u with the palette, %u in full colour (%u "
             "times); drawn without one",
             unsigned((v[2] - v[1]) / 4), unsigned((v[6] - v[5]) / 4), n);
}

}  // namespace

// 3.0.24-beta.31: every place of core/shadow_exe's table guarded - each only when this build's bytes are there (its
// mov and call, and the proof of its way on); one page holds the guards
bool installShadowFix() {
    static bool done = false;  // once: their calls are the guards' after it
    if (done) return true;
    const auto same = [](uint32_t at, const uint8_t* want, size_t size) {
        uint8_t got[16] = {};
        SIZE_T n = 0;
        return size <= sizeof got &&
               ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(at)), got, size, &n) &&
               n == size && std::memcmp(got, want, size) == 0;
    };
    bool ok[shadow_exe::kSiteCount] = {};
    size_t any = 0;
    for (size_t i = 0; i < shadow_exe::kSiteCount; ++i) {
        const shadow_exe::Site& s = shadow_exe::kSites[i];
        const std::array<uint8_t, 10> original = shadow_exe::originalAt(s.at);
        ok[i] = same(s.at, original.data(), original.size()) && same(s.checkAt, s.check, s.checkSize);
        if (ok[i]) ++any;
        else
            LOG_INFO("mode guard: the game's own for %s (its code is not where this build of uaRO.exe has it)",
                     s.what);
    }
    const bool frames = same(shadow_exe::kFramesAt, shadow_exe::kFramesCode, shadow_exe::kFramesProofSize) &&
                        same(shadow_exe::kWayOut, shadow_exe::kWayOutCode, shadow_exe::kWayOutSize);
    if (!any && !frames) return false;
    constexpr size_t kFramesPlace = shadow_exe::kSiteCount * 32;  // the shadow's pictures after the modes' guards
    static_assert(shadow_exe::kNotingGuardSize <= 32 && kFramesPlace + shadow_exe::kFramesGuardSize <= 4096,
                  "32 bytes a guard");
    auto* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!page) return false;
    for (size_t i = 0; i < shadow_exe::kSiteCount; ++i)
        if (ok[i]) {
            // 3.0.24-beta.152: each tells its none (noteNoMode) before its way on
            const shadow_exe::NotingGuard g = shadow_exe::guardNoting(
                shadow_exe::kSites[i].wayOut, uint8_t(i), uint32_t(reinterpret_cast<uintptr_t>(&noteNoMode)));
            std::memcpy(page + 32 * i, g.code, sizeof g.code);
        }
    const shadow_exe::FramesGuard pictures =
        shadow_exe::framesGuard(uint32_t(reinterpret_cast<uintptr_t>(&noteNoShadow)));
    std::memcpy(page + kFramesPlace, pictures.code, sizeof pictures.code);
    DWORD was = 0;
    if (!VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &was)) return false;
    for (size_t i = 0; i < shadow_exe::kSiteCount; ++i) {
        if (!ok[i]) continue;
        const shadow_exe::Site& s = shadow_exe::kSites[i];
        uint8_t call[5];
        shadow_exe::callFrom(s.at + 5, uint32_t(reinterpret_cast<uintptr_t>(page + 32 * i)), call);
        auto* site = reinterpret_cast<uint8_t*>(uintptr_t(s.at + 5));
        if (!VirtualProtect(site, sizeof call, PAGE_EXECUTE_READWRITE, &was)) continue;
        std::memcpy(site, call, sizeof call);
        DWORD unused = 0;
        VirtualProtect(site, sizeof call, was, &unused);
        FlushInstructionCache(GetCurrentProcess(), site, sizeof call);
        LOG_INFO("mode guard: %s no longer crashes the game (uaRO.exe 0x%X)", s.what, s.at + 5);
    }
    if (frames) {
        uint8_t call[shadow_exe::kFramesSize];
        shadow_exe::callOfFrames(uint32_t(reinterpret_cast<uintptr_t>(page + kFramesPlace)), call);
        auto* site = reinterpret_cast<uint8_t*>(uintptr_t(shadow_exe::kFramesAt));
        if (VirtualProtect(site, sizeof call, PAGE_EXECUTE_READWRITE, &was)) {
            std::memcpy(site, call, sizeof call);
            DWORD unused = 0;
            VirtualProtect(site, sizeof call, was, &unused);
            FlushInstructionCache(GetCurrentProcess(), site, sizeof call);
            LOG_INFO("shadow guard: a character's shadow with no picture no longer crashes the game (uaRO.exe 0x%X)",
                     shadow_exe::kFramesAt);
        }
    }
    done = true;
    return true;
}

}  // namespace uagfx::win
