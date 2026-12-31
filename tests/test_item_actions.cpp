#include "core/item_actions.hpp"

#include "test.hpp"

using namespace uagfx;
namespace ia = uagfx::itemactions;
namespace is = uagfx::itemstate;

namespace {
uint32_t amountIn(const itempackets::Bytes& b, size_t at) {
    return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
}
}  // namespace

// 3.0.24-beta.4 (stage 1 «Склад»; the design: «одно нажатие — одно действие»): a cell asked again while its first
// waits sends nothing
TEST(item_actions_one_press_one_packet) {
    ia::Queue q;
    itempackets::Bytes out;
    CHECK(q.ask(ia::Kind::ToStorage, 5, 3, 10, true, 0, out) == ia::Result::Sent);
    CHECK_EQ(out.size(), size_t(14));
    CHECK(q.waiting(is::Where::Bag, 5));
    itempackets::Bytes again;
    CHECK(q.ask(ia::Kind::ToStorage, 5, 3, 10, true, 10, again) == ia::Result::Busy);
    CHECK(again.empty());
    CHECK(q.ask(ia::Kind::ToStorage, 6, 1, 1, true, 10, again) == ia::Result::Sent);
}

// the server's answer ends the wait: the bag's thing out at that index (into the storage), the storage's (out of it)
TEST(item_actions_done_by_the_servers_answer) {
    ia::Queue q;
    itempackets::Bytes out;
    q.ask(ia::Kind::ToStorage, 5, 3, 10, true, 0, out);
    q.ask(ia::Kind::FromStorage, 9, 2, 2, true, 0, out);
    CHECK(q.onChange(is::Change{is::Where::Bag, 7, -1}) == ia::Outcome::None);  // another cell
    CHECK(q.onChange(is::Change{is::Where::Bag, 5, -3}) == ia::Outcome::Done);
    CHECK(!q.waiting(is::Where::Bag, 5));
    CHECK(q.onChange(is::Change{is::Where::Storage, 9, -2}) == ia::Outcome::Done);
    CHECK(!q.waiting(is::Where::Storage, 9));
}

// no answer in 2 s: the cell free again, the wait told as timed out
TEST(item_actions_timeout_frees_the_cell) {
    ia::Queue q;
    itempackets::Bytes out;
    q.ask(ia::Kind::ToStorage, 5, 3, 10, true, 1000, out);
    CHECK(q.tick(1000 + ia::kTimeoutMs - 1) == ia::Outcome::None);
    CHECK(q.tick(1000 + ia::kTimeoutMs) == ia::Outcome::TimedOut);
    CHECK(!q.waiting(is::Where::Bag, 5));
}

// never more than there is; nothing there - nothing sent; no connection - nothing sent
TEST(item_actions_never_more_than_there_is) {
    ia::Queue q;
    itempackets::Bytes out;
    CHECK(q.ask(ia::Kind::ToStorage, 5, 50, 7, true, 0, out) == ia::Result::Sent);
    CHECK_EQ(amountIn(out, 10), 7u);
    itempackets::Bytes none;
    CHECK(q.ask(ia::Kind::FromStorage, 3, 1, 0, true, 0, none) == ia::Result::NothingToMove);
    CHECK(q.ask(ia::Kind::FromStorage, 4, 1, 1, false, 0, none) == ia::Result::NotConnected);
    CHECK(none.empty());
}

// the storage closed while a take waits: the wait dropped, the cell free
TEST(item_actions_closed_storage_drops_the_waiting) {
    ia::Queue q;
    itempackets::Bytes out;
    q.ask(ia::Kind::FromStorage, 9, 2, 2, true, 0, out);
    is::Change closed;
    closed.where = is::Where::Storage;
    closed.closed = true;
    CHECK(q.onChange(closed) == ia::Outcome::Dropped);
    CHECK(!q.waiting(is::Where::Storage, 9));
}

// 3.0.24-beta.8 (stage 2 «Візок»): each cart move ends by its leaving side's answer
TEST(item_actions_cart_moves_end_by_their_leaving_side) {
    ia::Queue q;
    itempackets::Bytes out;
    CHECK(q.ask(ia::Kind::ToCart, 5, 2, 2, true, 0, out) == ia::Result::Sent);
    CHECK(q.waiting(is::Where::Bag, 5));
    CHECK(q.ask(ia::Kind::FromCart, 6, 1, 1, true, 0, out) == ia::Result::Sent);
    CHECK(q.waiting(is::Where::Cart, 6));
    CHECK(q.ask(ia::Kind::StorageToCart, 7, 1, 1, true, 0, out) == ia::Result::Sent);
    CHECK(q.waiting(is::Where::Storage, 7));
    CHECK(q.ask(ia::Kind::CartToStorage, 8, 1, 1, true, 0, out) == ia::Result::Sent);
    CHECK(q.waiting(is::Where::Cart, 8));
    CHECK(q.onChange(is::Change{is::Where::Cart, 6, -1}) == ia::Outcome::Done);
    CHECK(q.onChange(is::Change{is::Where::Cart, 8, -1}) == ia::Outcome::Done);
    CHECK(q.onChange(is::Change{is::Where::Bag, 5, -2}) == ia::Outcome::Done);
    CHECK(q.onChange(is::Change{is::Where::Storage, 7, -1}) == ia::Outcome::Done);
    is::Change gone;
    gone.where = is::Where::Cart;
    gone.closed = true;
    q.ask(ia::Kind::FromCart, 9, 1, 1, true, 0, out);
    CHECK(q.onChange(gone) == ia::Outcome::Dropped);  // the cart emptied: its waits end
}

