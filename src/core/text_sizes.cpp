#include "core/text_sizes.hpp"

#include <cstring>

namespace uagfx {

// FNV-1a over the letters, the font's handle first
uint64_t TextSizes::nameOf(uintptr_t font, const void* text, int letters) {
    uint64_t h = (14695981039346656037ull ^ uint64_t(font)) * 1099511628211ull;
    const auto* at = static_cast<const unsigned char*>(text);
    for (int i = 0; i < letters; ++i) {
        uint16_t unit;
        std::memcpy(&unit, at + size_t(i) * 2, 2);
        h = (h ^ unit) * 1099511628211ull;
    }
    return h;
}

const TextSizes::Size* TextSizes::find(uintptr_t font, const void* text, int letters) {
    if (!text || letters <= 0 || letters > kMostLetters) return nullptr;
    const auto it = kept_.find(nameOf(font, text, letters));
    if (it == kept_.end()) return nullptr;
    const Entry& e = it->second;
    if (e.font != font || e.text.size() != size_t(letters) || std::memcmp(e.text.data(), text, size_t(letters) * 2))
        return nullptr;
    return &e.size;
}

void TextSizes::keep(uintptr_t font, const void* text, int letters, Size size) {
    if (!text || letters <= 0 || letters > kMostLetters) return;
    Entry e;
    e.font = font;
    e.text.resize(size_t(letters));
    std::memcpy(&e.text[0], text, size_t(letters) * 2);
    e.size = size;
    if (kept_.size() >= kMostKept) kept_.clear();
    kept_[nameOf(font, text, letters)] = std::move(e);
}

}  // namespace uagfx
