#include "core/text_field.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.18-beta.72: the new interface's fields - any language, a letter removed whole, a selection replaced
TEST(text_field_types_any_language_and_removes_whole_letters) {
    textfield::Field f;
    CHECK(textfield::type(f, "\xD0\x9C\xD0\xB5\xD1\x87", 64));  // «Меч»
    CHECK(textfield::type(f, "x", 64));
    CHECK_EQ(f.text, std::string("\xD0\x9C\xD0\xB5\xD1\x87x"));
    CHECK(textfield::backspace(f) && textfield::backspace(f));
    CHECK_EQ(f.text, std::string("\xD0\x9C\xD0\xB5"));  // «Ме»: «ч» went whole, not one byte of it
    f.all = true;
    CHECK(textfield::type(f, "a", 64));
    CHECK_EQ(f.text, std::string("a"));
    CHECK(!f.all);
    f.all = true;
    CHECK(textfield::backspace(f) && f.text.empty());
    CHECK(!textfield::backspace(f));
    // at most `most` bytes, never half a letter
    CHECK(textfield::type(f, "ab", 3));
    CHECK(!textfield::type(f, "\xD1\x87", 3));  // 2 bytes more do not fit
    CHECK_EQ(f.text, std::string("ab"));
    CHECK_EQ(textfield::oneLine("a\r\nb\tc\x01"), std::string("a  b c"));
}

// 3.0.29-beta.59: Ctrl+A in a field of no words chooses nothing (the guild's notice, its text not written yet: the
// whole box was lit as if it held words)
TEST(text_field_chooses_all_of_its_words) {
    textfield::Field f;
    textfield::selectAll(f);
    CHECK(!f.all);
    CHECK(textfield::type(f, "Abc", 60));
    textfield::selectAll(f);
    CHECK(f.all && textfield::type(f, "x", 60));
    CHECK_EQ(f.text, std::string("x"));
    CHECK(!f.all);
}

// 3.0.29-beta.58: which of the keyboard's letters a field takes. Ctrl's are commands (Ctrl+F's own is 6, but «+» of a
// numeric pad comes as it is); AltGr is Ctrl and Alt at once, and types - «@», «€», «[» of many keyboards
TEST(text_field_takes_the_letters_of_altgr) {
    CHECK(textfield::letter('a', false, false) && textfield::letter(0xE9, false, false));
    CHECK(!textfield::letter('+', true, false) && !textfield::letter(6, true, false));
    CHECK(textfield::letter('@', true, true) && textfield::letter('[', true, true));
    CHECK(!textfield::letter(27, false, false) && !textfield::letter(127, false, false));
}
