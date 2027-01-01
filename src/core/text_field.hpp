#pragma once
#include <cstddef>
#include <string>

namespace uagfx::textfield {

// 3.0.18-beta.72 (the big six, E: «свой ввод текста»): a field of the new interface typed at its end - its words UTF-8
// (any language the keyboard types, as uaUI draws them), at most `most` bytes; a whole-text selection (Ctrl+A) that the
// next letter, Backspace or Delete replaces
struct Field {
    std::string text;
    bool all = false;  // everything selected
};
bool type(Field& f, const std::string& utf8, size_t most);  // the letters (or a paste) added; false: nothing fitted
bool backspace(Field& f);  // the last letter (or everything selected) gone
bool clear(Field& f);
void selectAll(Field& f);  // 3.0.29-beta.59: nothing of an empty one (its whole box was lit)
// 3.0.29-beta.58: a typed letter of Windows' (WM_CHAR) is one for a field - with Ctrl held it is a command's, with Ctrl
// and Alt AltGr's: «@» of a Spanish or a Swiss keyboard, dropped before
constexpr bool letter(unsigned code, bool ctrl, bool alt) { return code >= 32 && code != 127 && (!ctrl || alt); }
// A paste's words for a field of one line: line breaks and tabs as spaces, other control characters dropped
std::string oneLine(const std::string& utf8);

}  // namespace uagfx::textfield
