#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::iteminfo {

// 3.0.29-beta.51 (the audit 31.12, task 16): a thing as the game keeps it - its ITEM_INFO, 72 bytes, the same in the
// bag, the cart, the storage, a shop's list and a window that asks which. Read in one place (win/game_item); each
// window counted these bytes by itself before.
constexpr size_t kSize = 0x48;
struct Info {
    int type = 0;                    // +0x00: its kind
    uint32_t location = 0;           // +0x04: where it can be worn; of the arrows kArrows always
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
// A thing's name with its refinement before it: «+8 Gakkung Bow»
inline std::string refined(int refine, const std::string& name) {
    return refine > 0 ? '+' + std::to_string(refine) + ' ' + name : name;
}

// 3.0.29-beta.55: what is worn is not in the bag's list. The session keeps the gear worn apart, in ten places by the
// bits of `worn` - a two-hander in both hands', a full helm in three; the arrows worn stay in the bag, known by their
// place alone, which the server tells (0x013c): the bit the login's list gives them stays after others are worn
constexpr int kWornPlaces = 10;
constexpr uint32_t kArrows = 0x8000;
constexpr bool isAmmo(int type) { return type == 10 || type == 16 || type == 17; }
template <class Thing>
std::vector<Thing> wornOnce(const std::vector<Thing>& places) {  // each thing worn once, in the places' order
    std::vector<Thing> out;
    for (const Thing& t : places) {
        const bool seen = std::any_of(out.begin(), out.end(), [&t](const Thing& o) { return o.index == t.index; });
        if (t.index && t.worn && !seen) out.push_back(t);
    }
    return out;
}
void wearArrows(Info& t, uint32_t place);  // the arrows' bit of a thing of the bag as it is now; `place` 0: none worn

}  // namespace uagfx::iteminfo
