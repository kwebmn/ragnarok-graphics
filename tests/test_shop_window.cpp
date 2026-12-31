// 3.0.11-beta.100, .101: the NPC's shop without its picture (core/shop_window) - a row's most by the zeny and the
// weight left, the amount typed, a row taken back, a held button's steps, what it all comes to, which shop of the
// reference pack the NPC is; 3.0.29-beta.57: the frame the keys move, how far the list and the cart are scrolled, what
// a press falls on
#include <string>
#include <vector>

#include "core/reference_index.hpp"
#include "core/shop_window.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

shopwin::Data data() {
    shopwin::Data d;
    d.wares.push_back(shopwin::Ware{501, 50, 70, 0, 0, true, "Red Potion", nullptr});
    d.wares.push_back(shopwin::Ware{1750, 1, 1, 0, 0, true, "Arrow", nullptr});
    d.wares.push_back(shopwin::Ware{504, 1200, 150, 0, 0, true, "White Potion", nullptr});
    d.wares.push_back(shopwin::Ware{611, 40, -1, 0, 0, true, "Magnifier", nullptr});  // its weight not known
    d.zeny = 1000000;
    d.weight = 1700;
    d.weightMost = 2430;
    return d;
}

// `n` things to sell, two of each
shopwin::Data bag(int n) {
    shopwin::Data d;
    d.tab = shopwin::Tab::Sell;
    for (int i = 0; i < n; ++i) d.wares.push_back({900 + i, 5, 10, 2, 0, true, "Thing " + std::to_string(i), nullptr});
    return d;
}

shopwin::Data sold(int n) {  // ... and one of each in the cart
    shopwin::Data d = bag(n);
    for (int i = 0; i < n; ++i) shopwin::put(d, i, 1);
    return d;
}

}  // namespace

TEST(shop_window_a_rows_most_by_the_zeny_and_the_weight_left) {
    shopwin::Data d = data();
    CHECK_EQ(shopwin::mostFor(d, 0), (24300 - 17000) / 70);  // the weight left: 104 red potions
    d.zeny = 1000;
    CHECK_EQ(shopwin::mostFor(d, 0), 20);  // the zeny: 20 of 50 z
    d.zeny = 1000000;
    d.cart = {{2, 30}};  // 30 white potions: 36 000 z and 450 of the weight
    CHECK_EQ(shopwin::mostFor(d, 0), (24300 - 17000 - 4500) / 70);
    d.zeny = 10000000;
    CHECK_EQ(shopwin::mostFor(d, 3), shopwin::kMostBought);  // weight not known, money enough: the packet's most
    d.zeny = 1000000;
    CHECK_EQ(shopwin::mostFor(d, 3), (1000000 - 36000) / 40);  // the zeny left beside the white potions
    d.tab = shopwin::Tab::Sell;
    d.wares[1].count = 12;
    CHECK_EQ(shopwin::mostFor(d, 1), 12);  // sold: what the bag holds
    CHECK_EQ(shopwin::mostFor(d, 9), 0);
}

TEST(shop_window_cart_puts_takes_back_and_keeps_within_the_most) {
    shopwin::Data d = data();
    shopwin::put(d, 2, 1);
    shopwin::put(d, 0, 10);
    shopwin::put(d, 2, 29);
    CHECK(d.cart.size() == 2 && d.cart[0].ware == 2 && d.cart[0].amount == 30 && d.cart[1].ware == 0);  // put-in order
    shopwin::put(d, 0, 99999);
    CHECK_EQ(shopwin::amountOf(d.cart, 0), shopwin::mostFor(d, 0));
    shopwin::put(d, 2, -30);  // at 0 the row leaves the cart
    CHECK(d.cart.size() == 1 && shopwin::amountOf(d.cart, 2) == 0);
    shopwin::put(d, 3, -1);  // nothing to take away
    CHECK_EQ(d.cart.size(), 1u);
    shopwin::takeBack(d, 0);  // the whole row back
    CHECK(d.cart.empty());
    d.zeny = 30;
    shopwin::put(d, 0, 1);  // not money enough for one
    CHECK(d.cart.empty());
}

