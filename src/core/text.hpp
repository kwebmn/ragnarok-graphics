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

}  // namespace uagfx::text
