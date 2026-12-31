#include "win/game_item.hpp"

#include <algorithm>
#include <cstdlib>

#include "core/card_names.hpp"
#include "win/client_tables.hpp"
#include "win/game_memory.hpp"
#include "win/info_card.hpp"

namespace uagfx::win::gameitem {
namespace {

constexpr uint32_t kInfo = 8;       // a node's ITEM_INFO, after its next and its previous
constexpr size_t kMostNodes = 4000;  // against a list broken into a ring
// The ten ITEM_INFOs of the gear worn, one for each bit of where it is worn (uaRO.exe FUN_00628e50, at the login's list
// 0x00a4 and a wear's answer 0x00aa); the arrows' place (0x013c)
constexpr uint32_t kWornAt = kSession + 0xFC0, kArrowsNow = kSession + 0xEEC;

uint32_t placeOf(int bit) { return kWornAt + uint32_t(bit) * uint32_t(iteminfo::kSize); }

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

uint32_t arrowsNow() { return read32(kArrowsNow); }

std::vector<Thing> bag() {
    std::vector<Thing> out = list(kBagList);
    out.erase(std::remove_if(out.begin(), out.end(), [](const Thing& t) {
                  return !t.index || !t.id || (t.worn & ~iteminfo::kArrows);
              }), out.end());
    const uint32_t arrows = arrowsNow();
    for (Thing& t : out) iteminfo::wearArrows(t, arrows);
    return out;
}

std::vector<Thing> worn() {
    std::vector<Thing> places;
    for (int bit = 0; bit < iteminfo::kWornPlaces; ++bit) {
        Thing t;
        if (read(placeOf(bit), t) && t.id) places.push_back(t);
    }
    return iteminfo::wornOnce(places);
}

Thing held(uint32_t bit) {
    Thing t;
    for (int i = 0; i < iteminfo::kWornPlaces; ++i)
        if (bit == 1u << i && read(placeOf(i), t) && t.index && t.worn) return t;
    return {};
}

std::string name(const Thing& t, unsigned codePage, std::string* inside) {
    std::string words = cardnames::namedFromInfo(clienttables::itemWords(t.id, t.identified, codePage), t.raw,
                                                 clienttables::cardWords());
    if (!inside) return infocardwin::withSlots(words, t.id, t.raw);
    infocardwin::describe(t.raw, t.id, codePage, words, *inside);
    return words;
}

}  // namespace uagfx::win::gameitem
