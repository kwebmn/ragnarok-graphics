#include <cstdint>
#include <vector>

#include "core/holiday_hats.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 6): the characters with nothing on top of
// the head wear the game's Santa Hat on this client alone - the packets that tell a look changed as they come in
// (uAthena PACKETVER 7: clif.c clif_set0078 / clif_set007b, clif_changelook; char_sql/char.c mmo_char_tobuf)

namespace {
void put16(std::vector<uint8_t>& p, size_t at, uint16_t v) {
    p[at] = uint8_t(v);
    p[at + 1] = uint8_t(v >> 8);
}
void put32(std::vector<uint8_t>& p, size_t at, uint32_t v) {
    for (int k = 0; k < 4; ++k) p[at + k] = uint8_t(v >> (8 * k));
}
uint16_t get16(const std::vector<uint8_t>& p, size_t at) { return uint16_t(p[at] | p[at + 1] << 8); }

// a unit in sight: 0x022a standing (58 bytes), 0x022b come in (57), 0x022c walking (64)
std::vector<uint8_t> unit(uint16_t id, uint32_t who, uint16_t job, uint16_t top) {
    std::vector<uint8_t> p(id == 0x022c ? 64 : id == 0x022a ? 58 : 57, 0);
    put16(p, 0, id);
    put32(p, 2, who);
    put16(p, 16, job);
    put16(p, 18, 5);   // the hair
    put16(p, id == 0x022c ? 30 : 26, top);
    put16(p, id == 0x022c ? 32 : 28, 7);  // the middle: a mask, left as it is
    return p;
}
std::vector<uint8_t> look(uint32_t who, uint8_t type, uint16_t value) {  // 0x01d7
    std::vector<uint8_t> p(11, 0);
    put16(p, 0, 0x01d7);
    put32(p, 2, who);
    p[6] = type;
    put16(p, 7, value);
    return p;
}
std::vector<uint8_t> list(const std::vector<std::pair<uint16_t, uint16_t>>& chars, size_t each) {  // 0x006b
    std::vector<uint8_t> p(24 + chars.size() * each, 0);
    put16(p, 0, 0x006b);
    put16(p, 2, uint16_t(p.size()));
    for (size_t k = 0; k < chars.size(); ++k) {
        put16(p, 24 + k * each + 52, chars[k].first);
        put16(p, 24 + k * each + 66, chars[k].second);
    }
    return p;
}
}  // namespace

TEST(holiday_hats_on_players_with_nothing_on_top) {
    holiday::Outfits seen;
    for (const uint16_t id : {0x022a, 0x022b, 0x022c}) {
        const size_t top = id == 0x022c ? 30 : 26;
        std::vector<uint8_t> p = unit(id, 2000001, 7, 0);  // a knight, bare-headed
        CHECK_EQ(holiday::withHats(id, p.data(), 2048, seen), 1);
        CHECK_EQ(get16(p, top), holiday::kSantaHatView);
        CHECK_EQ(get16(p, top + 2), 7);  // the middle as it was
        CHECK_EQ(get16(p, 18), 5);
        p = unit(id, 2000001, 7, 17);  // a hat of their own: kept
        CHECK_EQ(holiday::withHats(id, p.data(), 2048, seen), 0);
        CHECK_EQ(get16(p, top), 17);
    }
    CHECK_EQ(holiday::kSantaHatView, 20);  // item 2236 Santa's_Hat's view
}

