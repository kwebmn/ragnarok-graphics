// 3.0.27-beta.74 (F179): bytes as a number, to tell a picture's from the last one's - core/bytes_mark.
#include "core/bytes_mark.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <vector>

#include "test.hpp"

using uagfx::bytesMark;

namespace {

std::vector<uint8_t> some(size_t n) {  // no run of it repeated
    std::vector<uint8_t> v(n);
    uint32_t x = 0x12345u;
    for (uint8_t& b : v) x = x * 1664525u + 1013904223u, b = uint8_t(x >> 24);
    return v;
}

}  // namespace

TEST(bytes_mark_the_same_bytes_the_same_mark) {
    for (const int count : {0, 1, 7, 8, 31, 32, 33, 4000}) {
        const size_t n = size_t(count);
        const std::vector<uint8_t> a = some(n);
        std::vector<uint8_t> shifted(n + 3);  // from an odd address as well
        std::copy(a.begin(), a.end(), shifted.begin() + 3);
        CHECK_EQ(bytesMark(a.data(), n), bytesMark(shifted.data() + 3, n));
    }
}

TEST(bytes_mark_any_bit_changed_is_seen) {
    for (const size_t n : {size_t(5), size_t(40), size_t(163)}) {  // the last bytes past the eights too
        std::vector<uint8_t> a = some(n);
        std::set<uint64_t> seen{bytesMark(a.data(), n)};
        for (size_t i = 0; i < n; ++i)
            for (int bit = 0; bit < 8; ++bit) {
                a[i] = uint8_t(a[i] ^ (1u << bit));
                seen.insert(bytesMark(a.data(), n));
                a[i] = uint8_t(a[i] ^ (1u << bit));
            }
        CHECK_EQ(seen.size(), n * 8 + 1);
    }
}

TEST(bytes_mark_a_few_bits_changed_at_once_hide_nothing) {  // the signs of two numbers beside each other, and one more
    std::vector<uint8_t> a = some(72);
    const uint64_t was = bytesMark(a.data(), a.size());
    const auto turn = [&](int word, int bit) {
        a[size_t(word * 8 + bit / 8)] = uint8_t(a[size_t(word * 8 + bit / 8)] ^ (1u << bit % 8));
    };
    int hidden = 0;
    // one or two bits of a word, one of another
    const auto look = [&](int words, int one, int two, int other, int third) {
        for (int back = 0; back < 2; ++back) {
            turn(words, one), turn(other, third);
            if (two != one) turn(words, two);
            if (back == 0) hidden += bytesMark(a.data(), a.size()) == was ? 1 : 0;
        }
    };
    for (const int next : {1, 4})  // the word after it, the one four on
        for (int one = 0; one < 64; ++one)
            for (int two = 0; two <= one; ++two)
                for (int third = 0; third < 64; ++third) look(0, one, two, next, third), look(next, one, two, 0, third);
    CHECK_EQ(hidden, 0);
}

TEST(bytes_mark_their_order_and_number_count) {
    std::vector<uint8_t> a = some(96);
    const uint64_t was = bytesMark(a.data(), a.size());
    std::vector<uint8_t> b = a;
    std::swap_ranges(b.begin(), b.begin() + 32, b.begin() + 32);  // two rows of a vertex's size changed about
    CHECK(bytesMark(b.data(), b.size()) != was);
    std::vector<uint8_t> c = a;
    std::swap_ranges(c.begin(), c.begin() + 8, c.begin() + 8);
    CHECK(bytesMark(c.data(), c.size()) != was);
    const std::vector<uint8_t> none(64, 0);  // nothing but zeroes: how many
    std::set<uint64_t> seen;
    for (size_t n = 0; n <= none.size(); ++n) seen.insert(bytesMark(none.data(), n));
    CHECK_EQ(seen.size(), none.size() + 1);
}

TEST(bytes_mark_goes_on_from_another) {  // a picture's draws one after another
    const std::vector<uint8_t> a = some(80), b = some(120);
    const uint64_t ab = bytesMark(b.data(), b.size(), bytesMark(a.data(), a.size()));
    const uint64_t ba = bytesMark(a.data(), a.size(), bytesMark(b.data(), b.size()));
    CHECK(ab != ba);
    CHECK(ab != bytesMark(b.data(), b.size()));
    CHECK_EQ(ab, bytesMark(b.data(), b.size(), bytesMark(a.data(), a.size())));
}

// a picture's ground noted a quarter at a time: once it came the same four times, all of it is noted
TEST(settled_after_so_many_of_the_same) {
    uagfx::Settled s;
    CHECK(!s.after(4, 11, 100));  // the first look at it, then three more: a quarter each
    CHECK(!s.after(4, 11, 100));
    CHECK(!s.after(4, 11, 100));
    CHECK(!s.after(4, 11, 100));
    CHECK(s.after(4, 11, 100));
    CHECK(s.after(4, 11, 100));
    CHECK(!s.after(4, 12, 100));  // another mark: from the start
    for (int k = 0; k < 3; ++k) CHECK(!s.after(4, 12, 100));
    CHECK(s.after(4, 12, 100));
    CHECK(!s.after(4, 12, 99));  // fewer of them noted than before
    CHECK(!s.after(4, 12, 99));
    s.after(4, 12, 99), s.after(4, 12, 99);
    CHECK(s.after(4, 12, 99));
}

TEST(settled_an_unknown_mark_never_is) {  // 0: the camera moves
    uagfx::Settled s;
    for (int k = 0; k < 9; ++k) CHECK(!s.after(1, 0, 100));
    CHECK(!s.after(1, 5, 100));
    CHECK(s.after(1, 5, 100));
    CHECK(!s.after(1, 0, 100));
    CHECK(!s.after(1, 5, 100));
}

TEST(settled_forgets) {
    uagfx::Settled s;
    s.after(1, 5, 100), s.after(1, 5, 100);
    s.forget();
    CHECK(!s.after(1, 5, 100));
    CHECK(s.after(1, 5, 100));
}
