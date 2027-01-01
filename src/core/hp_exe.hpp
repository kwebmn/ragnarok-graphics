#pragma once
#include <cstddef>
#include <cstdint>

// 3.0.29-beta.70 (R-JHCJV4: uaRO.exe+0x1828E7, a division by zero): with the server's word of the player's HP (0x00B0
// of the kind 5) the game works out which share of its most is left, twice - before it the share of the HP it knew,
// then the new one's, under a quarter it cries. The most comes in a packet of its own, and where the HP came first (a
// program between the game and the server, that sends the two the other way round) it divided by nothing and closed.
// Without the most the share is all of it. Each of the two places - idiv ecx; cmp eax, 25 - calls this instead.
namespace uagfx::hp_exe {

constexpr uint32_t kShares[] = {0x5828E7, 0x58296B};
constexpr uint8_t kShareCode[] = {0xF7, 0xF9, 0x83, 0xF8, 0x19};

}  // namespace uagfx::hp_exe

// edx:eax a hundred times the HP, ecx the most: eax the share of a hundred, the flags its comparison with 25
extern "C" void uagfx_hp_share() asm("uagfx_hp_share");
