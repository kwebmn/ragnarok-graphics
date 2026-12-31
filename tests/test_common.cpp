// The small functions every part takes (3.0.29-beta.50: they stood written out in 122 files)
#include <cmath>
#include <set>

#include "core/bytes.hpp"
#include "core/ease.hpp"
#include "core/hash64.hpp"
#include "core/text.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(common_bytes_are_read_low_first) {
    const uint8_t p[] = {0x01, 0x02, 0x03, 0xF4, 0x05};
    CHECK_EQ(bytes::rd16(p), uint16_t(0x0201));
    CHECK_EQ(bytes::rd16(p, 3), uint16_t(0x05F4));
    CHECK_EQ(bytes::rd32(p), uint32_t(0xF4030201));  // the high byte's top bit: no sign carried on
    CHECK_EQ(bytes::rd32(p, 1), uint32_t(0x05F40302));
}

TEST(common_words_trimmed_and_lower) {
    CHECK(text::trim("  a b\t\r\n") == "a b");
    CHECK(text::trim("a") == "a");
    CHECK(text::trim(" \t\r\n").empty());
    CHECK(text::trim("").empty());
    CHECK(text::lower("Data\\TEXTURE\\\xC0\xDA.BMP") == "data\\texture\\\xC0\xDA.bmp");  // a Korean name's bytes stay
}

TEST(common_ease_is_soft_at_both_ends) {
    CHECK_EQ(ease::smooth(0.0f), 0.0f);
    CHECK_EQ(ease::smooth(1.0f), 1.0f);
    CHECK_EQ(ease::smooth(0.5f), 0.5f);
    CHECK_EQ(ease::smooth(-3.0f), 0.0f);
    CHECK_EQ(ease::smooth(7.0f), 1.0f);
    CHECK(std::fabs(ease::smooth(10.0f, 20.0f, 12.5f) - 0.15625f) < 1e-6f);
    CHECK_EQ(ease::smooth(20.0f, 10.0f, 20.0f), 0.0f);  // from the larger to the smaller: the other way round
    CHECK_EQ(ease::smooth(20.0f, 10.0f, 5.0f), 1.0f);
}

TEST(common_seeds_mixed_as_splitmix64) {
    CHECK_EQ(mix64(0), uint64_t(0xE220A8397B1DCDAFull));  // the generator's own first number for the seed 0
    std::set<uint64_t> seen;
    for (uint64_t i = 0; i < 1000; ++i) seen.insert(mix64(i) & 0xFFFF);
    CHECK(seen.size() > 980);  // neighbours in a row come out far apart
}
