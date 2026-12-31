#include <cstdint>
#include <set>
#include <string>

#include "core/hash64.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.5-beta.11 (R-455GWU): keys that differ in their high half alone - the 32-bit build's size_t keeps the low half
// of a hash: those must differ there too
TEST(hash64_spreads_the_high_half_into_the_low_one) {
    std::set<uint32_t> low;
    for (int x = -200; x < 200; ++x)
        for (int z = 0; z < 4; ++z) low.insert(uint32_t(Hash64{}(uint64_t(int64_t(x)) << 32 | uint32_t(z))));
    CHECK_EQ(int(low.size()), 1600);
    std::set<uint32_t> strips;  // a strip's key: its group in the high half, its texture's group in the low
    for (uint32_t inside = 0; inside < 500; ++inside) strips.insert(uint32_t(Hash64{}(uint64_t(inside) << 32 | 7u)));
    CHECK_EQ(int(strips.size()), 500);
}

// 3.0.29-beta.52 (the audit 31.12, task 16): one number of all that a picture is made of - each value, its place among
// the others and the words' borders count
TEST(key64_tells_each_value_and_its_place) {
    const auto key = [](auto... v) { return Key64().all(v...).value(); };
    CHECK_EQ(key(1, 2, std::string("abc")), key(1, 2, std::string("abc")));
    CHECK(key(1, 2) != key(2, 1));
    CHECK(key(0) != key(0, 0));
    CHECK(key(-1) != key(1));
    CHECK(key(1.0f) != key(1.25f));
    CHECK(key(true, false) != key(false, true));
    CHECK(key(std::string("ab"), std::string("c")) != key(std::string("a"), std::string("bc")));
    CHECK(key(std::string("eight888")) != key(std::string("eight888 and more")));
    CHECK(key(std::string("eight888x")) != key(std::string("eight888y")));  // past the eighth letter
    CHECK(key(std::string()) != key());
}
