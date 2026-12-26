#include "win/exe_call.hpp"

#include <windows.h>

#include <cstring>

namespace uagfx::win {

bool exeHas(const ExeBytes& known) {
    uint8_t bytes[16] = {};
    SIZE_T got = 0;
    return known.size <= sizeof bytes &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(known.at)), bytes,
                             known.size, &got) &&
           got == known.size && std::memcmp(bytes, known.bytes, known.size) == 0;
}

uint32_t callTarget(uint32_t call) {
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

}  // namespace uagfx::win
