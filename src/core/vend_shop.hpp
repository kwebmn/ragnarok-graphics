#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/item_packets.hpp"

namespace uagfx::vendshop {

// 3.0.11-beta.156 (task 4 of the remaining windows, the merchant's: buying from another's shop): the game's two shop
// windows (its things - UI window 0x2B, the purchase - 0x2C) as one card «Лавка» in style A: a row a thing (its icon,
// its name, its price, how many the shop has), the purchase chosen in the same rows (− and + beside the count - the
// game's own purchase list), the total against the zeny, «Купити» and «Скасувати» its own buttons. The parts that need
// no Windows; the window win/vend_shop.
struct Row {
    int index = 0, id = 0;
    long long price = 0;
    int stock = 0;    // how many the shop has
    int chosen = 0;   // how many of it the purchase has
    int weight = -1;  // 3.0.24-beta.21: one's weight in tenths (the reference pack's), -1 not known
};
// 3.0.18-beta.138 (the owner: things in a shop not seen into): the slots after the name as the game's
// own windows write them («Gladius [3]», none when 0); what is inside: each card's name, then the free slots by
// `freeWord` («{1} вільних»); a forged or named thing's makers (255, 254, 0xFF00 first) are no cards
std::string withSlots(const std::string& name, int slots);
std::string inside(const int cards[4], int slots, const std::function<std::string(int)>& cardName,
                   const std::string& freeWord);
long long total(const std::vector<Row>& rows);                   // each chosen times its price
// 3.0.25-beta.27 (a player via the owner 10.12: «если на вендинге есть одинаковые итемы в продаже, то когда чел тянит
// одну штуку, то в корзину перетягиваются все такие же»): the purchase kept by each thing's place in the shop - the
// game's own list (the session's add and take, FUN_00629da0 / FUN_00629e90) keeps one node an item number, so two
// places of one number (a Knife and a +7 Knife) were one: each such line showed the count, the total counted each and
// «Купити» by our own packet bought every one of them
using Chosen = std::map<int, int>;  // a place's count
void applyChosen(std::vector<Row>& rows, Chosen& chosen);  // each row's by its place; past the stock trimmed, gone out
itempackets::Pairs picks(const std::vector<Row>& rows);         // our own purchase packet's {place, count}
// 3.0.24-beta.21 (the spec's «Лавка торговця»: «вес после покупки»): the character's weight with the chosen things (a
// thing of unknown weight adds nothing); too heavy past `most` (0: not known - never)
int weightAfter(const std::vector<Row>& rows, int weightNow);
bool tooHeavy(const std::vector<Row>& rows, int weightNow, int most);
bool canAdd(const Row& r, long long purchase, long long zeny);  // the shop has more, the zeny pays for one more
// 3.0.23-beta.1 (R-DBGBHJ «не могу купить»): why one more is refused - none, the shop has no more, the zeny short
enum class Refusal : uint8_t { None, Stock, Zeny };
Refusal refusal(const Row& r, long long purchase, long long zeny);
std::string money(long long zeny);  // "1 500 000"

}  // namespace uagfx::vendshop
