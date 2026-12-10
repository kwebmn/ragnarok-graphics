#pragma once
#include <string>
#include <vector>

#include "core/collection_book.hpp"
#include "core/game_packets.hpp"
#include "core/item_window.hpp"

namespace uagfx::win::collectionwatch {

// 3.0.25-beta.22 (RO Classic+ 4 and 3 - the owner 10.12 «1, 3,4,5,6,7,8,9», «нужно сделать так чтобы эту функцию
// можно было включать и выключать»): each character's kills for all time (uaro-graphics\kills.txt) and the account's
// collection book (uaro-graphics\collection.txt), core/collection_book. The kills from the packets as «Полювання»
// counts them (a monster the character hit that dies within 15 s; a monster of the reference alone), counted while
// [interface] kill_counts or collection is on; the book from a thing into the bag (with its slots' cards) and the bag,
// the cart, the storage and the gear their windows read, while [interface] collection is on. On the game's thread.
void setOn(bool kills, bool book, unsigned codePage);
void packet(const packets::Event& e);
void noteItems(const std::vector<uagfx::itemwin::Item>& items);
void noteThing(int id, const int cards[4]);
int killsOf(int mob);  // the character's of that monster; -1 while [interface] kill_counts is off or no character
void tick();           // the kills written 30 s after they changed, and when the counting stops
const collection::Kills& kills();
const collection::Book& book();
std::string account();    // the own account's number ("" none)
std::string character();  // the character's name, UTF-8 ("" none)

}  // namespace uagfx::win::collectionwatch
