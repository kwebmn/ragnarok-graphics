// 3.0.29-beta.51 (the audit 31.12, task 16): a thing's ITEM_INFO read in one place - each number from its own bytes,
// the refine a window shows (+1 to +20) apart from the one the game has
#include <cstring>

#include "core/item_info.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

void put(uint8_t* raw, size_t at, uint32_t v) {
    for (size_t i = 0; i < 4; ++i) raw[at + i] = uint8_t(v >> (8 * i));
}

}  // namespace

TEST(item_info_each_number_from_its_place) {
    uint8_t raw[iteminfo::kSize];
    std::memset(raw, 0xEE, sizeof raw);
    put(raw, 0x00, 5), put(raw, 0x04, 0x22), put(raw, 0x08, 17), put(raw, 0x0C, 0x8000), put(raw, 0x10, 300);
    put(raw, 0x18, 1250000), put(raw, 0x1C, 4001), put(raw, 0x20, 4002), put(raw, 0x24, 0), put(raw, 0x28, 4003);
    put(raw, 0x30, 0x1234560), put(raw, 0x34, 4), raw[0x3C] = 1, put(raw, 0x40, 7);
    const iteminfo::Info i = iteminfo::of(raw);
    CHECK(i.type == 5 && i.location == 0x22 && i.index == 17 && i.worn == 0x8000 && i.count == 300);
    CHECK(i.price == 1250000 && i.digits == 0x1234560 && i.length == 4 && i.identified);
    CHECK(i.cards[0] == 4001 && i.cards[1] == 4002 && i.cards[2] == 0 && i.cards[3] == 4003);
    CHECK(i.refine == 7 && i.refineRaw == 7);
}

TEST(item_info_a_refine_past_twenty_is_not_shown) {
    uint8_t raw[iteminfo::kSize] = {};
    put(raw, 0x40, 21);
    CHECK(iteminfo::of(raw).refine == 0 && iteminfo::of(raw).refineRaw == 21);
    put(raw, 0x40, uint32_t(-3));
    CHECK(iteminfo::of(raw).refine == 0 && iteminfo::of(raw).refineRaw == -3);
    put(raw, 0x40, 20);
    CHECK(iteminfo::of(raw).refine == 20 && !iteminfo::of(raw).identified);
}
