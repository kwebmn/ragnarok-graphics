#include "win/game_item.hpp"

#include <cstdlib>

#include "core/card_names.hpp"
#include "win/client_tables.hpp"
#include "win/game_memory.hpp"
#include "win/info_card.hpp"

namespace uagfx::win::gameitem {
namespace {

constexpr uint32_t kInfo = 8;       // a node's ITEM_INFO, after its next and its previous
constexpr size_t kMostNodes = 4000;  // against a list broken into a ring

}  // namespace

bool read(uint32_t info, Thing& t) {
    t = Thing{};
    if (!info || !readGame(info, t.raw, sizeof t.raw)) return false;
    static_cast<iteminfo::Info&>(t) = iteminfo::of(t.raw);
    t.at = info;
    char digits[17] = {};
    if (t.digits && t.length && t.length <= 16 && readGame(t.digits, digits, t.length)) t.id = std::atoi(digits);
    return true;
}

std::vector<Thing> list(uint32_t at) {
    std::vector<Thing> out;
    const uint32_t head = read32(at);
    if (!head) return out;
    uint32_t node = read32(head);
    for (size_t n = 0; node && node != head && n < kMostNodes; ++n, node = read32(node)) {
        Thing t;
        if (!read(node + kInfo, t)) break;
        out.push_back(t);
    }
    return out;
}

std::string name(const Thing& t, unsigned codePage, std::string* inside) {
    std::string words = cardnames::namedFromInfo(clienttables::itemWords(t.id, t.identified, codePage), t.raw,
                                                 clienttables::cardWords());
    if (!inside) return infocardwin::withSlots(words, t.id, t.raw);
    infocardwin::describe(t.raw, t.id, codePage, words, *inside);
    return words;
}

}  // namespace uagfx::win::gameitem
