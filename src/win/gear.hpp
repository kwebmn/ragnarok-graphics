#pragma once
#include <cstdint>
#include <vector>

#include "core/equip_window.hpp"
#include "core/stat_window.hpp"
#include "win/game_item.hpp"

// 3.0.29-beta.55: what the character has on and what its bag holds, read once for all who look at the two together -
// «Спорядження», the sets and their chips on the hotbar, a thing carried by the controller. On the game's thread.
namespace uagfx::win::gear {

struct Gear {
    std::vector<gameitem::Thing> bag;   // the gear worn is not in it, the arrows worn are
    std::vector<gameitem::Thing> worn;  // the gear, then those arrows
    uagfx::equipwin::Worn slots[uagfx::equipwin::kSlots];  // ... each in its slots, by its numbers alone
};
const Gear& now(uint32_t mostMs = 0);  // read again when that was longer ago
uint32_t times();                      // another: read again since
void changed();                        // something of it was asked for: the next to look reads
const gameitem::Thing* inBag(int index);

// 3.0.27-beta.84 (F203): the weapon kinds in the hands (win/stat_window: the ASPD's, the hits')
uagfx::statwin::Hands hands();

}  // namespace uagfx::win::gear
