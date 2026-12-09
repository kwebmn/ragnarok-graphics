#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace uagfx::holiday {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 22; my call on its question 7: in
// Prontera alone): Lutie's tree on Prontera's square during the holiday ([effects] holiday_tree) - the game's own
// models of it from xmas.rsw (its three tiers, the garland round it, the ornaments at its top, the gifts under it) and
// its twinkles (effect 165, banjjakii), at 0.4 of Lutie's size in the north-west flowerbed by the fountain (the
// flowerbed 40 units across, 3 high; Lutie's tree 120 high, 100 across) - added to prontera.rsw as the game reads it
// (win/updates_hook), the next time Prontera is entered
constexpr int kTreeModels = 29, kTreeTwinkles = 13;

// the map file the tree goes into: data\prontera.rsw (any case, either slash)
bool treeMap(const char* fileName);

// the map file with the tree's objects added after its own (their count raised; RSW 2.1 alone, Prontera's) and the
// quadtree's boxes over the tree raised to its top - the game culls by them; empty: a file the tree is not added to
std::vector<uint8_t> withTree(const uint8_t* rsw, size_t size);

}  // namespace uagfx::holiday
