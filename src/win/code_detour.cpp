#include "win/code_detour.hpp"

#include <windows.h>

#include <cstring>

namespace uagfx::win::codedetour {
namespace {

constexpr size_t kMost = 16;  // of the game's instructions at one place

// `op` (a jump, a call) to `to` in place of `size` bytes, the rest of them nothing
bool put(uint32_t at, size_t size, uint8_t op, const void* to) {
    auto* place = reinterpret_cast<uint8_t*>(uintptr_t(at));
    uint8_t code[kMost];
    std::memset(code, 0x90, size);
    code[0] = op;
    const int32_t by = int32_t(reinterpret_cast<uintptr_t>(to) - (uintptr_t(at) + 5));
    std::memcpy(code + 1, &by, 4);
    DWORD old = 0;
    if (!VirtualProtect(place, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    std::memcpy(place, code, size);
    DWORD unused = 0;
    VirtualProtect(place, size, old, &unused);
    FlushInstructionCache(GetCurrentProcess(), place, size);
    return true;
}

}  // namespace

bool holds(uint32_t at, const uint8_t* code, size_t size) {
    uint8_t now[kMost] = {};
    SIZE_T got = 0;
    return size <= kMost &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(at)), now, size, &got) &&
           got == size && std::memcmp(now, code, size) == 0;
}

uintptr_t detour(uint32_t at, const uint8_t* code, size_t size, const void* ours) {
    if (size < 5 || !holds(at, code, size)) return 0;
    auto* t = static_cast<uint8_t*>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!t) return 0;
    std::memcpy(t, code, size);
    t[size] = 0xE9;
    const int32_t back = int32_t(uintptr_t(at) + size - (reinterpret_cast<uintptr_t>(t) + size + 5));
    std::memcpy(t + size + 1, &back, 4);
    FlushInstructionCache(GetCurrentProcess(), t, 32);
    return put(at, size, 0xE9, ours) ? reinterpret_cast<uintptr_t>(t) : 0;
}

bool callInstead(uint32_t at, const uint8_t* code, size_t size, const void* to) {
    return size >= 5 && holds(at, code, size) && put(at, size, 0xE8, to);
}

bool redirect(uint32_t call, const void* to) {
    auto* rel = reinterpret_cast<uint8_t*>(uintptr_t(call + 1));
    DWORD old = 0;
    if (!VirtualProtect(rel, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    const int32_t by = int32_t(reinterpret_cast<uintptr_t>(to) - (uintptr_t(call) + 5));
    std::memcpy(rel, &by, sizeof by);
    DWORD unused = 0;
    VirtualProtect(rel, 4, old, &unused);
    FlushInstructionCache(GetCurrentProcess(), rel, 4);
    return true;
}

bool redirect(uint32_t call, uint32_t was, const void* to) {
    uint8_t code[5] = {0xE8};
    const int32_t by = int32_t(was - (call + 5));
    std::memcpy(code + 1, &by, sizeof by);
    return holds(call, code, sizeof code) && redirect(call, to);
}

}  // namespace uagfx::win::codedetour
