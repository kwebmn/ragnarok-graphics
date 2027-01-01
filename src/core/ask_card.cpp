#include "core/ask_card.hpp"

#include <algorithm>

namespace uagfx::askcard {

bool request(Kind k) {
    return k == Kind::Trade || k == Kind::Party || k == Kind::Guild || k == Kind::Friend || k == Kind::Alliance;
}

bool input(Kind k) { return k == Kind::Number || k == Kind::Text || k == Kind::Count; }

std::vector<Button> buttons(Kind k) {
    if (request(k)) return {Button::Accept, Button::Decline};
    if (k == Kind::Question) return {Button::Yes, Button::No};
    if (k == Kind::Choice || k == Kind::Count) return {Button::Ok, Button::Cancel};
    if (k == Kind::Wait) return {};
    return {Button::Ok};
}

bool refuses(Button b) { return b == Button::Decline || b == Button::No || b == Button::Cancel; }

int gameButton(Button b) {
    switch (b) {
        case Button::Decline:
        case Button::Cancel: return 0x77;
        case Button::Yes: return 0x79;
        case Button::No: return 0x7A;
        default: return 0x76;
    }
}

size_t enterButton(Kind k, int gameAnswer) {
    const std::vector<Button> bs = buttons(k);
    for (size_t i = 0; i < bs.size(); ++i)
        if (gameButton(bs[i]) == gameAnswer) return i;
    return 0;
}

size_t refusing(Kind k) {
    const std::vector<Button> bs = buttons(k);
    for (size_t i = 0; i < bs.size(); ++i)
        if (refuses(bs[i])) return i;
    return 0;
}

const char* keyOn(Kind k, size_t i, size_t chosen) {
    if (i == chosen) return "Enter";
    return i == refusing(k) ? "Esc" : "";
}

bool boxHas(const std::string& now, const std::string& words) {
    if (words.empty()) return false;
    for (size_t at = now.find(words); at != std::string::npos; at = now.find(words, at + 1)) {
        const size_t end = at + words.size();
        if ((at == 0 || now[at - 1] == '\n') && (end == now.size() || now[end] == '\n')) return true;
    }
    return false;
}

std::string boxWords(const std::string& now, const std::string& words, bool boxUp, bool adds) {
    if (!boxUp) return words;
    const bool more = adds && !words.empty() && !boxHas(now, words) && now.size() + words.size() < kMostBoxWords;
    return more ? now + "\n" + words : now;
}

std::string onEnter(const std::string& field, int most) {
    if (most <= 0 || field.find_first_not_of(" \t") != std::string::npos) return "";
    return std::to_string(most);
}

int quickValue(Quick q, int most) {
    const int m = std::max(1, most);
    switch (q) {
        case Quick::One: return 1;               // 3.0.24-beta.22: one again (the spec's «1 / 10 / половина / усе»)
        case Quick::Ten: return std::min(10, m);  // 3.0.15-beta.7: ten, the most when fewer
        case Quick::Half: return std::max(1, m / 2);
        case Quick::All: break;
    }
    return m;
}

std::vector<Quick> quicks(int most) {
    std::vector<Quick> out{Quick::One};
    if (most <= 0 || most > 10) out.push_back(Quick::Ten);
    if (most <= 0 || most > 3) out.push_back(Quick::Half);
    out.push_back(Quick::All);
    return out;
}

}  // namespace uagfx::askcard
