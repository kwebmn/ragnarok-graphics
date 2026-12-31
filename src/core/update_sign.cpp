#include "core/update_sign.hpp"

namespace uagfx::update {
namespace {

int digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

}  // namespace

bool signedBy(const std::string& text, const std::vector<ed25519::Key>& keys) {
    // "[sign]" at a line's start and nothing but its one line after it
    const size_t at = text.rfind("[sign]");
    if (at == std::string::npos || (at > 0 && text[at - 1] != '\n')) return false;
    std::string tail;
    for (size_t i = at + 6; i < text.size(); ++i)
        if (text[i] != '\r' && text[i] != '\n' && text[i] != ' ') tail += text[i];
    ed25519::Signature s{};
    if (tail.size() != 4 + 2 * s.size() || tail.compare(0, 4, "sig=") != 0) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        const int high = digit(tail[4 + 2 * i]), low = digit(tail[5 + 2 * i]);
        if (high < 0 || low < 0) return false;
        s[i] = uint8_t(high * 16 + low);
    }
    const std::string all = text.substr(0, at);
    for (const ed25519::Key& key : keys)
        if (ed25519::verify(s, all, key)) return true;
    return false;
}

}  // namespace uagfx::update
