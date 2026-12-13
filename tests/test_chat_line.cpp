#include "core/chat_line.hpp"
#include "test.hpp"

using uagfx::chatline::LineEdit;
using uagfx::chatline::counter;
using uagfx::chatline::kMost;
using uagfx::chatline::messages;

TEST(chat_line_utf8_caret) {
    LineEdit e;
    CHECK(e.insert("привіт"));
    CHECK_EQ(e.text(), std::string("привіт"));
    CHECK_EQ(e.caret(), e.text().size());
    e.left(false);
    CHECK_EQ(e.caret(), e.text().size() - 2);  // one Cyrillic letter: two bytes
    CHECK(e.back());
    CHECK_EQ(e.text(), std::string("привт"));
    e.home(false);
    CHECK_EQ(e.caret(), size_t(0));
    CHECK(e.del());
    CHECK_EQ(e.text(), std::string("ривт"));
    CHECK(!e.back());  // nothing before the caret
    e.end(false);
    CHECK(!e.del());
    CHECK_EQ(e.letters(), size_t(4));
}

TEST(chat_line_selection_replaced_by_typing) {
    LineEdit e;
    e.insert("hello world");
    e.left(true);
    e.left(true);
    CHECK(e.hasSelection());
    CHECK_EQ(e.selected(), std::string("ld"));
    e.insert("X");
    CHECK_EQ(e.text(), std::string("hello worX"));
    CHECK(!e.hasSelection());
    e.selectAll();
    CHECK_EQ(e.selected(), std::string("hello worX"));
    CHECK_EQ(e.cut(), std::string("hello worX"));
    CHECK(e.text().empty());
    e.insert("abc");
    e.home(true);
    CHECK(e.back());  // Backspace takes the chosen ones
    CHECK(e.text().empty());
    e.insert("abc");
    e.left(false);
    e.right(true);
    CHECK_EQ(e.selected(), std::string("c"));
    e.left(false);  // ← with a selection: the caret to its start, nothing chosen
    CHECK(!e.hasSelection());
    CHECK_EQ(e.caret(), size_t(2));
}

TEST(chat_line_words_by_ctrl_arrows) {
    LineEdit e;
    e.insert("one two  three");
    e.wordLeft(false);
    CHECK_EQ(e.caret(), size_t(9));  // «three»
    e.wordLeft(false);
    CHECK_EQ(e.caret(), size_t(4));  // «two»
    e.wordLeft(true);
    CHECK_EQ(e.selected(), std::string("one "));
    e.home(false);
    e.wordRight(false);
    CHECK_EQ(e.caret(), size_t(4));
    e.wordRight(false);
    CHECK_EQ(e.caret(), size_t(9));
    e.wordRight(false);
    CHECK_EQ(e.caret(), e.text().size());
}

TEST(chat_line_undo_steps) {
    LineEdit e;
    e.insert("h");
    e.insert("i");
    e.insert(" ");
    e.insert("y");
    e.insert("o");
    CHECK_EQ(e.text(), std::string("hi yo"));
    CHECK(e.undo());
    CHECK_EQ(e.text(), std::string("hi "));  // a word a step
    CHECK(e.undo());
    CHECK(e.text().empty());
    CHECK(!e.undo());
    e.insert("abc");
    e.selectAll();
    e.cut();
    CHECK(e.undo());
    CHECK_EQ(e.text(), std::string("abc"));
    e.set("history");
    CHECK(e.undo());
    CHECK_EQ(e.text(), std::string("abc"));
}

TEST(chat_line_most_255) {
    LineEdit e;
    CHECK(e.insert(std::string(300, 'a')));
    CHECK_EQ(e.letters(), kMost);
    CHECK(!e.insert("b"));  // full: nothing fits
    e.selectAll();
    CHECK(e.insert("ї"));
    CHECK_EQ(e.text(), std::string("ї"));
    e.clear();
    std::string cyr;
    for (int i = 0; i < 300; ++i) cyr += "ж";
    e.insert(cyr);
    CHECK_EQ(e.letters(), kMost);
    CHECK_EQ(e.text().size(), kMost * 2);  // never half a letter
}

TEST(chat_line_counter) {
    CHECK_EQ(counter("так, біжу"), std::string("9 / 70"));
    CHECK_EQ(messages(std::string(70, 'a')), size_t(1));
    CHECK_EQ(messages(std::string(71, 'a')), size_t(2));
    std::string words;
    for (int i = 0; i < 15; ++i) words += "слово ";  // 90 letters
    CHECK_EQ(messages(words), size_t(2));
    CHECK_EQ(counter(words), std::string("90 / 70 \xC2\xB7 2"));
    CHECK_EQ(messages(""), size_t(0));
}
