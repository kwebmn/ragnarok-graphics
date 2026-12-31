#include "win/item_lists.hpp"

#include "win/game_item.hpp"
#include "win/game_memory.hpp"

namespace uagfx::win::itemlists {

std::map<int, int> counts(List list, bool* known) {
    std::map<int, int> out;
    const uint32_t at = list == List::Bag    ? gameitem::kBagList
                        : list == List::Cart ? gameitem::kCartList
                                             : gameitem::kStorageList;
    if (known) *known = read32(at) != 0;
    for (const gameitem::Thing& t : list == List::Bag ? gameitem::bag() : gameitem::list(at))
        if (t.index && t.id > 0) out[t.id] += t.count > 0 ? t.count : 1;
    return out;
}

void gear(std::vector<int>& worn, int& wearable) {
    worn.clear();
    for (const gameitem::Thing& t : gameitem::worn()) worn.push_back(t.index);
    wearable = 0;
    for (const gameitem::Thing& t : gameitem::bag())
        wearable += t.location && !(t.location & iteminfo::kArrows) && t.identified;  // an unknown one is not worn
}

}  // namespace uagfx::win::itemlists
