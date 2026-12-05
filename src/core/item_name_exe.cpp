#include "core/item_name_exe.hpp"

namespace uagfx::item_name_exe {
namespace {
void put32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = uint8_t(v >> (8 * i));
}
}  // namespace

std::vector<uint8_t> guard(uint32_t cave) {
    std::vector<uint8_t> b = {
        0x8B, 0x78, 0x18,              // mov edi,[eax+0x18]   the entry's name
        0x85, 0xFF,                    // test edi,edi
        0x75, 0x05,                    // jnz +5               a name: as the game
        0xBF, 0, 0, 0, 0,              // mov edi,kFallback    none: the game's " "
        0x83, 0xC9, 0xFF,              // or ecx,-1
        0x33, 0xC0,                    // xor eax,eax
        0xE9, 0, 0, 0, 0,              // jmp kBack
    };
    put32(b.data() + 8, kFallback);
    put32(b.data() + 18, kBack - (cave + uint32_t(kGuardSize)));
    return b;
}

std::array<uint8_t, 8> jumpTo(uint32_t cave) {
    std::array<uint8_t, 8> b = {0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90};
    put32(b.data() + 1, cave - (kAt + 5));
    return b;
}

}  // namespace uagfx::item_name_exe
