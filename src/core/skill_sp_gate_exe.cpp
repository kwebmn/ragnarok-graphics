#include "core/skill_sp_gate_exe.hpp"

#include <cstring>

namespace uagfx::skillgate_exe {

const Site kSites[kSiteCount] = {
    // FUN_0046e470, the bar's SendMsg 0x17 (its slots filled anew): a slot whose skill has both is a skill
    {0x46EA5D, {0x39, 0x75, 0x88}, -0x88, "the bar's slot a skill"},
    // FUN_0046e0d0: a skill's slot of the bar taken up to drag
    {0x46E252, {0x8B, 0x45, 0xE4}, -0x2C, "the bar's slot dragged"},
    // FUN_004bdae0: the skill tree's double click on a skill
    {0x4BDB5D, {0x8B, 0x45, 0xF0}, -0x20, "the skill tree's double click"},
    // FUN_004bdd90 (the skill tree's SendMsg), button 0x76: «use»
    {0x4BE1D4, {0x8B, 0x45, 0xE4}, -0x2C, "the skill tree's use"},
    // 3.0.26-beta.24 (a player 14.12: Item Appraisal could not be put on the bar): FUN_0046dae0, the bar's drop
    // (vtable + 0x2C), each kind of drag's skill looked up into ebp-0x3c
    {0x46DB8A, {0x8B, 0x45, 0xD4}, -0x3C, "the bar's drop of a skill"},
    {0x46DC83, {0x8B, 0x45, 0xD4}, -0x3C, "the bar's drop of a homunculus's skill"},
    {0x46DD84, {0x8B, 0x45, 0xD4}, -0x3C, "the bar's drop of a mercenary's skill"},
};

void patched(const Site& s, uint8_t out[3]) {
    std::memcpy(out, s.game, 3);
    out[2] = uint8_t(int8_t(int(int8_t(s.game[2])) - (kSpField - kTypeField) * 4));  // SP's dword -> type's
}

int fieldOf(const Site& s, const uint8_t code[3]) {
    const int from = int(int8_t(code[2])) - int(s.copy);
    return (code[1] & 0xC7) == 0x45 && from >= 0 && from < 32 && from % 4 == 0 ? from / 4 : -1;
}

}  // namespace uagfx::skillgate_exe
