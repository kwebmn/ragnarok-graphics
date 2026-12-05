#pragma once
#include <array>
#include <cstdint>
#include <vector>

// 3.0.24-beta.136 (R-SRDKYB and the testers' doc of 5.12 - uaRO.exe 0x4ff375 a read at 0, the chat's «You got (1).»
// just before): FUN_004ff2e0 copies an item's shown name out of the game's item table (0x74B8B8, a std::map by its
// number; the entry's name at +0x18) with strlen. An item the client knows by its picture (idnum2itemresnametable)
// but has no name for (idnum2itemdisplaynametable - 2828 of the HD client's 7885 numbers, the server's Dead Branch Box
// 12999 among them) has a null there. The game's other readers of the table take its " " (0x6B8588) for a null; this
// one never did. win/item_name_guard puts the same check in its place.
namespace uagfx::item_name_exe {

constexpr uint32_t kAt = 0x4FF36D;        // mov edi,[eax+0x18]; or ecx,-1; xor eax,eax
constexpr uint32_t kBack = 0x4FF375;      // repnz scasb - the strlen
constexpr uint32_t kFallback = 0x6B8588;  // the game's " "
constexpr std::array<uint8_t, 8> kCode = {0x8B, 0x78, 0x18, 0x83, 0xC9, 0xFF, 0x33, 0xC0};
constexpr size_t kGuardSize = 22;

// The guard's code to run at `cave`: the name; the game's " " for a null; then kCode's last two and back to kBack
std::vector<uint8_t> guard(uint32_t cave);
// What goes in kCode's place: a jump to `cave`, three nops
std::array<uint8_t, 8> jumpTo(uint32_t cave);

}  // namespace uagfx::item_name_exe