// 3.0.24-beta.9 (stage 3 «Магазин»): one deal at a time; its answer ends it - 0 done, else refused with its reason
TEST(item_actions_npc_deal_one_at_a_time_and_its_answer) {
    ia::Queue q;
    itempackets::Bytes out;
    CHECK(q.askDeal(true, {{501, 10}}, true, 0, out) == ia::Result::Sent);
    CHECK_EQ(out.size(), size_t(8));
    itempackets::Bytes again;
    CHECK(q.askDeal(true, {{501, 1}}, true, 0, again) == ia::Result::Busy);
    is::Change answer;
    answer.where = is::Where::Shop;
    answer.result = 1;  // not enough zeny
    CHECK(q.onChange(answer) == ia::Outcome::Refused);
    CHECK_EQ(q.lastResult(), 1);
    CHECK(q.askDeal(false, {{7, 3}}, true, 0, out) == ia::Result::Sent);
    answer.result = 0;
    CHECK(q.onChange(answer) == ia::Outcome::Done);
    CHECK(q.askDeal(true, {}, true, 0, out) == ia::Result::NothingToMove);
    CHECK(q.askDeal(true, {{501, 1}}, false, 0, out) == ia::Result::NotConnected);
}

TEST(item_state_npc_deal_answers) {
    is::State s;
    const std::vector<uint8_t> bought{0xca, 0x00, 0x02}, sold{0xcb, 0x00, 0x00};
    auto c = s.feed(bought.data(), bought.size());
    CHECK(c && c->where == is::Where::Shop && c->result == 2);
    c = s.feed(sold.data(), sold.size());
    CHECK(c && c->where == is::Where::Shop && c->result == 0);
}

// 3.0.24-beta.18 (stage 4 «Лавка»): the purchase has no answer of its own when it goes through - the things coming
// into the bag end it; 0x0135 refuses it (1 zeny, 2 weight, 4 the shop has not so many)
TEST(item_actions_vend_purchase_ends_by_the_bag_or_its_refusal) {
    ia::Queue q;
    itempackets::Bytes out;
    CHECK(q.askVend(2000123, {{5, 3}}, true, 0, out) == ia::Result::Sent);
    CHECK_EQ(out.size(), size_t(12));
    is::Change came;
    came.where = is::Where::Bag;
    came.index = 7;
    came.delta = 3;
    CHECK(q.onChange(came) == ia::Outcome::Done);
    CHECK(q.onChange(came) == ia::Outcome::None);  // nothing waits now: a pickup is no answer
    CHECK(q.askVend(2000123, {{5, 3}}, true, 0, out) == ia::Result::Sent);
    is::Change no;
    no.where = is::Where::Shop;
    no.result = 4;
    CHECK(q.onChange(no) == ia::Outcome::Refused);
    CHECK_EQ(q.lastResult(), 4);
}

// 3.0.25-beta.2 (R-GX33QA): only «Лавка»'s purchase keeps its answer for its window to take, once. An NPC deal's
// answer is never kept: the NPC shop ends its deal as it sends (as the game's own OK does), and an answer left over
// was taken by the next shop opened - an NPC's or a player's - as its own: that shop closed at once
TEST(item_actions_only_the_vend_purchase_keeps_its_answer) {
    ia::Queue q;
    itempackets::Bytes out;
    is::Change answer;
    answer.where = is::Where::Shop;
    answer.result = 0;
    CHECK(q.askDeal(true, {{611, 1}}, true, 0, out) == ia::Result::Sent);
    CHECK(q.onChange(answer) == ia::Outcome::Done);
    CHECK_EQ(q.takeVendAnswer(), -2);  // the NPC deal's: not kept
    CHECK(q.askVend(2000123, {{5, 3}}, true, 0, out) == ia::Result::Sent);
    is::Change came;
    came.where = is::Where::Bag;
    came.index = 7;
    came.delta = 3;
    CHECK(q.onChange(came) == ia::Outcome::Done);
    CHECK_EQ(q.takeVendAnswer(), 0);   // bought
    CHECK_EQ(q.takeVendAnswer(), -2);  // taken once
    CHECK(q.askVend(2000123, {{5, 3}}, true, 0, out) == ia::Result::Sent);
    answer.result = 4;
    CHECK(q.onChange(answer) == ia::Outcome::Refused);
    CHECK_EQ(q.takeVendAnswer(), 4);
    CHECK(q.askVend(2000123, {{5, 3}}, true, 0, out) == ia::Result::Sent);
    CHECK(q.tick(ia::kTimeoutMs + 5) == ia::Outcome::TimedOut);
    CHECK_EQ(q.takeVendAnswer(), -1);  // unanswered
    CHECK(q.askDeal(false, {{7, 3}}, true, 0, out) == ia::Result::Sent);
    CHECK(q.tick(ia::kTimeoutMs + 5) == ia::Outcome::TimedOut);
    CHECK_EQ(q.takeVendAnswer(), -2);  // the NPC deal's time-out: not kept either
    // a new purchase's answer is its own: one left from before is gone with it, and with another map
    CHECK(q.askVend(2000123, {{5, 3}}, true, 0, out) == ia::Result::Sent);
    answer.result = 1;
    CHECK(q.onChange(answer) == ia::Outcome::Refused);
    CHECK(q.askVend(2000123, {{5, 1}}, true, 0, out) == ia::Result::Sent);
    CHECK_EQ(q.takeVendAnswer(), -2);
    CHECK(q.onChange(came) == ia::Outcome::Done);
    q.dropAll();
    CHECK_EQ(q.takeVendAnswer(), -2);
}

