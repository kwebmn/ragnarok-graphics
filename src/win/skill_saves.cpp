#include "win/skill_saves.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "core/shadow_exe.hpp"
#include "core/skill_saves.hpp"
#include "win/exe_call.hpp"
#include "win/iat.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

// uaRO.exe's: the windows' manager writes the levels (0x4D1B00, called by the game mode's exit) and reads them back
// (0x4D18D0, called as a character is chosen), each by its name and the character's slot
using LevelsFn = void(__attribute__((thiscall)) *)(uint32_t windows);
constexpr uint32_t kSaveCall = 0x559C2C, kReadCall = 0x5A2879;
constexpr uint32_t kClosed = 0x7735E0;  // 1: the game's window is closed
const ExeBytes kKnown[] = {
    {0x559C27, "\xB9\xD8\x7E\x72\x00\xE8\xCF\x7E\xF7\xFF", 10},  // mov ecx, the manager; call 0x4D1B00
    {0x5A2874, "\xB9\xD8\x7E\x72\x00\xE8\x52\xF0\xF2\xFF", 10},  // mov ecx, the manager; call 0x4D18D0
    {0x4D1B98, "\x8B\x3D\x44\x50\x69\x00", 6},                    // RegSetValueExA by its import's slot
    {0x4D1982, "\x8B\x3D\x50\x50\x69\x00", 6},                    // RegQueryValueExA by its own
};

LevelsFn g_save = nullptr, g_read = nullptr;
decltype(&RegQueryValueExA) g_query = nullptr;
decltype(&RegSetValueExA) g_set = nullptr;

enum class Doing { Nothing, Reading, Saving, SavingAll };
Doing g_doing = Doing::Nothing;  // the game's thread's, as all here
DWORD g_thread = 0;
skillsaves::Levels g_levels;
unsigned g_held = 0, g_none = 0, g_left = 0, g_written = 0;  // of the reading or the save now

bool doing(Doing what) { return g_doing == what && GetCurrentThreadId() == g_thread; }

void begins(Doing what) {
    g_thread = GetCurrentThreadId();
    g_doing = what;
    g_held = g_none = g_left = g_written = 0;
}

uint32_t wordAt(uint32_t at) { return *reinterpret_cast<const uint32_t*>(uintptr_t(at)); }

// What the registry holds under `name` from now on; none known: written at the next way out
void note(const char* name, const uint32_t* level) {
    try {
        if (level)
            g_levels.holds(name, *level);
        else
            g_levels.lost(name);
    } catch (...) {  // no memory for it
        g_levels.clear();
    }
}

bool held(const char* name, uint32_t level) {
    try {
        return g_levels.held(name, level);
    } catch (...) {
        return false;
    }
}

LONG WINAPI queryHook(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size) {
    const LONG r = g_query(key, name, reserved, type, data, size);
    if (!doing(Doing::Reading) || !name) return r;
    uint32_t level = 0;
    const bool known = r == ERROR_SUCCESS && type && *type == REG_DWORD && data && size && *size == sizeof level;
    if (known) std::memcpy(&level, data, sizeof level);
    note(name, known ? &level : nullptr);
    ++(known ? g_held : g_none);
    return r;
}

LONG WINAPI setHook(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE* data, DWORD size) {
    const bool some = doing(Doing::Saving);
    uint32_t level = 0;
    if ((!some && !doing(Doing::SavingAll)) || !name || !data || type != REG_DWORD || size != sizeof level)
        return g_set(key, name, reserved, type, data, size);
    std::memcpy(&level, data, sizeof level);
    if (some && held(name, level)) {
        ++g_left;
        return ERROR_SUCCESS;
    }
    const LONG r = g_set(key, name, reserved, type, data, size);
    note(name, r == ERROR_SUCCESS ? &level : nullptr);
    ++g_written;
    return r;
}

// The first two ways out of either kind, and on the way to another map the later ones that wrote something
void tell(bool some, double ms) {
    static int told = 0, toldAll = 0;
    if (some) {
        if (told >= 12 || (told >= 2 && g_written == 0)) return;
        ++told;
        LOG_INFO("skills' levels: %u as the registry has them, not written again on the way to another map; %u "
                 "written; %.1f ms", g_left, g_written, ms);
    } else {
        if (++toldAll > 2) return;
        LOG_INFO("skills' levels: all %u written, the way out of the game's world; %.1f ms", g_written, ms);
    }
}

double clockMs() {
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    return double(now.QuadPart) * 1000.0 / double(f.QuadPart);
}

void __attribute__((thiscall)) saveLevels(uint32_t windows) {
    const bool some = skillsaves::toAnotherMap(wordAt(shadow_exe::kManager), wordAt(shadow_exe::kManager + 0x5C),
                                               wordAt(kClosed));
    const double from = clockMs();
    begins(some ? Doing::Saving : Doing::SavingAll);
    g_save(windows);
    g_doing = Doing::Nothing;
    tell(some, clockMs() - from);
}

void __attribute__((thiscall)) readLevels(uint32_t windows) {
    g_levels.clear();
    const double from = clockMs();
    begins(Doing::Reading);
    g_read(windows);
    g_doing = Doing::Nothing;
    static int told = 0;
    if (++told <= 2)
        LOG_INFO("skills' levels: %u read of the registry as the character enters, %u it has none of; %.1f ms", g_held,
                 g_none, clockMs() - from);
}

}  // namespace

bool installSkillSaves() {
    static int done = -1;  // once: 1 hooked, 0 not
    if (done >= 0) return done == 1;
    done = 0;
    for (const ExeBytes& k : kKnown) {
        if (!exeHas(k)) {
            LOG_INFO("skills' levels: the game's code is not where this build of uaRO.exe has it (0x%X) - all of them "
                     "written at every way out of a map, as before", k.at);
            return false;
        }
    }
    g_save = reinterpret_cast<LevelsFn>(uintptr_t(callTarget(kSaveCall)));
    g_read = reinterpret_cast<LevelsFn>(uintptr_t(callTarget(kReadCall)));
    // the reading of the values first, then the two calls: with the save's alone nothing is known, all are written
    if (!hookImport("advapi32.dll", "RegQueryValueExA", &queryHook, g_query) ||
        !hookImport("advapi32.dll", "RegSetValueExA", &setHook, g_set) ||
        !sendCall(kReadCall, reinterpret_cast<const void*>(&readLevels)) ||
        !sendCall(kSaveCall, reinterpret_cast<const void*>(&saveLevels))) {
        LOG_INFO("skills' levels: the game's code cannot be changed (error %lu) - all of them written at every way "
                 "out of a map, as before", GetLastError());
        return false;
    }
    done = 1;
    LOG_INFO("skills' levels: from map to map only the changed ones go into the registry (uaRO.exe 0x%X)", kSaveCall);
    return true;
}

}  // namespace uagfx::win