// 3.0.22-beta.7 (a player: «in old client you double click to mark for sell all»; the owner: «делай»): a click on a
// list's row puts one; Ctrl one fewer; sold: Shift or a double click's second click all of it; bought: Shift ten
TEST(shop_window_a_click_puts_one_shift_or_twice_all_sold) {
    using shopwin::Tab;
    CHECK_EQ(shopwin::clickBy(Tab::Buy, false, false, false), 1);
    CHECK_EQ(shopwin::clickBy(Tab::Buy, true, false, false), 10);
    CHECK_EQ(shopwin::clickBy(Tab::Buy, false, false, true), 1);  // bought: a double click two
    CHECK_EQ(shopwin::clickBy(Tab::Buy, false, true, false), -1);
    CHECK_EQ(shopwin::clickBy(Tab::Sell, false, false, false), 1);
    CHECK_EQ(shopwin::clickBy(Tab::Sell, true, false, false), shopwin::kMostBought);
    CHECK_EQ(shopwin::clickBy(Tab::Sell, false, false, true), shopwin::kMostBought);
    CHECK_EQ(shopwin::clickBy(Tab::Sell, false, true, true), -1);
    shopwin::Data d = data();  // a double click on 12 arrows sold: the first click one, the second all 12
    d.tab = Tab::Sell;
    d.wares[1].count = 12;
    shopwin::put(d, 1, shopwin::clickBy(Tab::Sell, false, false, false));
    shopwin::put(d, 1, shopwin::clickBy(Tab::Sell, false, false, true));
    CHECK_EQ(shopwin::amountOf(d.cart, 1), 12);
}

// The keys' row under the shop (no controller): Shift+click after Space's +1 - all of it sold, ten bought
TEST(shop_window_footer_keys_say_shift_click) {
    shopwin::Texts t;
    t.space = "Пробіл", t.click = "клік", t.all = "усе", t.close = "Закрити";
    const std::vector<shopwin::FooterKey> sell = shopwin::footerKeys(t, shopwin::Tab::Sell);
    const std::vector<shopwin::FooterKey> buy = shopwin::footerKeys(t, shopwin::Tab::Buy);
    CHECK_EQ(sell.size(), size_t(8));
    CHECK(sell[2].cap == "Пробіл" && sell[3].cap == "Shift+клік" && sell[3].words == "усе");
    CHECK(buy.size() == 8 && buy[3].cap == "Shift+клік" && buy[3].words == "+10");
    CHECK(sell[7].cap == "Esc" && sell[7].words == "Закрити");
}

TEST(shop_window_the_amount_typed) {
    shopwin::Data d = data();
    d.zeny = 1000;
    shopwin::Edit e;
    shopwin::typeDigit(d, e, 0, '2');  // a ware not in the cart: its row with the amount typed
    CHECK(e.ware == 0 && e.digits == "2" && shopwin::amountOf(d.cart, 0) == 2);
    shopwin::typeDigit(d, e, 0, '5');  // 25 - more than 1000 z buys: the most
    CHECK(e.digits == "20" && shopwin::amountOf(d.cart, 0) == 20);
    shopwin::eraseDigit(d, e);
    CHECK(e.digits == "2" && shopwin::amountOf(d.cart, 0) == 2);
    shopwin::cancelEdit(d, e);  // Esc: as before the typing - it was not in the cart
    CHECK(e.ware == -1 && d.cart.empty());
    shopwin::put(d, 1, 5);
    shopwin::typeDigit(d, e, 1, '3');  // the first digit replaces the amount
    CHECK(shopwin::amountOf(d.cart, 1) == 3 && e.before == 5);
    shopwin::eraseDigit(d, e);  // emptied: kept while typing
    CHECK(d.cart.size() == 1 && shopwin::amountOf(d.cart, 1) == 0);
    shopwin::typeDigit(d, e, 1, '7');
    shopwin::endEdit(d, e);  // Enter: as typed
    CHECK(e.ware == -1 && shopwin::amountOf(d.cart, 1) == 7);
    shopwin::typeDigit(d, e, 1, '0');
    shopwin::endEdit(d, e);  // 0: the row leaves
    CHECK(d.cart.empty());
    shopwin::typeDigit(d, e, 1, '4');
    shopwin::typeDigit(d, e, 0, '1');  // another ware: the first one's typing ends as it was
    CHECK(shopwin::amountOf(d.cart, 1) == 4 && shopwin::amountOf(d.cart, 0) == 1 && e.ware == 0);
}

TEST(shop_window_a_held_button_steps) {
    shopwin::HoldRepeat r;
    CHECK_EQ(r.step(true, 1000), 1);  // the press
    CHECK_EQ(r.step(true, 1100), 0);
    CHECK_EQ(r.step(true, 1400), 1);  // held 0.4 s: one every 80 ms
    CHECK_EQ(r.step(true, 1450), 0);
    CHECK_EQ(r.step(true, 1480), 1);
    CHECK_EQ(r.step(true, 2500), 10);  // held 1.5 s: ten at a time
    CHECK_EQ(r.step(false, 2600), 0);
    CHECK_EQ(r.step(true, 2700), 1);  // a new press
}

