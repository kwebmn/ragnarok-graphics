#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::win {

// 3.0.27-beta.76: a call of uaRO.exe's (E8 and its distance) sent to a function of ours - what the hooks of one call
// have in common
struct ExeBytes {
    uint32_t at;
    const char* bytes;
    size_t size;  // 16 at most
};
bool exeHas(const ExeBytes& known);            // this build of the game has them there
uint32_t callTarget(uint32_t call);            // where the call goes now: the game's function, or another hook's
bool sendCall(uint32_t call, const void* to);  // false: the code cannot be changed (GetLastError)

}  // namespace uagfx::win
