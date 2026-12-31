// 3.0.11-beta.116 (the windows plan's stage 7, «Обмін»): the trade redrawn (core/trade_window) - two sides of ten
// cells, the zeny under each, the buttons by the trade's state, the partner's changes after your «Готово» in red
#include <string>

#include "core/trade_window.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

tradewin::Thing thing(int id, int count, const std::string& name) {
    tradewin::Thing x;
    x.id = id;
    x.count = count;
    x.name = name;
    return x;
}

}  // namespace

TEST(trade_window_layout_two_sides) {
    const tradewin::Layout L = tradewin::layout(0, 0, 1.0f);
    CHECK(L.w > 0 && L.h > 0);
    CHECK(L.cells[0].x < L.cells[10].x && L.cells[4].x + L.cells[4].w <= L.cells[10].x);  // yours left of theirs
    CHECK(L.cells[5].y > L.cells[0].y && L.cells[15].y > L.cells[10].y);                    // two rows of five
    const float line = (L.mineHead.x + L.mineHead.w + L.theirHead.x) / 2;  // the line between them, 8 off both
    CHECK(line - (L.cells[4].x + L.cells[4].w) >= 7.9f && line - (L.zenyField.x + L.zenyField.w) >= 7.9f);
    CHECK(L.cells[10].x - line >= 7.9f);
    CHECK(L.buttons[0].x < L.buttons[1].x && L.buttons[1].x < L.buttons[2].x);
    const auto at = [&](const panel::Box& b) { return tradewin::hitTest(L, b.x + b.w / 2, b.y + b.h / 2); };
    CHECK(at(L.cells[0]).part == tradewin::Part::Cell && at(L.cells[0]).index == 0);
    CHECK(at(L.cells[12]).part == tradewin::Part::Cell && at(L.cells[12]).index == 12);
    CHECK(at(L.zenyField).part == tradewin::Part::Zeny);
    CHECK(at(L.buttons[1]).part == tradewin::Part::Button && at(L.buttons[1]).index == 1);
    CHECK(at(L.close).part == tradewin::Part::Close);
    CHECK(tradewin::hitTest(L, L.title.x + 30, L.title.y + 10).part == tradewin::Part::Title);
    CHECK(tradewin::hitTest(L, -5, -5).part == tradewin::Part::None);
}

TEST(trade_window_buttons_by_the_trades_state) {
    tradewin::Side me, them;
    CHECK(tradewin::canReady(me) && !tradewin::canTrade(me, them, false));
    me.ready = true;
    CHECK(!tradewin::canReady(me) && !tradewin::canTrade(me, them, false));  // the partner not ready yet
    them.ready = true;
    CHECK(tradewin::canTrade(me, them, false) && !tradewin::canTrade(me, them, true));  // pressed once
}

// 3.0.29-beta.54 (seen live 31.12): zeny offered by the game's own field stopped the trade - no other sum, no thing
// could be offered after it, as the game waits for an answer the server gives only at «Готово». Ours is a packet of
// our own: the whole sum each time (the server keeps the last), a refused one taken back
TEST(trade_zeny_offered_again_and_lowered) {
    tradewin::ZenyOffer z;
    CHECK_EQ(z.now(), 0LL);
    CHECK_EQ(z.sumOf("", 500), 0LL);     // nothing typed
    CHECK_EQ(z.sumOf("10", 500), 10LL);
    CHECK_EQ(z.sumOf("900", 500), 500LL);  // no more than there is
    CHECK_EQ(z.sumOf("9999999999", 2000000000), 2000000000LL);
    CHECK_EQ(z.sumOf("10", 0), 0LL);
    z.sent(10);
    CHECK_EQ(z.now(), 10LL);
    CHECK_EQ(z.sumOf("10", 500), 0LL);  // the server has it already
    CHECK_EQ(z.sumOf("15", 500), 15LL);
    z.sent(15);
    CHECK_EQ(z.sumOf("5", 500), 5LL);  // less than before
    z.sent(5);
    CHECK_EQ(z.now(), 5LL);
    z.clear();  // another trade
    CHECK_EQ(z.now(), 0LL);
}