TEST(holiday_hats_only_on_players) {
    holiday::Outfits seen;
    std::vector<uint8_t> p = unit(0x022a, 110000123, 7, 0);  // an NPC in a knight's look
    CHECK_EQ(holiday::withHats(0x022a, p.data(), 2048, seen), 0);
    CHECK_EQ(get16(p, 26), 0);
    p = unit(0x022b, 2000002, 1002, 0);  // a monster's class (a disguise)
    CHECK_EQ(holiday::withHats(0x022b, p.data(), 2048, seen), 0);
    p = unit(0x022a, uint32_t(-2000003), 7, 0);  // the own disguise's unit
    CHECK_EQ(holiday::withHats(0x022a, p.data(), 2048, seen), 0);
    p = unit(0x022a, 2000004, holiday::kXmasClass, 0);  // the Christmas outfit wears its own
    CHECK_EQ(holiday::withHats(0x022a, p.data(), 2048, seen), 0);
    for (const uint16_t job : {uint16_t(0), uint16_t(25), uint16_t(4001), uint16_t(4049)}) {
        p = unit(0x022a, 2000005, job, 0);
        CHECK_EQ(holiday::withHats(0x022a, p.data(), 2048, seen), 1);
    }
    for (const uint16_t job : {uint16_t(45), uint16_t(4050), uint16_t(6001)}) {
        p = unit(0x022a, 2000005, job, 0);
        CHECK_EQ(holiday::withHats(0x022a, p.data(), 2048, seen), 0);
    }
    CHECK(holiday::hatWearer(2000000, 0));
    CHECK(!holiday::hatWearer(1999999, 0));
    CHECK(!holiday::hatWearer(100000000, 0));
    p = unit(0x022c, 2000006, 7, 0);  // cut short: as it is
    CHECK_EQ(holiday::withHats(0x022c, p.data(), 60, seen), 0);
    CHECK_EQ(get16(p, 30), 0);
}

TEST(holiday_hats_when_the_top_comes_off) {
    holiday::Outfits seen;
    std::vector<uint8_t> p = look(2000001, 4, 0);  // the top taken off
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 1);
    CHECK_EQ(get16(p, 7), holiday::kSantaHatView);
    p = look(2000001, 4, 17);  // put on: as it is
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 0);
    CHECK_EQ(get16(p, 7), 17);
    p = look(2000001, 5, 0);  // the middle: never
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 0);
    p = look(110000001, 4, 0);  // not a player's unit
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 0);
    p = look(2000007, 0, holiday::kXmasClass);  // Santa's Bag: the outfit on
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 0);
    p = look(2000007, 4, 0);
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 0);  // its own hat
    CHECK_EQ(get16(p, 7), 0);
    p = look(2000007, 0, 7);  // the outfit off
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 0);
    p = look(2000007, 4, 0);
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 1);
    std::vector<uint8_t> u = unit(0x022a, 2000008, holiday::kXmasClass, 0);  // seen in the outfit
    holiday::withHats(0x022a, u.data(), 2048, seen);
    p = look(2000008, 4, 0);
    CHECK_EQ(holiday::withHats(0x01d7, p.data(), 2048, seen), 0);
}

TEST(holiday_hats_on_the_own_characters) {
    holiday::Outfits seen;
    for (const size_t each : {size_t(106), size_t(108)}) {
        std::vector<uint8_t> p = list({{7, 0}, {4012, 17}, {0, 0}}, each);
        CHECK_EQ(holiday::withHats(0x006b, p.data(), 2048, seen), 2);
        CHECK_EQ(get16(p, 24 + 66), holiday::kSantaHatView);
        CHECK_EQ(get16(p, 24 + each + 66), 17);
        CHECK_EQ(get16(p, 24 + 2 * each + 66), holiday::kSantaHatView);
    }
    std::vector<uint8_t> p = list({}, 106);  // none
    CHECK_EQ(holiday::withHats(0x006b, p.data(), 2048, seen), 0);
    p = list({{7, 0}}, 106);
    p.resize(p.size() + 3);  // a length not of whole characters: as it is
    put16(p, 2, uint16_t(p.size()));
    CHECK_EQ(holiday::withHats(0x006b, p.data(), 2048, seen), 0);
    CHECK_EQ(get16(p, 24 + 66), 0);
    std::vector<uint8_t> made(2 + 108, 0);  // 0x006d: a character just made
    put16(made, 0, 0x006d);
    put16(made, 2 + 52, 1);
    CHECK_EQ(holiday::withHats(0x006d, made.data(), 2048, seen), 1);
    CHECK_EQ(get16(made, 2 + 66), holiday::kSantaHatView);
    std::vector<uint8_t> other(64, 0);  // another packet: untouched
    put16(other, 0, 0x0080);
    CHECK_EQ(holiday::withHats(0x0080, other.data(), 2048, seen), 0);
}
