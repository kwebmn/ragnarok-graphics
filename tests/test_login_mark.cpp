#include <cstdint>
#include <vector>

#include "core/login_mark.hpp"
#include "test.hpp"

namespace lm = uagfx::loginmark;

namespace {
// The 2007 client's map login as uAthena reads it (0x009b, 26 bytes: account 4, character 9, login id 17, tick 18,
// sex 25) - with the filler the original client leaves in its padding: 39 33 at 2, 65 at 8, 37 33 36 64 at 13
std::vector<uint8_t> login() {
    return {0x9b, 0x00, 0x39, 0x33, 0x11, 0x22, 0x33, 0x44, 0x65, 0x55, 0x66, 0x77, 0x88,
            0x37, 0x33, 0x36, 0x64, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x01, 0x01};
}
}  // namespace

// 3.0.24-beta.139 (the owner 5.12 «делай» on «своя метка клиента для сервера»): the mark goes in the padding the
// server never reads - "UAG" at 13, the capabilities at 16, the language at 8, the version at 2-3; every field the
// server reads stays as the game wrote it
TEST(login_mark_writes_the_padding_only) {
    std::vector<uint8_t> p = login();
    const std::vector<uint8_t> was = p;
    CHECK(lm::mark(p.data(), p.size(), 2, 3024));
    CHECK(p[13] == 'U' && p[14] == 'A' && p[15] == 'G');
    CHECK(p[16] == lm::kLangBit);  // bit 1: byte 8 is the language
    CHECK(p[8] == 2);              // Ukrainian, the server's list
    CHECK(p[2] == (3024 & 0xff) && p[3] == (3024 >> 8));
    for (size_t i : {0, 1, 4, 5, 6, 7, 9, 10, 11, 12, 17, 18, 19, 20, 21, 22, 23, 24, 25}) CHECK(p[i] == was[i]);
    // more in the same send: only the login's own 26 bytes change
    std::vector<uint8_t> two = login();
    two.insert(two.end(), {0x7d, 0x00});
    CHECK(lm::mark(two.data(), two.size(), 1, 3024));
    CHECK(two[26] == 0x7d && two[27] == 0x00 && two[8] == 1);
}

// Nothing else is touched: another packet, a short one, none at all; no language told - no bit 1, byte 8 as it was
TEST(login_mark_leaves_the_rest) {
    std::vector<uint8_t> other = login();
    other[0] = 0x9c;
    const std::vector<uint8_t> otherWas = other;
    CHECK(!lm::mark(other.data(), other.size(), 2, 3024));
    CHECK(other == otherWas);
    std::vector<uint8_t> shortOne = login();
    shortOne.pop_back();
    const std::vector<uint8_t> shortWas = shortOne;
    CHECK(!lm::mark(shortOne.data(), shortOne.size(), 2, 3024));
    CHECK(shortOne == shortWas);
    CHECK(!lm::mark(nullptr, 26, 2, 3024));
    std::vector<uint8_t> p = login();
    CHECK(lm::mark(p.data(), p.size(), 0, 3024));
    CHECK(p[13] == 'U' && p[16] == 0 && p[8] == 0x65);
}

// The language by the server's fixed list (uAthena script.c lang_info: 1 en, 2 uk, 3 ru); the version as a number
TEST(login_mark_language_and_version) {
    CHECK(lm::langIndex(uagfx::settings::Lang::En) == 1);
    CHECK(lm::langIndex(uagfx::settings::Lang::Uk) == 2);
    CHECK(lm::langIndex(uagfx::settings::Lang::Ru) == 3);
    CHECK(lm::versionWord("3.0.24-beta.138") == 3024);
    CHECK(lm::versionWord("3.1.2") == 3102);
    CHECK(lm::versionWord("3.0.100") == 0);  // past what the number holds
    CHECK(lm::versionWord("") == 0);
    CHECK(lm::versionWord("x.y") == 0);
    CHECK(lm::versionWord(nullptr) == 0);
}
