#include "win/item_name_guard.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "core/item_name_exe.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"

namespace uagfx::win {

bool installItemNameGuard() {
    namespace ine = item_name_exe;
    static int done = -1;
    if (done >= 0) return done == 1;
    done = 0;
    uint8_t now[8] = {};
    if (!readGame(ine::kAt, now, sizeof now) || std::memcmp(now, ine::kCode.data(), sizeof now) != 0) {
        LOG_INFO("item names: the game's copy of a name is not where this build of uaRO.exe has it - left as it is");
        return false;
    }
    char fallback[2] = {};
    if (!readGame(ine::kFallback, fallback, sizeof fallback) || fallback[0] != ' ' || fallback[1] != 0) {
        LOG_INFO("item names: the game's own \" \" for a missing name is not at uaRO.exe 0x%X - left as it is",
                 ine::kFallback);
        return false;
    }
    void* cave = VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!cave) {
        LOG_INFO("item names: no memory for the guard of the game's name copy (error %lu)", GetLastError());
        return false;
    }
    const uint32_t at = uint32_t(reinterpret_cast<uintptr_t>(cave));
    const std::vector<uint8_t> code = ine::guard(at);
    std::memcpy(cave, code.data(), code.size());
    FlushInstructionCache(GetCurrentProcess(), cave, code.size());
    const auto jump = ine::jumpTo(at);
    if (!writeGame(ine::kAt, jump.data(), jump.size())) {
        LOG_INFO("item names: the game's name copy could not be guarded at uaRO.exe 0x%X", ine::kAt);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(uintptr_t(ine::kAt)), jump.size());
    LOG_INFO("item names: an item with no shown name in the client's tables is \" \" in the game's name copy (uaRO.exe "
             "0x%X), not a crash", ine::kAt);
    done = 1;
    return true;
}

}  // namespace uagfx::win
