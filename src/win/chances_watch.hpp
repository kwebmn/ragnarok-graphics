#pragma once
#include <cstddef>
#include <string>

#include "core/game_packets.hpp"

namespace uagfx::win::chancewatch {

// 3.0.25-beta.23 (RO Classic+ 7 - the owner 10.12 «1, 3,4,5,6,7,8,9», «нужно сделать так чтобы эту функцию можно
// было включать и выключать»): the chances as the deployed server counts them (core/chances), each behind its own box -
// [interface] refine_chance (the bag's, the cart's and the storage's tips, the equipment's slots), taming_chance (the
// target's card), pharmacy_chance (the making list of our choice card). The character's numbers (its base and job
// levels, the full INT, DEX, LUK, its class, Learning Potion's and Pharmacy's levels) read from the game at most twice
// a second. On the game's thread.
void setOn(bool refine, bool taming, bool pharmacy);
void packet(const packets::Event& e);  // the making list's things (0x018d)

// `refine` as the game has it (not clamped); "" while off, not refinable or not identified
std::string refineTip(int item, int refine, bool identified);    // «Заточка до +5: 60 % · невдача зламає річ»
std::string refineShort(int item, int refine, bool identified);  // «до +5: 60 %» (the equipment's slot)
// a pet-to-be's chance now (hundredths of a per cent), its HP per cent (-1 not known: full); -1 off or not a pet
int taming(int mob, int hpPercent);
// the making list's row `row` of `rows`: «шанс 87.5 %» for a Pharmacy's potion; "" off, another making or the list's
// rows not the packet's
std::string pharmacyRow(size_t row, size_t rows);

}  // namespace uagfx::win::chancewatch
