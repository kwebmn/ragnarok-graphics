// 3.0.11-beta.156 (task 4 of the remaining windows, the merchant's: buying from another's shop): «Лавка» - the shop's
// things with their prices and how many it has, the purchase chosen in the same rows (the game's own purchase list),
// its total against the zeny, the buttons; the zeny written with spaces
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "core/vend_shop.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

std::vector<vendshop::Row> rows() {
    std::vector<vendshop::Row> r(3);
    r[0].index = 2;
    r[0].id = 501;
    r[0].name = "Red Potion";
    r[0].price = 50;
    r[0].stock = 100;
    r[0].chosen = 10;
    r[1].index = 3;
    r[1].id = 1201;
    r[1].name = "Knife";
    r[1].refine = 7;
    r[1].price = 1500000;
    r[1].stock = 1;
    r[2].index = 4;
    r[2].id = 4001;
    r[2].name = "Poring Card";
    r[2].price = 9000;
    r[2].stock = 2;
    r[2].chosen = 2;
    return r;
}

std::pair<float, float> mid(const panel::Box& b) { return {b.x + b.w / 2, b.y + b.h / 2}; }

}  // namespace

TEST(vend_shop_zeny_with_spaces) {
    CHECK(vendshop::money(0) == "0");
    CHECK(vendshop::money(950) == "950");
    CHECK(vendshop::money(1500000) == "1 500 000");
    CHECK(vendshop::money(12345) == "12 345");
}

// A card at the middle: a row a thing (as many as fit, 8 at most, the wheel for the rest), each row's − and + at its
// right end, the total and the zeny under them, «Купити» and «Скасувати»
TEST(vend_shop_places_and_the_mouse) {
    const vendshop::Layout L = vendshop::layout(1920, 1080, 1.0f, 3);
    CHECK(L.lines.size() == 3 && L.plus.size() == 3 && L.minus.size() == 3);
    CHECK(L.x + L.w / 2 > 900 && L.x + L.w / 2 < 1020);
    CHECK(L.plus[0].x > L.minus[0].x && L.plus[0].x + L.plus[0].w <= L.lines[0].x + L.lines[0].w + 1);
    CHECK(L.buy.y > L.lines[2].y && L.cancel.y == L.buy.y);
    using P = vendshop::Part;
    const vendshop::Hit plus = vendshop::hitTest(L, 0, 3, mid(L.plus[1]).first, mid(L.plus[1]).second);
    CHECK(plus.part == P::Plus && plus.row == 1);
    const vendshop::Hit minus = vendshop::hitTest(L, 0, 3, mid(L.minus[2]).first, mid(L.minus[2]).second);
    CHECK(minus.part == P::Minus && minus.row == 2);
    CHECK(vendshop::hitTest(L, 0, 3, mid(L.buy).first, mid(L.buy).second).part == P::Buy);
    CHECK(vendshop::hitTest(L, 0, 3, mid(L.cancel).first, mid(L.cancel).second).part == P::Cancel);
    CHECK(vendshop::hitTest(L, 0, 3, -5, -5).part == P::None);
    const vendshop::Layout many = vendshop::layout(1920, 1080, 1.0f, 20);
    CHECK(many.lines.size() == 8 && vendshop::mostScroll(many, 20) == 12);
    const vendshop::Hit scrolled = vendshop::hitTest(many, 5, 20, mid(many.plus[0]).first, mid(many.plus[0]).second);
    CHECK(scrolled.part == P::Plus && scrolled.row == 5);
}

// 3.0.18-beta.138 (the owner: a vending thing not seen into): a ware's slots
// in its name and its cards' line under it
TEST(vend_shop_slots_and_what_is_inside) {
    const auto name = [](int id) { return id == 4035 ? std::string("Hydra Card") : std::string(); };
    const int two[4] = {4035, 4035, 0, 0};
    CHECK_EQ(vendshop::withSlots("Gladius", 3), std::string("Gladius [3]"));
    CHECK_EQ(vendshop::withSlots("Jellopy", 0), std::string("Jellopy"));
    CHECK_EQ(vendshop::inside(two, 3, name, "{1} free"), std::string("Hydra Card \xC2\xB7 Hydra Card \xC2\xB7 1 free"));
    const int none[4] = {};
    CHECK_EQ(vendshop::inside(none, 2, name, "{1} free"), std::string("2 free"));
    CHECK_EQ(vendshop::inside(none, 0, name, "{1} free"), std::string());
    const int forged[4] = {255, 0, 0, 0};  // a forged thing's maker, not cards
    CHECK_EQ(vendshop::inside(forged, 0, name, "{1} free"), std::string());
    const int unknownCard[4] = {4999, 0, 0, 0};
    CHECK_EQ(vendshop::inside(unknownCard, 1, name, "{1} free"), std::string("#4999"));
}

