// 3.0.29-beta.70 (R-9F5ZP6): two NPCs at once - the talk that waits keeps its window, the server is never left waiting
#include <cstdint>

#include "core/npc_turns.hpp"
#include "test.hpp"

using namespace uagfx::npcturns;

namespace {

constexpr uint32_t kHealer = 1100010971, kBlesser = 1100011263;

bool asItCame(const Turn& t) { return !t.hidden && !t.aside && !t.as && !t.closed; }
Turns waiting(Wait what, uint32_t npc = kHealer) {
    Turns t;
    t.waits(what, npc);
    return t;
}

}  // namespace

TEST(npc_turns_one_talk_goes_as_it_comes) {
    Turns t;
    CHECK(asItCame(t.words(kHealer, false, false)));
    CHECK(t.wait() == Wait::None && t.npc() == 0);
    t.waits(Wait::Next, kHealer);
    CHECK(t.wait() == Wait::Next && t.npc() == kHealer);
    t.answered(kHealer);
    CHECK(t.wait() == Wait::None && t.npc() == 0);
    CHECK(asItCame(t.words(kHealer, false, true)));
    t.waits(Wait::Menu, kHealer);
    t.answered(kHealer);
    CHECK(asItCame(t.words(kHealer, false, true)));
    CHECK(asItCame(t.ends(kHealer, false, true)));  // its «Close»: waited for as well - a script may go on after it
    CHECK(t.wait() == Wait::Close && t.npc() == kHealer);
    t.answered(kHealer);
    CHECK(t.wait() == Wait::None);
}

// The case of the report: a blessing under way, the Healer spoken to, the blessing's «Done! Good luck!» and its end
TEST(npc_turns_the_waiting_talk_keeps_its_window) {
    for (const Wait what : {Wait::Next, Wait::Menu, Wait::Number, Wait::Line, Wait::Close}) {
        Turns t = waiting(what);
        const Turn said = t.words(kBlesser, true, true);
        CHECK(said.aside && !said.hidden && !said.closed);
        CHECK_EQ(said.as, kHealer);  // the window's «Close» closes the one that waits
        const Turn over = t.ends(kBlesser, true, true);
        CHECK(over.hidden && !over.aside && !over.as);
        CHECK_EQ(over.closed, kBlesser);  // a script may wait for it: answered at once
        CHECK(t.wait() == what && t.npc() == kHealer);
        t.answered(kBlesser);
        CHECK(t.npc() == kHealer);
        t.answered(kHealer);
        CHECK(t.npc() == 0);
        CHECK(asItCame(t.words(kBlesser, false, true)) && asItCame(t.ends(kBlesser, false, true)));
    }
}

// The server forgets the one it waited for when another asks something itself
TEST(npc_turns_another_that_asks_takes_the_window) {
    for (const Wait what : {Wait::Next, Wait::Menu, Wait::Number, Wait::Line}) {
        Turns t = waiting(Wait::Next);
        CHECK_EQ(t.words(kBlesser, true, true).as, kHealer);
        t.waits(what, kBlesser);
        CHECK(t.wait() == what && t.npc() == kBlesser);
        t.answered(kHealer);  // the menu of the one forgotten, still on the screen
        CHECK(t.npc() == kBlesser);
        t.answered(kBlesser);
        CHECK(t.npc() == 0);
    }
}

// One NPC's script run twice - blessed, and spoken to again while it sleeps: its first run ends, the second one waits;
// no «closed» for it, the server would take that for the one that waits
TEST(npc_turns_the_same_npc_twice) {
    Turns t = waiting(Wait::Next, kBlesser);
    const Turn said = t.words(kBlesser, true, true);
    CHECK(said.aside && !said.as && !said.hidden && !said.closed);
    const Turn over = t.ends(kBlesser, true, true);
    CHECK(over.hidden && !over.closed && !over.as);
    CHECK(t.wait() == Wait::Next && t.npc() == kBlesser);
    t = waiting(Wait::Close, kBlesser);  // at its own «Close» it is that button once more
    CHECK(asItCame(t.ends(kBlesser, true, true)));
    CHECK(t.wait() == Wait::Close && t.npc() == kBlesser);
}

