#include "win/actor_class_guard.hpp"

#include <cstddef>
#include <cstdint>

#include "core/actor_class.hpp"
#include "win/code_detour.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"

namespace uagfx::win::actorclassguard {
namespace {

// uaRO.exe's CGameActor::SetJob (thiscall: the figure, the class; it keeps the class at +0x20C and makes the body by
// the vtable's +0x40) and its first instructions: push ebp; mov ebp, esp; mov eax, [ebp+8]
constexpr uint32_t kSetJob = 0x54AE30;
const uint8_t kSetJobCode[] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08};
// The vtables of the figures whose body is made from the class's name: CPc (FUN_005ABAA0) and its kin (FUN_005AA840,
// FUN_005B70F0) - each one's +0x40 CPc::SetBody 0x5ABE40
constexpr uint32_t kPlayerFigures[] = {0x69F778, 0x69F604, 0x69F8F8};
// The session's names table (std::vector of char*: first, last) the name builder FUN_0062E680 reads with no bound
constexpr uint32_t kNamesFirst = 0x771148 + 0x830, kNamesLast = 0x771148 + 0x834;
constexpr uint32_t kActorId = 0x208, kActorClass = 0x20C;

using SetJobFn = uint32_t(__attribute__((thiscall)) *)(uint32_t actor, int cls);
uintptr_t g_setJob = 0;
int g_told = 0;

bool playerFigure(uint32_t actor) {
    const uint32_t table = read32(actor);
    for (uint32_t t : kPlayerFigures)
        if (table == t) return true;
    return false;
}

uint32_t __attribute__((thiscall)) setJob(uint32_t actor, int cls) {
    if (playerFigure(actor)) {
        const uint32_t first = read32(kNamesFirst), last = read32(kNamesLast);
        const size_t names = first && last > first ? (last - first) / 4 : 0;
        const int kept = actorclass::safe(cls, int(read32(actor + kActorClass)), names);
        if (kept != cls) {
            if (g_told++ < 10)
                LOG_INFO("actor class: a player's figure (id %u) sent class %d - the client has no name for it among "
                         "its %u (R-NX46YS); class %d kept", read32(actor + kActorId), cls, unsigned(names), kept);
            cls = kept;
        }
    }
    return reinterpret_cast<SetJobFn>(g_setJob)(actor, cls);
}

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    g_setJob = codedetour::detour(kSetJob, kSetJobCode, sizeof kSetJobCode, reinterpret_cast<const void*>(&setJob));
    LOG_INFO("actor class: a player's figure's class checked by the names %s",
             g_setJob ? "(caught)" : "not caught (another build of uaRO.exe)");
}

}  // namespace uagfx::win::actorclassguard