TEST(shop_window_sums_money_and_weight) {
    shopwin::Data d = data();
    d.cart = {{2, 30}, {1, 50}, {3, 2}};
    d.zeny = 1482300;
    const shopwin::Sums b = shopwin::sums(d);
    CHECK_EQ(b.total, 36000 + 50 + 80);
    CHECK_EQ(b.zenyAfter, 1482300 - 36130);
    CHECK_EQ(b.weightAfter, 1700 + 450 + 5);  // 30 x 15 + 50 x 0.1; the magnifier's weight not known
    CHECK(b.ok && b.weightPercent == (1700 + 455) * 100 / 2430);
    d.zeny = 36129;
    CHECK(!shopwin::sums(d).ok);  // not money enough
    d.zeny = 1482300, d.weight = 2000;
    CHECK(!shopwin::sums(d).ok);  // past the weight
    d.weight = 1700, d.cart.clear();
    CHECK(!shopwin::sums(d).ok);  // nothing in it
    d.wares[1].price = 0, d.cart = {{1, 1}};
    CHECK(shopwin::sums(d).ok);  // free of charge
    d = data();
    d.tab = shopwin::Tab::Sell;
    d.wares[0].count = 20, d.cart = {{0, 20}};
    d.zeny = 1000, d.weight = 300;
    const shopwin::Sums s = shopwin::sums(d);
    CHECK(s.total == 1000 && s.zenyAfter == 2000 && s.weightAfter == 300 - 140 && s.ok);
    CHECK(shopwin::weightText(70) == "7" && shopwin::weightText(1) == "0.1" && shopwin::weightText(15) == "1.5");
    CHECK(shopwin::money(36000) == "36\xC2\xA0" "000 z");
}

TEST(shop_window_search_finds_by_name) {
    const shopwin::Data d = data();
    CHECK_EQ(shopwin::shownOf(d.wares, "").size(), 4u);
    const std::vector<int> pots = shopwin::shownOf(d.wares, "POT");
    CHECK(pots.size() == 2 && pots[0] == 0 && pots[1] == 2);
    CHECK(shopwin::shownOf(d.wares, "wing").empty());
}

TEST(shop_window_scroll_keeps_the_frame_in_sight) {
    CHECK_EQ(shopwin::scrollFor(0, 3, 10, 40), 0);
    CHECK_EQ(shopwin::scrollFor(15, 0, 10, 40), 6);
    CHECK_EQ(shopwin::scrollFor(12, 5, 10, 40), 5);
    CHECK_EQ(shopwin::scrollFor(2, 7, 10, 8), 0);  // fewer than the rows: no scroll
}

TEST(shop_window_which_shop_the_npc_is) {
    std::vector<refindex::Shop> shops;
    shops.push_back(refindex::Shop{"alberta_in", "Tool Dealer", 182, 97, {{501, 50}, {502, 200}, {1750, 1}}});
    shops.push_back(refindex::Shop{"alberta_in", "Armor Dealer", 180, 15, {{2301, 10}, {2401, 400}}});
    shops.push_back(refindex::Shop{"prontera", "Tool Dealer", 134, 221, {{501, 50}}});
    CHECK_EQ(shopwin::matchShop(shops, "alberta_in", {2301, 2401}, 182, 95), 1);  // by its wares, not the nearest
    CHECK_EQ(shopwin::matchShop(shops, "alberta_in", {}, 181, 20), 1);  // a sale's list: the nearest
    CHECK_EQ(shopwin::matchShop(shops, "alberta_in", {}, 100, 60), -1);  // none near
    CHECK_EQ(shopwin::matchShop(shops, "prontera", {9999}, 134, 220), 2);  // none of its wares: the nearest one
    CHECK_EQ(shopwin::matchShop(shops, "payon", {501}, 134, 220), -1);  // not on this map
}

// ---- 3.0.29-beta.57 ----

TEST(shop_window_the_same_list_keeps_the_cart) {
    const shopwin::Data d = bag(3);
    const auto same = [&d](auto change) {
        std::vector<shopwin::Ware> other = d.wares;
        change(other);
        return shopwin::sameWares(d.wares, other);
    };
    CHECK(same([](auto&) {}));
    CHECK(same([](auto& w) { w[1].price = 99; }));  // a price of its own accord: still that thing
    CHECK(!same([](auto& w) { w[1].count = 1; }));
    CHECK(!same([](auto& w) { w[1].place = 7; }));
    CHECK(!same([](auto& w) { w[1].id = 7; }));
    CHECK(!same([](auto& w) { w.pop_back(); }));
}

