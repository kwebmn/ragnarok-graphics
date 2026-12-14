#include "win/skill_sp_gate_patch.hpp"

#include <windows.h>

#include <cstring>

#include "core/skill_sp_gate_exe.hpp"
#include "win/log.hpp"

namespace uagfx::win {

bool installSkillSpGateFix() {
    static bool done = false;
    if (done) return true;
    for (const skillgate_exe::Site& s : skillgate_exe::kSites) {
        uint8_t now[3] = {};
        SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(s.at)), now, sizeof now,
                               &got) ||
            got != sizeof now || std::memcmp(now, s.game, sizeof now) != 0) {
            LOG_INFO("skills at 0 SP: the game's own rule (%s is not where this build of uaRO.exe has it)", s.what);
            return false;
        }
    }
    for (const skillgate_exe::Site& s : skillgate_exe::kSites) {
        uint8_t code[3];
        skillgate_exe::patched(s, code);
        auto* site = reinterpret_cast<uint8_t*>(uintptr_t(s.at));
        DWORD was = 0;
        if (!VirtualProtect(site, sizeof code, PAGE_EXECUTE_READWRITE, &was)) {
            LOG_INFO("skills at 0 SP: %s left as the game's (its code cannot be changed, error %lu)", s.what,
                     GetLastError());
            continue;
        }
        std::memcpy(site, code, sizeof code);
        DWORD unused = 0;
        VirtualProtect(site, sizeof code, was, &unused);
        FlushInstructionCache(GetCurrentProcess(), site, sizeof code);
    }
    done = true;
    LOG_INFO("skills at 0 SP: usable from the bar and the skill tree (Item Appraisal, Prepare Potion) - the bar's "
             "slot, its drag, the tree's double click and «use» read the skill's type, not its SP (uaRO.exe 0x%X, "
             "0x%X, 0x%X, 0x%X); 3.0.26-beta.24 put on the bar too - its drop of a skill, a homunculus's, a "
             "mercenary's (0x%X, 0x%X, 0x%X)",
             skillgate_exe::kSites[0].at, skillgate_exe::kSites[1].at, skillgate_exe::kSites[2].at,
             skillgate_exe::kSites[3].at, skillgate_exe::kSites[4].at, skillgate_exe::kSites[5].at,
             skillgate_exe::kSites[6].at);
    return true;
}

}  // namespace uagfx::win
