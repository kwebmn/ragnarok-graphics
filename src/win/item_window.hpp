#pragma once
#include <set>
#include <vector>

#include "core/game_packets.hpp"
#include "win/things_window.hpp"

namespace uagfx::win::itemswin {

// 3.0.11-beta.42 (stage 8 of the new interface, its windows; the owner: «делай окна»): [interface] items - «Речі»
// (Alt+E) redrawn (win/things_window) while the game's own is open, that one held hidden; Alt+E and the character
// block's button open and close it as before. The worn gear is not in it (its window is «Спорядження»), the arrows worn
// are. A double click uses a thing or wears it by our own packet (win/item_net); with «Склад» open it goes there, with
// «Обмін» open it is offered. Let go on the ground it is dropped; let go elsewhere the game's own drag takes it to
// whatever stands there. Its place and tab kept in uaro-graphics\items-state.txt.
// `toast` - [interface] item_toast: «+N …» of a thing picked up for 2 s, over the bag or, with it closed, in the
// screen's lower middle; the game's own box at the top is hidden for it. Off: the game's box alone.
void frame(HWND game, bool on, unsigned codePage, double k, int w, int h, bool toast);
ThingsWindow& window();
void packet(const packets::Event& e);  // a thing come into the bag: «нове» till pointed at, its toast

// 3.0.27-beta.13 (RO Classic+ idea 18): [interface] gear_bonuses - the gear's tips tell its bonuses and its cards'
// against the worn one's (core/gear_compare bonusLines): the better green, the worse red
void setGearBonuses(bool on);
bool open();  // the game's «Речі» made when it is not open, as the character block's button does; false: not made

const std::set<int>& starredIds();  // this character's «★» things: the storage and the cart mark the same ones
void toggleStar(int id);
// The bag's things of the tab (the worn ones, those in «★» left out) into the storage open, one after another
void putAll(itemwin::Tab tab, const char* how);
const std::vector<itemwin::Item>& lastBag();  // as last read, while the window was open

}  // namespace uagfx::win::itemswin