// 3.0.23-beta.1 (the owner's R-DBGBHJ «в новом интерфейсе не могу купить»: 421 389 z against a shop of 500 000 z
// and more, + did nothing and said nothing): why one more is refused - the shop has no more, or the zeny does not pay
TEST(vend_shop_tells_why_one_more_is_refused) {
    vendshop::Row r;
    r.price = 500000;
    r.stock = 2;
    CHECK(vendshop::refusal(r, 0, 421389) == vendshop::Refusal::Zeny);
    CHECK(vendshop::refusal(r, 0, 600000) == vendshop::Refusal::None);
    r.chosen = 2;
    CHECK(vendshop::refusal(r, 1000000, 9000000) == vendshop::Refusal::Stock);
    r.chosen = 1;
    CHECK(vendshop::refusal(r, 500000, 900000) == vendshop::Refusal::Zeny);  // the second one no longer paid
}

// 3.0.24-beta.21 (docs/superpowers/specs/2026-11-27-item-windows-redesign-design.md, «Лавка торговця»: «вес после
// покупки»): the character's weight with the chosen things - their weights in tenths (the reference pack's), a thing of
// unknown weight (-1) adds nothing; over the most - too heavy
TEST(vend_shop_weight_after_the_purchase) {
    std::vector<vendshop::Row> rows(3);
    rows[0].weight = 70, rows[0].chosen = 10;  // ten Red Potions: 70
    rows[1].weight = 1500, rows[1].chosen = 1; // a Two-Handed Sword: 150
    rows[2].weight = -1, rows[2].chosen = 4;   // not known: nothing
    CHECK_EQ(vendshop::weightAfter(rows, 914), 914 + 70 + 150);
    CHECK(!vendshop::tooHeavy(rows, 914, 5810) && vendshop::tooHeavy(rows, 5700, 5810));
    CHECK(!vendshop::tooHeavy(rows, 914, 0));  // the most not known: never too heavy
}

// 3.0.24-beta.30 (the deferred minors of part 2): too heavy as the server counts - in tenths (uAthena: weight * 10),
// not the total rounded down to whole units (a purchase 0.5 over the most was let through, the server refused it)
TEST(vend_shop_too_heavy_in_tenths) {
    std::vector<vendshop::Row> rows(1);
    rows[0].weight = 15, rows[0].chosen = 1;  // 1.5
    CHECK_EQ(vendshop::weightAfter(rows, 1999), 2000);  // the shown total, whole units
    CHECK(vendshop::tooHeavy(rows, 1999, 2000));         // 1999 + 1.5 = 2000.5 > 2000
    rows[0].weight = 10;
    CHECK(!vendshop::tooHeavy(rows, 1999, 2000));        // 2000.0: as much as the bag takes
}

// 3.0.25-beta.27 (a player via the owner 10.12: «если на вендинге есть одинаковые итемы в продаже, то когда чел тянит
// одну штуку, то в корзину перетягиваются все такие же»): the purchase kept by each thing's place in the shop - two
// places of one item number (a Knife and a +7 Knife) are two things: one chosen leaves the other's line, the total and
// our own purchase packet alone (the game's own list keeps one node a number - every such line showed it, and «Купити»
// by our packet bought each)
TEST(vend_shop_purchase_kept_by_the_place_not_the_number) {
    std::vector<vendshop::Row> shop(3);
    shop[0].index = 2, shop[0].id = 1201, shop[0].price = 100, shop[0].stock = 1;      // a Knife
    shop[1].index = 5, shop[1].id = 1201, shop[1].price = 1500000, shop[1].stock = 1;  // a +7 Knife
    shop[1].refine = 7;
    shop[2].index = 7, shop[2].id = 501, shop[2].price = 50, shop[2].stock = 30;  // Red Potions
    vendshop::Chosen chosen{{2, 1}};
    vendshop::applyChosen(shop, chosen);
    CHECK_EQ(shop[0].chosen, 1);
    CHECK_EQ(shop[1].chosen, 0);
    CHECK_EQ(shop[2].chosen, 0);
    CHECK_EQ(vendshop::total(shop), 100LL);
    const itempackets::Pairs one = vendshop::picks(shop);  // our own purchase packet's {place, count}
    CHECK(one.size() == 1 && one[0].first == 2 && one[0].second == 1);
    // the game's own purchase list holds one place of a number: without our packet a second place of it is refused
    CHECK(vendshop::sameNumberChosen(shop, 1));
    CHECK(!vendshop::sameNumberChosen(shop, 0));
    CHECK(!vendshop::sameNumberChosen(shop, 2));
    chosen[5] = 1;  // both, by our own packet: each its own
    vendshop::applyChosen(shop, chosen);
    CHECK(shop[0].chosen == 1 && shop[1].chosen == 1);
    CHECK_EQ(vendshop::total(shop), 1500100LL);
    CHECK_EQ(vendshop::picks(shop).size(), size_t(2));
    // past the stock trimmed, none dropped, a place the shop no longer has dropped
    chosen = {{5, 3}, {9, 1}, {7, 0}};
    vendshop::applyChosen(shop, chosen);
    CHECK(shop[0].chosen == 0 && shop[1].chosen == 1 && shop[2].chosen == 0);
    CHECK(chosen.size() == 1 && chosen.count(5) == 1 && chosen.at(5) == 1);
}
