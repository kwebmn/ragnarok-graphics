#include "core/game_field.hpp"

#include <algorithm>

namespace uagfx::gamefield {

Field shown(const std::string& words, uint32_t caret, uint32_t anchor,
            const std::function<std::string(const std::string&)>& utf8) {
    const auto at = [&](uint32_t byte) { return int(utf8(words.substr(0, byte)).size()); };
    return {utf8(words), at(caret), at(anchor)};
}

Field stars(size_t letters, uint32_t caret, uint32_t anchor, const std::string& star) {
    const auto at = [&](uint32_t letter) { return int(std::min(size_t(letter), letters) * star.size()); };
    Field f{std::string(), at(caret), at(anchor)};
    for (size_t i = 0; i < letters; ++i) f.text += star;
    return f;
}

bool Caret::renew(const Field* field, uint64_t ms) {
    const bool wasOn = on;
    const int wasAt = at, wasAnchor = anchor;
    if (field && (!typed_ || *field != last_)) last_ = *field, from_ = ms;
    typed_ = field != nullptr;
    on = field && (ms - from_) / 530 % 2 == 0;
    at = field ? field->caret : -1, anchor = field ? field->anchor : -1;
    return on != wasOn || at != wasAt || anchor != wasAnchor;
}

}  // namespace uagfx::gamefield
