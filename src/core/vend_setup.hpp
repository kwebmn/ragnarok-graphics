#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/item_packets.hpp"

namespace uagfx::vendsetup {

// 3.0.16-beta.33 (the owner: «делай» - the shop's opening in the new style): the game's two vending windows - the
// cart's things one may put up (UI window 0x2A, FUN_004b8760) and the shop being made (0x29, FUN_004bfe40: its sign,
// a price a place) - as one card in style A: «Назва лавки», «Візок» (a click puts a thing up), «На продаж n / most» (a
// price field each, ✕ takes it back), «Відкрити лавку» (the game's own OK: its checks of the prices, its questions),
// «Скасувати». The fields are the game's own (their words typed into them as the game types). The parts that need no
// Windows; the window win/vend_setup.
struct Row {
    int id = 0;         // the item's number
    int count = 0;
    int place = 0;      // its place in the cart as the packets name it (the index + 2)
    std::string price;  // the sale's: its field's words (digits)
};
// A price as the game takes it (FUN_0062a7b0 then the OK's checks): its digits, at most 99 990 000; 0 none
long long priceOf(const std::string& words);
// 3.0.16-beta.39 (the pad: LB / RB on a sale's row): the price one step down (dir < 0) or up - a power of ten, 1-10 % of
// it (1 under 100; up from 0 to 10), rounded to the step, 0 .. 99 990 000; its digits
std::string stepPrice(const std::string& words, int dir);
// 3.0.24-beta.23 ([interface] vend_open_packets): what our own packet 0x01b2 would meet, refused before it is sent -
// the server's checks (uAthena vending.c: an empty sign - nothing happens at all; a price under 1 - one million
// instead; more things than places - the skill fails) and the game's OK's (a price past 99 990 000)
enum class Refuse : uint8_t { None, NoSign, Empty, NoPrice, TooDear, TooMany };
Refuse refuseOpen(const std::string& sign, const std::vector<Row>& sale, int places);
std::vector<itempackets::VendRow> rowsOf(const std::vector<Row>& sale);  // place, amount, price each

}  // namespace uagfx::vendsetup