TEST(shop_window_all_misc_but_what_is_asked_about) {
    shopwin::Data d = bag(5);
    for (shopwin::Ware& w : d.wares) w.type = 3;  // «Різне»
    d.wares[1].type = 0;    // a potion
    d.wares[2].cards = 1;   // asked about first
    d.wares[3].refine = 5;  // ... too
    shopwin::put(d, 4, 1);
    CHECK_EQ(shopwin::putMisc(d), 2);
    CHECK(shopwin::amountOf(d.cart, 0) == 2 && shopwin::amountOf(d.cart, 4) == 2 && d.cart.size() == 2);
    CHECK_EQ(shopwin::putMisc(d), 0);  // all of it there already
    d.tab = shopwin::Tab::Buy, d.cart.clear();
    CHECK_EQ(shopwin::putMisc(d), 0);
}

TEST(shop_window_the_amount_clicked_waits_for_its_digits) {
    shopwin::Data d = data();
    shopwin::put(d, 1, 5);
    shopwin::Edit e;
    shopwin::beginEdit(d, e, 1);
    CHECK(e.ware == 1 && e.digits.empty() && e.before == 5 && shopwin::amountOf(d.cart, 1) == 5);
    shopwin::typeDigit(d, e, 1, '9');
    shopwin::beginEdit(d, e, 1);  // clicked again: goes on
    CHECK_EQ(e.digits, std::string("9"));
    shopwin::beginEdit(d, e, 0);  // another one's: this as typed
    CHECK(shopwin::amountOf(d.cart, 1) == 9 && e.ware == 0);
    shopwin::endEdit(d, e);  // nothing typed, and it was not in the cart
    CHECK_EQ(d.cart.size(), 1u);
}

TEST(shop_window_frame_moves_over_the_list_and_the_cart) {
    const shopwin::Data d = sold(20);
    shopwin::Show sh;
    CHECK(!sh.framed && shopwin::framedWare(d, sh) == 0);
    shopwin::moveFrame(d, sh, 12);
    CHECK(sh.framed && shopwin::framedWare(d, sh) == 12 && sh.scroll == 3);  // in sight: the tenth row
    shopwin::moveFrame(d, sh, 100000);
    CHECK(shopwin::framedWare(d, sh) == 19 && sh.scroll == 10);
    shopwin::switchPane(d, sh, true);  // the same ware's row in the cart
    CHECK(sh.cartFocus && shopwin::framedWare(d, sh) == 19 && sh.cartScroll == 14);
    shopwin::moveFrame(d, sh, -100000);
    CHECK(shopwin::framedWare(d, sh) == 0 && sh.cartScroll == 0 && sh.scroll == 10);  // the list stands
    shopwin::switchPane(d, sh, false);
    CHECK(!sh.cartFocus && shopwin::framedWare(d, sh) == 0 && sh.scroll == 0);
    sh.search.text = "Thing 1";  // 1 and 10 to 19
    shopwin::moveFrame(d, sh, 2);
    CHECK_EQ(shopwin::framedWare(d, sh), 11);
    sh.search.text = "wing";
    CHECK_EQ(shopwin::framedWare(d, sh), -1);
    shopwin::switchPane(bag(3), sh, true);  // an empty cart: the frame stays in the list
    CHECK(!sh.cartFocus);
}

// A click puts it on the row clicked, and leaves both lists where they are
TEST(shop_window_frame_on_what_is_clicked) {
    const shopwin::Data d = sold(20);
    shopwin::Show sh;
    sh.scroll = 5, sh.cartScroll = 9;
    shopwin::frameOn(d, sh, 13, false);
    CHECK(sh.framed && !sh.cartFocus && sh.ware == 13 && sh.scroll == 5);
    shopwin::frameOn(d, sh, 12, true);
    CHECK(sh.cartFocus && sh.line == 12 && sh.cartScroll == 9 && sh.scroll == 5);
    sh.search.text = "Thing 1";
    shopwin::frameOn(d, sh, 15, false);
    CHECK_EQ(sh.ware, 6);  // its row among the found
}

TEST(shop_window_kept_within_what_there_is) {
    shopwin::Show sh;
    sh.ware = 19, sh.scroll = 10, sh.cartFocus = true, sh.line = 19, sh.cartScroll = 14;
    shopwin::follow(sold(8), sh);
    CHECK(sh.ware == 7 && sh.scroll == 0 && sh.line == 7 && sh.cartScroll == 2 && sh.cartFocus);
    shopwin::follow(bag(8), sh);
    CHECK(sh.line == 0 && sh.cartScroll == 0 && !sh.cartFocus);
    shopwin::follow({}, sh);
    CHECK(sh.ware == 0 && sh.scroll == 0);
}

