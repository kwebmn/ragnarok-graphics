#include "core/game_field.hpp"

#include <string>

#include "test.hpp"

using namespace uagfx;

namespace {
// cp1251 as far as the tests need it: А..я
std::string utf8(const std::string& s) {
    std::string out;
    for (const char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        const unsigned u = c >= 0xC0 ? 0x410u + (c - 0xC0u) : c;
        if (u < 0x80) out += char(u);
        else out += char(0xC0 | (u >> 6)), out += char(0x80 | (u & 0x3F));
    }
    return out;
}
}  // namespace

// 3.0.27-beta.84 (F202): the game's bytes are its code page's, a Cyrillic letter one of them; the card's words - UTF-8
TEST(game_field_the_carets_place_in_the_cards_words) {
    const std::string words = "/\xEA\xF3\xEF\xEB\xFE 100";  // «/куплю 100»
    gamefield::Field f = gamefield::shown(words, 6, 6, utf8);
    CHECK_EQ(f.text, std::string("/куплю 100"));
    CHECK_EQ(f.caret, 11);  // after «/куплю»: a byte and five letters of two
    CHECK_EQ(f.anchor, 11);
    f = gamefield::shown(words, 10, 0, utf8);  // a click: chosen whole, the caret at the end
    CHECK_EQ(f.caret, int(f.text.size()));
    CHECK_EQ(f.anchor, 0);
    f = gamefield::shown(words, 1, 3, utf8);  // backwards
    CHECK_EQ(f.caret, 1);
    CHECK_EQ(f.anchor, 5);
    // the game clamps them itself; ours still never past the words (read between two of its steps)
    f = gamefield::shown(words, 500, 0xFFFFFFFFu, utf8);
    CHECK_EQ(f.caret, int(f.text.size()));
    CHECK_EQ(f.anchor, int(f.text.size()));
    f = gamefield::shown("", 0, 0, utf8);
    CHECK(f.text.empty() && f.caret == 0 && f.anchor == 0);
}

TEST(game_field_a_password_shows_stars) {
    const gamefield::Field f = gamefield::stars(4, 3, 1, "\xE2\x80\xA2");
    CHECK_EQ(f.text, std::string("••••"));
    CHECK_EQ(f.caret, 9);
    CHECK_EQ(f.anchor, 3);
    CHECK_EQ(gamefield::stars(2, 9, 9, "*").caret, 2);
}

// Moved or typed, the caret is seen at once and blinks from there; nobody typing - none
TEST(game_field_the_caret_blinks_from_its_last_move) {
    gamefield::Caret c;
    CHECK(!c.renew(nullptr, 100));
    CHECK(!c.on && c.at == -1 && c.anchor == -1);
    gamefield::Field f{"abc", 3, 3};
    CHECK(c.renew(&f, 1000));
    CHECK(c.on && c.at == 3 && c.anchor == 3);
    CHECK(!c.renew(&f, 1529));
    CHECK(c.renew(&f, 1530) && !c.on);
    f.caret = f.anchor = 2;
    CHECK(c.renew(&f, 1700) && c.on && c.at == 2);  // an arrow while it was out of sight
    CHECK(!c.renew(&f, 2229));
    CHECK(c.renew(&f, 2230) && !c.on);
    f.text = "abd";  // a letter replaced by another: its places the same
    CHECK(c.renew(&f, 2300) && c.on);
    f.anchor = 0;  // Shift+Home, then an arrow: told though it has not blinked
    CHECK(c.renew(&f, 2301) && c.on && c.at == 2 && c.anchor == 0);
    f.caret = 3;
    CHECK(c.renew(&f, 2302) && c.on && c.at == 3 && c.anchor == 0);
    CHECK(c.renew(nullptr, 2310) && !c.on && c.at == -1 && c.anchor == -1);
    CHECK(c.renew(&f, 2900) && c.on);  // the same field clicked again: from the click, not from the last move
}
