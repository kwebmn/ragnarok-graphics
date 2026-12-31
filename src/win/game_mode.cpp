#include "win/game_mode.hpp"

#include <cstring>

#include "win/game_memory.hpp"
#include "win/log.hpp"

namespace uagfx::win::gamemode {
namespace {

constexpr uint32_t kMode = 0x74B57C, kSendMsgSlot = 0x14, kSendMsg = 0x5707D0, kAskName = 0x560650;
const uint8_t kAskNameCode[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x24, 0x8B, 0x45,
                                0x08, 0x53, 0x56, 0x57, 0x85, 0xC0, 0x8B, 0xF9};
using SendFn = int(__attribute__((thiscall)) *)(uint32_t mode, int msg, int a, int b, int c);
using AskNameFn = void(__attribute__((thiscall)) *)(uint32_t mode, uint32_t id);

}  // namespace

uint32_t standing() {
    const uint32_t mode = read32(kMode);
    return mode && read32(read32(mode) + kSendMsgSlot) == kSendMsg ? mode : 0;
}

uint32_t now() { return inGameWorld() ? standing() : 0; }

int send(uint32_t mode, int msg, int a, int b, int c) {
    return reinterpret_cast<SendFn>(uintptr_t(kSendMsg))(mode, msg, a, b, c);
}

bool tell(int msg, int a, int b, int c) {
    const uint32_t mode = now();
    if (mode) send(mode, msg, a, b, c);
    return mode != 0;
}

bool askNames(const std::vector<uint32_t>& ids) {
    static const bool known = [] {
        uint8_t have[sizeof kAskNameCode] = {};
        const bool same = readGame(kAskName, have, sizeof have) && std::memcmp(have, kAskNameCode, sizeof have) == 0;
        if (!same) LOG_INFO("names: the game's name request is not where this build has it - no name asked");
        return same;
    }();
    const uint32_t mode = known ? now() : 0;
    if (!mode) return false;
    for (const uint32_t id : ids) reinterpret_cast<AskNameFn>(uintptr_t(kAskName))(mode, id);
    return true;
}

}  // namespace uagfx::win::gamemode
