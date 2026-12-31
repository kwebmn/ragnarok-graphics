#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::iteminfo {

// 3.0.29-beta.51 (the audit 31.12, task 16): a thing as the game keeps it - its ITEM_INFO, 72 bytes, the same in the
// bag, the cart, the storage, a shop's list and a window that asks which. Read in one place (win/game_item); each
// window counted these bytes by itself before.
constexpr size_t kSize = 0x48;
struct Info {
    int type = 0;                    // +0x00: its kind
    uint32_t location = 0;           // +0x04: where it can be worn
    int index = 0;                   // +0x08: its place as the packets name it
    uint32_t worn = 0;               // +0x0C: where it is worn
    int count = 0;                   // +0x10
    int price = 0;                   // +0x18
    int cards[4] = {};               // +0x1C: a forged thing's hold its maker (core/card_names)
    uint32_t digits = 0, length = 0;  // +0x30, +0x34: its number's digits, in the game's memory; how many
    bool identified = false;         // +0x3C
    int refine = 0, refineRaw = 0;   // +0x40: +1 to +20 (else 0), as the windows show it; as the game has it
};
Info of(const uint8_t raw[kSize]);

}  // namespace uagfx::iteminfo