// The server says no only to a sum past what the partner can hold, and says nothing to one it takes: of the sums sent
// the greatest is the refused one, whatever was sent after it
TEST(trade_zeny_a_refused_sum_is_taken_back) {
    tradewin::ZenyOffer z;
    z.sent(10);
    z.sent(900000000);
    z.refused();
    CHECK_EQ(z.now(), 10LL);
    z.sent(900000000);
    z.sent(20);  // typed before the answer came
    z.refused();
    CHECK_EQ(z.now(), 20LL);
    z.refused();
    z.refused();
    CHECK_EQ(z.now(), 0LL);
    z.refused();  // none left: nothing happens
    CHECK_EQ(z.now(), 0LL);
}

// What is shown as yours: the offer, the game's own sum once it has one (from «Готово» on); what the game is to add at
// the server's answer to «Готово» - it adds what it sent last, a thing's count too (one carrot made a zeny of it)
TEST(trade_zeny_the_games_own_sums) {
    tradewin::ZenyOffer z;
    CHECK_EQ(z.shown(0), 0LL);
    CHECK_EQ(z.toAdd(0), 0LL);  // none offered: nothing of a thing's count
    z.sent(1500);
    CHECK_EQ(z.shown(0), 1500LL);
    CHECK_EQ(z.toAdd(0), 1500LL);
    CHECK_EQ(z.shown(1500), 1500LL);
    CHECK_EQ(z.toAdd(1500), 0LL);  // counted already
    CHECK_EQ(z.shown(70), 70LL);   // offered by the game's own window
}

TEST(trade_window_the_partners_changes_after_your_ready) {
    tradewin::Side before, now;
    now.slots[0] = thing(1101, 1, "Sword");
    tradewin::Late late = tradewin::watchLate(before, now, false, tradewin::Late{});
    CHECK(!late.any());  // before your «Готово»: an ordinary offer
    before = now;
    now.slots[1] = thing(909, 10, "Jellopy");
    now.zeny = 5000;
    late = tradewin::watchLate(before, now, true, late);
    CHECK(late.slots[1] && late.zeny && !late.slots[0] && late.any());
    before = now;
    late = tradewin::watchLate(before, now, true, late);  // nothing new: the marks stay
    CHECK(late.slots[1] && late.zeny);
}


// 3.0.24-beta.24 (docs/superpowers/specs/2026-11-27-item-windows-redesign-design.md, «Обмін»: «красной рамкой — то,
// что другой положил (и зени, что выставил) за 5 с до своего «Готово»»; the plan's task 10): each of the partner's
// slots and their zeny keep when they last changed; at your «Готово» what changed within 5 s before it turns red
TEST(trade_window_the_partners_changes_just_before_your_ready) {
    tradewin::Side before, now;
    tradewin::Changed c;
    now.slots[0] = thing(1201, 1, "Knife");
    c = tradewin::stamp(before, now, 10000, c);  // the knife at 10 s
    before = now;
    now.slots[1] = thing(501, 5, "Red Potion");
    c = tradewin::stamp(before, now, 14000, c);  // the potions at 14 s
    before = now;
    now.zeny = 250000;
    c = tradewin::stamp(before, now, 15500, c);  // the zeny at 15.5 s
    const tradewin::Late l = tradewin::lateBefore(c, 17000, tradewin::Late{});  // your «Готово» at 17 s
    CHECK(!l.slots[0] && l.slots[1] && l.zeny && !l.slots[2]);  // 7 s before - not; 3 s and 1.5 s - red
    CHECK(!tradewin::lateBefore(tradewin::Changed{}, 17000, tradewin::Late{}).any());  // nothing changed
    const tradewin::Changed same = tradewin::stamp(now, now, 30000, c);  // a read with no change keeps the times
    CHECK(same.slots[1] == 14000u && same.zeny == 15500u && same.slots[0] == 10000u);
    tradewin::Late was;
    was.slots[3] = true;
    CHECK(tradewin::lateBefore(c, 17000, was).slots[3]);  // the marks already there stay
}
