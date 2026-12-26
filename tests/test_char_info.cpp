// 3.0.27-beta.77: a character's record in the list the character server sends (core/char_info), as the characters'
// window reads it - by the server's own layout (uAthena char_sql/char.c mmo_char_tobuf)
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core/char_info.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// mmo_char_tobuf's places, each with a number of its own
std::vector<uint8_t> record(const std::string& name) {
    std::vector<uint8_t> b(charinfo::kSize, 0xEE);  // what is not read must not get in the way
    const auto w = [&](size_t at, unsigned v) { b[at] = uint8_t(v), b[at + 1] = uint8_t(v >> 8); };
    const auto l = [&](size_t at, uint32_t v) { w(at, v & 0xFFFF), w(at + 2, v >> 16); };
    l(16, 70);          // the job level
    l(28, 0x04000090);  // the options: a cart, a falcon
    w(42, 12345), w(44, 23456);  // HP, its most
    w(46, 345), w(48, 4567);     // SP, its most
    w(52, 4011);                 // the job
    w(54, 13);                   // the hair
    w(56, 6);                    // the weapon's kind
    w(58, 99);                   // the level
    w(62, 214), w(64, 3), w(66, 890), w(68, 2121);  // the low headgear, the shield, the top one, the middle one
    w(70, 8), w(72, 5);                              // the hair's colour, the clothes'
    std::memset(b.data() + 74, 0, 24);
    std::memcpy(b.data() + 74, name.data(), name.size());
    for (size_t i = 0; i < 6; ++i) b[98 + i] = uint8_t(91 + i);  // STR AGI VIT INT DEX LUK
    return b;
}

}  // namespace

TEST(char_info_reads_the_servers_record) {
    const std::vector<uint8_t> b = record("Tester");
    const charinfo::Info i = charinfo::read(b.data());
    CHECK_EQ(i.name, std::string("Tester"));
    CHECK_EQ(i.job, 4011);
    CHECK_EQ(i.level, 99);
    CHECK_EQ(i.jobLevel, 70);
    CHECK_EQ(i.hp, 12345);
    CHECK_EQ(i.maxHp, 23456);
    CHECK_EQ(i.sp, 345);
    CHECK_EQ(i.maxSp, 4567);
    for (int k = 0; k < 6; ++k) CHECK_EQ(i.stats[k], 91 + k);
    CHECK_EQ(i.hair, 13);
    CHECK_EQ(i.hairColour, 8);
    CHECK_EQ(i.clothes, 5);
    CHECK_EQ(i.low, 214);
    CHECK_EQ(i.top, 890);
    CHECK_EQ(i.middle, 2121);
    CHECK_EQ(i.options, 0x04000090u);
}

// A name of all its 24 bytes has no zero after it; an empty one - no character
TEST(char_info_the_names_ends) {
    const std::string full = "abcdefghijklmnopqrstuvwx";
    CHECK_EQ(charinfo::read(record(full).data()).name, full);
    CHECK(charinfo::read(record("").data()).name.empty());
}