// A menu alone (a Kafra's), no words of its own: the window another's words bring has nothing but their «Close» -
// shown, and the one that waits behind it
TEST(npc_turns_a_menu_without_words) {
    Turns t = waiting(Wait::Menu);
    CHECK_EQ(t.words(kBlesser, true, false).as, kHealer);
    CHECK_EQ(t.words(kBlesser, true, true).as, kHealer);  // two lines of them
    const Turn over = t.ends(kBlesser, true, true);
    CHECK(!over.hidden);
    CHECK_EQ(over.closed, kBlesser);
    CHECK(t.wait() == Wait::Menu && t.npc() == kHealer);
    t.answered(kHealer);
    t.waits(Wait::Next, kHealer);  // its own page now
    CHECK_EQ(t.words(kBlesser, true, true).as, kHealer);
    CHECK(t.ends(kBlesser, true, true).hidden);
}

// Another's question is a talk of its own: nothing of the one before it stays - neither whose words made the window
// nor how long its own has been away
TEST(npc_turns_a_new_question_starts_anew) {
    Turns t;
    t.waits(Wait::Menu, kHealer);
    t.words(kBlesser, true, false);  // a window of the blesser's words alone
    t.waits(Wait::Next, kBlesser);   // and the blesser asks in it
    CHECK(t.ends(kHealer, true, true).hidden);
    t.waits(Wait::Next, kHealer);
    CHECK_EQ(t.lost(false, 1000), 0u);
    t.waits(Wait::Next, kBlesser);
    CHECK_EQ(t.lost(false, 1000 + kGoneMs), 0u);
    CHECK_EQ(t.lost(false, 1000 + 2 * kGoneMs), kBlesser);
}

// The game shows no «Close» without words before it, and nobody presses it: a script that waits for it waited for good
TEST(npc_turns_an_end_with_no_words) {
    Turns t;
    const Turn over = t.ends(kHealer, false, false);
    CHECK(!over.hidden && !over.as);
    CHECK_EQ(over.closed, kHealer);
    CHECK(t.wait() == Wait::None && t.npc() == 0);
}

// Died in a talk: the game took its windows away
TEST(npc_turns_a_talk_left_without_its_window_is_closed) {
    Turns t = waiting(Wait::Next);
    CHECK_EQ(t.lost(true, 1000), 0u);
    CHECK_EQ(t.lost(false, 1100), 0u);
    CHECK_EQ(t.lost(false, 1100 + kGoneMs - 1), 0u);
    CHECK_EQ(t.lost(true, 1100 + kGoneMs), 0u);  // there again: counted anew
    CHECK_EQ(t.lost(false, 3000), 0u);
    CHECK_EQ(t.lost(false, 3000 + kGoneMs - 1), 0u);
    CHECK_EQ(t.lost(false, 3000 + kGoneMs), kHealer);
    CHECK(t.wait() == Wait::None && t.npc() == 0);
    CHECK_EQ(t.lost(false, 9000), 0u);  // once
    t.waits(Wait::Menu, kHealer);
    CHECK_EQ(t.lost(false, 9100), 0u);
    t.answered(kHealer);
    CHECK_EQ(t.lost(false, 9900), 0u);
    t.waits(Wait::Menu, kBlesser);
    CHECK_EQ(t.lost(false, 9950), 0u);  // the count is each talk's own
}

// ... and what comes meanwhile goes as it comes: an answer may be on its way
TEST(npc_turns_hands_off_without_its_window) {
    Turns t = waiting(Wait::Next);
    CHECK_EQ(t.lost(false, 1000), 0u);
    CHECK(asItCame(t.words(kBlesser, false, false)) && asItCame(t.ends(kBlesser, false, true)));
    CHECK(t.wait() == Wait::Next && t.npc() == kHealer);
    CHECK_EQ(t.lost(false, 1000 + kGoneMs), kHealer);
}

TEST(npc_turns_a_map_starts_anew) {
    Turns t = waiting(Wait::Menu);
    CHECK_EQ(t.words(kBlesser, true, false).as, kHealer);
    t.forget();
    CHECK(t.wait() == Wait::None && t.npc() == 0);
    CHECK(asItCame(t.words(kBlesser, false, false)) && asItCame(t.ends(kBlesser, false, true)));
}
