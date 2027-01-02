// 3.0.29-beta.51 (the audit 31.12, task 16): a thing's ITEM_INFO read in one place - each number from its own bytes,
// the refine a window shows (+1 to +20) apart from the one the game has
#include <cstring>
#include <vector>

#include "core/equip_window.hpp"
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

// 3.0.29-beta.72 (TestHD's arrows dragged onto «Набої» were not put on, the window said nothing): the login's list
// gives arrows, bullets and the like no place to be worn at, one picked up has it - known by their kind
TEST(item_info_the_arrows_go_where_arrows_go) {
    uint8_t raw[iteminfo::kSize] = {};
    for (const int type : {10, 16, 17})
        for (const uint32_t told : {0u, 0x8000u}) {
            put(raw, 0x00, uint32_t(type)), put(raw, 0x04, told);
            CHECK_EQ(iteminfo::of(raw).location, iteminfo::kArrows);
        }
    for (const int type : {0, 3, 4, 5, 6, 9, 11, 15, 18}) {  // the others as they are told
        put(raw, 0x00, uint32_t(type)), put(raw, 0x04, 0);
        CHECK_EQ(iteminfo::of(raw).location, 0u);
        put(raw, 0x04, 0x22);
        CHECK_EQ(iteminfo::of(raw).location, 0x22u);
    }
    CHECK(equipwin::fits(iteminfo::kArrows, equipwin::Ammo));
}

// 3.0.29-beta.55 (the bag's window looked for the gear worn in the bag, where the game keeps none of it): the session's
// ten places hold what is worn, one thing in each of the places it takes
TEST(item_info_the_gear_worn_each_thing_once) {
    const auto at = [](int index, uint32_t worn) {
        iteminfo::Info i;
        i.index = index, i.worn = worn;
        return i;
    };
    const iteminfo::Info none = at(0, 0), helm = at(9, 0x301), bow = at(4, 0x22), shirt = at(3, 0x10);
    const std::vector<iteminfo::Info> places{helm, bow, none, none, shirt, bow, none, none, helm, helm};
    std::vector<int> found;
    for (const iteminfo::Info& i : iteminfo::wornOnce(places)) found.push_back(i.index);
    CHECK(found == (std::vector<int>{9, 4, 3}));
    CHECK(iteminfo::wornOnce(std::vector<iteminfo::Info>{none, at(5, 0)}).empty());  // left there, not worn any more
    CHECK_EQ(places.size(), size_t(iteminfo::kWornPlaces));
}

// ... while the arrows stay in the bag, known by the place the server told last: the login list's bit is stale
TEST(item_info_the_arrows_worn_by_their_place_alone) {
    iteminfo::Info old, now;
    old.index = 12, old.worn = iteminfo::kArrows;
    now.index = 16;
    for (iteminfo::Info* i : {&old, &now}) iteminfo::wearArrows(*i, 16);
    CHECK(old.worn == 0 && now.worn == iteminfo::kArrows);
    for (iteminfo::Info* i : {&old, &now}) iteminfo::wearArrows(*i, 0);  // none worn
    CHECK(old.worn == 0 && now.worn == 0);
    iteminfo::Info free;  // a node with no place of its own is no arrow either
    iteminfo::wearArrows(free, 0);
    CHECK(free.worn == 0);
    iteminfo::Info sword;
    sword.index = 5, sword.worn = 0x2;
    iteminfo::wearArrows(sword, 16);
    CHECK(sword.worn == 0x2);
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
