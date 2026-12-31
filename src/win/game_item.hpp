#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/item_info.hpp"

// 3.0.29-beta.51 (the audit 31.12, task 16): the things the game keeps, read and named in one place - thirteen windows
// and watchers had their own copy of it. On the game's thread.
namespace uagfx::win::gameitem {

struct Thing : iteminfo::Info {
    uint32_t at = 0;                    // its ITEM_INFO in the game (win/info_card opens its card by it)
    int id = 0;                         // its number; 0: not to be read
    uint8_t raw[iteminfo::kSize] = {};  // as it was read
};
bool read(uint32_t info, Thing& t);     // false: no ITEM_INFO there
std::vector<Thing> list(uint32_t at);   // one of the game's lists, in its order: a node, its ITEM_INFO 8 bytes in

// The character's lists, for list(): each 0 out of the world. The storage's is filled while it is open
constexpr uint32_t kSession = 0x771148;
constexpr uint32_t kBagList = kSession + 0xF1C, kDealList = kSession + 0xF28, kStorageList = kSession + 0xF40;
constexpr uint32_t kCartList = kSession + 0xF4C;

// 3.0.29-beta.55: the bag as a window shows it - no gear worn in it, `worn` set for the arrows worn now alone - and the
// gear worn, each thing once (core/item_info: the game keeps the two apart)
std::vector<Thing> bag();
std::vector<Thing> worn();
Thing held(uint32_t bit);  // what stands at one of the ten places, by its bit; its id 0: nothing
uint32_t arrowsNow();      // the place in the bag of the arrows worn, 0 none

// Its name as the game writes it (UTF-8), without its refine: an unidentified one's own, its cards' words, its slots -
// «Triple Critical Jur [3]». `inside`: its cards and free slots, a forged one's maker
std::string name(const Thing& t, unsigned codePage, std::string* inside = nullptr);

}  // namespace uagfx::win::gameitem