TEST(item_state_vend_refusal) {
    is::State s;
    const std::vector<uint8_t> refused{0x35, 0x01, 0x07, 0x00, 0x03, 0x00, 0x01};
    auto c = s.feed(refused.data(), refused.size());
    CHECK(c && c->where == is::Where::Shop && c->result == 1);
}

// 3.0.24-beta.20 (part 2 task 2): «Речі»'s use, wear, take off and drop - one press one packet, ended by the server's
// answer at that cell (Done, Refused by its result), or freed after kTimeoutMs
TEST(item_actions_use_equip_drop_wait_for_their_answers) {
    ia::Queue q;
    itempackets::Bytes out;
    CHECK(q.askUse(7, 2000123, true, 1000, out) == ia::Result::Sent && out == itempackets::useItem(7, 2000123));
    CHECK(q.askUse(7, 2000123, true, 1100, out) == ia::Result::Busy);  // the same cell waits
    CHECK(q.waiting(is::Where::Bag, 7));
    CHECK(q.onChange(is::Change{is::Where::Bag, 7, -1}) == ia::Outcome::Done);
    CHECK(q.askEquip(9, 2, true, 2000, out) == ia::Result::Sent && out == itempackets::equip(9, 2));
    is::Change no{is::Where::Bag, 9, 0};
    no.result = 1;
    CHECK(q.onChange(no) == ia::Outcome::Refused);
    CHECK(q.askUnequip(9, true, 2500, out) == ia::Result::Sent && out == itempackets::unequip(9));
    is::Change off{is::Where::Bag, 9, 0};
    off.result = 0;
    CHECK(q.onChange(off) == ia::Outcome::Done);
    CHECK(q.askDrop(5, 3, 10, true, 3000, out) == ia::Result::Sent && out == itempackets::drop(5, 3));
    CHECK(q.tick(3000 + ia::kTimeoutMs + 1) == ia::Outcome::TimedOut);
    CHECK(!q.waiting(is::Where::Bag, 5));
    CHECK(q.askDrop(5, 30, 10, true, 6000, out) == ia::Result::Sent && out == itempackets::drop(5, 10));  // cut
    CHECK(q.askDrop(6, 3, 0, true, 6100, out) == ia::Result::NothingToMove);
    CHECK(q.askUse(8, 1, false, 7000, out) == ia::Result::NotConnected);
}

// 3.0.29-beta.55: the arrows' own answer ends the wear that waits at their place, and nothing else - it comes at every
// login too, whatever is on its way then
TEST(item_actions_arrows_worn_end_their_wear_alone) {
    ia::Queue q;
    itempackets::Bytes out;
    is::Change arrows{is::Where::Bag, 16, 0};
    arrows.result = 0;
    CHECK(q.onChange(arrows) == ia::Outcome::None);
    CHECK(q.askEquip(16, 0x8000, true, 1000, out) == ia::Result::Sent);
    CHECK(q.onChange(arrows) == ia::Outcome::Done && !q.waiting(is::Where::Bag, 16));
    CHECK(q.askDrop(16, 5, 100, true, 2000, out) == ia::Result::Sent);
    CHECK(q.onChange(arrows) == ia::Outcome::None && q.waiting(is::Where::Bag, 16));
}

// 3.0.29-beta.52: the side a move puts the thing into - whose room says how many of it fit
TEST(item_actions_the_side_a_thing_comes_to) {
    using K = itemactions::Kind;
    using W = itemstate::Where;
    CHECK(itemactions::arriving(K::FromStorage) == W::Bag && itemactions::arriving(K::FromCart) == W::Bag);
    CHECK(itemactions::arriving(K::ToStorage) == W::Storage && itemactions::arriving(K::CartToStorage) == W::Storage);
    CHECK(itemactions::arriving(K::ToCart) == W::Cart && itemactions::arriving(K::StorageToCart) == W::Cart);
    for (const K k : {K::ToStorage, K::FromStorage, K::ToCart, K::FromCart, K::StorageToCart, K::CartToStorage})
        CHECK(itemactions::arriving(k) != itemactions::leaving(k));
}
