#include "win/assumptio_patch.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "core/assumptio_exe.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

// Read and counted by the guards in the game's code: the switch (0 - the game's own), what they did
volatile uint8_t g_on = 0;
volatile uint32_t g_skipped = 0, g_kept = 0;
bool g_installed = false;

constexpr uint32_t kStateGuardAt = 64;  // the state block's guard on the page after the cast's
static_assert(assumptio_exe::kCastGuardSize <= kStateGuardAt && kStateGuardAt + assumptio_exe::kStateGuardSize <= 4096,
              "both guards on one page");

uint32_t addressOf(const volatile void* p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

bool bytesAre(uint32_t at, const uint8_t* want, size_t size) {
    uint8_t got[32] = {};
    SIZE_T read = 0;
    return size <= sizeof got &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(at)), got, size, &read) &&
           read == size && std::memcmp(got, want, size) == 0;
}

bool write5(uint32_t at, const uint8_t code[5]) {
    auto* site = reinterpret_cast<uint8_t*>(uintptr_t(at));
    DWORD was = 0;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &was)) return false;
    std::memcpy(site, code, 5);
    DWORD unused = 0;
    VirtualProtect(site, 5, was, &unused);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return true;
}

}  // namespace

bool installAssumptioGlowFix() {
    static int done = -1;
    if (done >= 0) return done == 1;
    done = 0;
    using namespace assumptio_exe;
    if (!bytesAre(kCastCall, kCastOriginal, sizeof kCastOriginal) ||
        !bytesAre(kRelaunchCall, kRelaunchOriginal, sizeof kRelaunchOriginal) ||
        !bytesAre(kStateBlock, kStateOriginal, sizeof kStateOriginal) ||
        !bytesAre(kStateDone, kStateDoneOriginal, sizeof kStateDoneOriginal)) {
        LOG_INFO("Assumptio: the game's own glow (its code is not where this build of uaRO.exe has it)");
        return false;
    }
    auto* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!page) return false;
    const uint32_t cast = addressOf(page), state = cast + kStateGuardAt;
    const CastGuard cg = castGuard(cast, addressOf(&g_on), addressOf(&g_skipped));
    const StateGuard sg = stateGuard(state, addressOf(&g_on), addressOf(&g_kept));
    std::memcpy(page, cg.code, sizeof cg.code);
    std::memcpy(page + kStateGuardAt, sg.code, sizeof sg.code);
    DWORD was = 0;
    if (!VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &was)) return false;
    // each change alone keeps the game whole: the guards read the switch, off until the first frame
    uint8_t code[5];
    callTo(kCastCall, cast, code);
    const bool atCast = write5(kCastCall, code);
    callTo(kRelaunchCall, cast, code);
    const bool atRelaunch = write5(kRelaunchCall, code);
    jumpTo(kStateBlock, state, code);
    const bool atState = write5(kStateBlock, code);
    if (!atCast || !atRelaunch || !atState) {
        LOG_INFO("Assumptio: the glow's guards in part (the cast %d, a map's start %d, the status %d)", atCast,
                 atRelaunch, atState);
        return false;
    }
    done = 1;
    g_installed = true;
    LOG_INFO("Assumptio: its glow kept when the status comes after the cast (a buffer NPC), one at most (uaRO.exe "
             "0x%X, 0x%X, 0x%X)",
             kCastCall, kRelaunchCall, kStateBlock);
    return true;
}

void assumptioGlowFrame(bool on) {
    if (!g_installed) return;
    g_on = on ? 1 : 0;
    static int said = -1;
    if (said != int(on)) {
        said = int(on);
        LOG_INFO("Assumptio: the glow after a buffer NPC's cast %s ([effects] fix_assumptio_glow)",
                 on ? "kept" : "as the game's");
    }
    static uint32_t keptSeen = 0, skippedSeen = 0;
    static int told = 0;
    const uint32_t kept = g_kept, skipped = g_skipped;
    if (kept == keptSeen && skipped == skippedSeen) return;
    keptSeen = kept, skippedSeen = skipped;
    if (told >= 20) return;
    ++told;
    LOG_INFO("Assumptio: a glow kept as its status came on %u time(s), a second one left out %u time(s)", kept,
             skipped);
}

}  // namespace uagfx::win
