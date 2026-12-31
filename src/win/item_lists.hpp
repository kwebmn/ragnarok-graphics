#pragma once
#include <map>
#include <vector>

namespace uagfx::win::itemlists {

// 3.0.18-beta.242 (the reference's cards: «у сумці N · у візку N · на складі N», the craft's have and missing, a quest's
// «2 з 5»): one of the character's lists (win/game_item) as counts by the item's number - the bag's without the gear
// worn, the cart's, the storage's (the game keeps it while it is open). On the game's thread.
enum class List { Bag, Cart, Storage };
std::map<int, int> counts(List list, bool* known = nullptr);  // known: the game has the list (in the world)

// 3.0.27-beta.89: the gear worn (its places in the bag) and how much lies in the bag that can be put on; the arrows are
// neither
void gear(std::vector<int>& worn, int& wearable);

}  // namespace uagfx::win::itemlists