// Scrolled away from the frame, each stands where it is: only the frame's own moves bring it back
TEST(shop_window_wheel_leaves_the_frame) {
    using shopwin::Part;
    const shopwin::Data d = sold(30);
    shopwin::Show sh;
    shopwin::wheel(d, sh, Part::Ware, false);
    CHECK(sh.scroll == 3 && sh.ware == 0 && sh.cartScroll == 0);
    for (const Part over : {Part::Line, Part::Less, Part::Amount, Part::More, Part::TakeBack, Part::Cart})
        shopwin::wheel(d, sh, over, false);
    CHECK(sh.cartScroll == 6 && sh.scroll == 3);
    shopwin::follow(d, sh);
    CHECK(sh.cartScroll == 6 && sh.scroll == 3);
    shopwin::wheel(d, sh, Part::Line, true);
    shopwin::wheel(d, sh, Part::Body, true);
    CHECK(sh.cartScroll == 5 && sh.scroll == 0);
    for (int i = 0; i < 50; ++i) shopwin::wheel(d, sh, Part::List, false);
    CHECK_EQ(sh.scroll, 20);
}

TEST(shop_window_a_changed_row_of_the_cart_in_sight) {
    const shopwin::Data d = sold(20);
    shopwin::Show sh;
    shopwin::showLine(d, sh, 15);
    CHECK(sh.cartScroll == 10 && sh.scroll == 0);
    sh.cartFocus = true;  // the frame's there: that one stays seen
    shopwin::showLine(d, sh, 0);
    CHECK_EQ(sh.cartScroll, 10);
}

TEST(shop_window_scroll_bars) {
    const shopwin::Data d = sold(40);
    shopwin::Show sh;
    CHECK(shopwin::thumbOf(d, sh, false).size == 0.25f && shopwin::thumbOf(d, sh, true).size == 0.15f);
    shopwin::barTo(d, sh, false, 1);
    shopwin::barTo(d, sh, true, 0.5f);
    CHECK(sh.scroll == 30 && sh.cartScroll == 17);
    CHECK(shopwin::thumbOf(d, sh, false).at == 0.75f);
    CHECK_EQ(shopwin::thumbOf(bag(10), {}, false).size, 0.0f);
    CHECK_EQ(shopwin::thumbOf(bag(10), {}, true).size, 0.0f);
    sh.search.text = "Thing 3";  // 3 and 30 to 39: eleven
    CHECK(shopwin::thumbOf(d, sh, false).size > 0.9f);
}

// A double click whose second press falls on the row beside put all of that one into the sale
TEST(shop_window_twice_on_the_very_same) {
    shopwin::Clicks c;
    CHECK(!c.twice(3, 1000, 500));
    CHECK(c.twice(3, 1400, 500));
    CHECK(!c.twice(3, 1500, 500));  // the third begins anew
    CHECK(!c.twice(4, 1600, 500));
    CHECK(!c.twice(4, 2101, 500));  // too late
    CHECK(!c.twice(-1, 2200, 500) && !c.twice(-1, 2300, 500));
}

TEST(shop_window_a_press_falls_on_the_upper_one) {
    using shopwin::Hit;
    using shopwin::Part;
    shopwin::Layout L;
    L.glass = {0, 0, 100, 100};
    L.spots = {{{Part::More, 7}, {50, 10, 10, 10}},
               {{Part::Line, 7}, {0, 10, 80, 10}},
               {{Part::Cart, -1}, {0, 10, 80, 60}}};
    CHECK((shopwin::hitTest(L, 55, 15) == Hit{Part::More, 7}));
    CHECK((shopwin::hitTest(L, 5, 15) == Hit{Part::Line, 7}));
    CHECK((shopwin::hitTest(L, 5, 45) == Hit{Part::Cart, -1}));
    CHECK((shopwin::hitTest(L, 95, 95) == Hit{Part::Body, -1}));
    CHECK((shopwin::hitTest(L, 105, 95) == Hit{}));
    CHECK(shopwin::boxOf(L, {Part::Line, 7}).w == 80 && shopwin::boxOf(L, {Part::Line, 8}).w == 0);
    CHECK(shopwin::ofCart(Part::Line) && shopwin::ofCart(Part::TakeBack) && !shopwin::ofCart(Part::Ware));
    CHECK(!shopwin::ofCart(Part::ListBar) && !shopwin::ofCart(Part::Etc));
}
