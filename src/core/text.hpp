#pragma once
#include <string>

// 3.0.29-beta.49: what every part does with words, once
namespace uagfx::text {

constexpr char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; }
// the ASCII letters alone: the bytes of the Korean names and of the players' words (cp949, cp1251, UTF-8) stay
inline std::string lower(std::string s) {
    for (char& c : s) c = lower(c);
    return s;
}
// without the blanks and the line's end around it
inline std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

}  // namespace uagfx::text
