#include "core/item_texts.hpp"

#include <algorithm>

namespace uagfx::itemtexts {
namespace {

const Text kTexts[] = {
#include "core/item_texts_data.inc"
};

const Wrong kWrongs[] = {
#include "core/item_texts_wrong_data.inc"
};

const Text kUnknownTexts[] = {
#include "core/unknown_item_texts_data.inc"
};

const Wrong kUnknownWrongs[] = {
#include "core/unknown_item_texts_wrong_data.inc"
};

const Slots kSlots[] = {
#include "core/item_slots_data.inc"
};

template <class T, size_t N>
constexpr size_t countOf(const T (&)[N]) {
    return N;
}

// the entry of a number in a list by the number, null none
template <class T>
const T* entryOf(const T* list, size_t count, int id) {
    const T* const at = std::lower_bound(list, list + count, id, [](const T& e, int n) { return int(e.id) < n; });
    return at != list + count && int(at->id) == id ? at : nullptr;
}

}  // namespace

std::vector<Block> blocksOf(std::string_view text) {
    std::vector<Block> out;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        const char c = i < text.size() ? text[i] : '\n';
        if (c != '\n' && c != '\r' && c != '#') continue;
        const bool note = text.compare(start, 2, "//") == 0;
        if (c == '#' && note) continue;
        const std::string_view token = text.substr(start, i - start);
        start = i + 1;
        if (token.empty() || note) continue;
        if (token.find_first_not_of("0123456789") == std::string_view::npos) {
            int id = 0;
            for (const char d : token) id = id < 100000000 ? id * 10 + (d - '0') : id;
            out.push_back({id, {}});
        } else if (!out.empty()) {
            out.back().lines.push_back(token);
        }
    }
    return out;
}

uint32_t markOf(const std::vector<std::string_view>& lines) {
    uint32_t h = 0x811C9DC5u;
    for (const std::string_view line : lines)
        for (const char c : line)
            if (c != ' ' && c != '\t') h = (h ^ uint8_t(c)) * 0x01000193u;
    return h;
}

const char* Lists::wordsOf(int id) const {
    const Text* const t = entryOf(texts, textCount, id);
    return t ? t->words : nullptr;
}

bool Lists::wrong(int id, uint32_t mark) const {
    for (const Wrong* w = entryOf(wrongs, wrongCount, id); w && w != wrongs + wrongCount && int(w->id) == id; ++w)
        if (w->mark == mark) return true;
    return false;
}

const Lists& described() {
    static const Lists kLists{kTexts, countOf(kTexts), kWrongs, countOf(kWrongs)};
    return kLists;
}

const Lists& unidentified() {
    static const Lists kLists{kUnknownTexts, countOf(kUnknownTexts), kUnknownWrongs, countOf(kUnknownWrongs)};
    return kLists;
}

const Slots* slotCounts(size_t& count) {
    count = countOf(kSlots);
    return kSlots;
}

const Slots* slotsOf(int id) { return entryOf(kSlots, countOf(kSlots), id); }

}  // namespace uagfx::itemtexts
