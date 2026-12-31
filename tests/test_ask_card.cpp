// 3.0.11-beta.150 (the owner: «сделай все без остановки, в инлайн режиме» - task 2 of the remaining windows): the
// game's small windows as one card (core/ask_card) - a trade's, a party's, a guild's, a friend's request with accept
// and decline, an NPC's number or text with its field and OK
#include <string>
#include <vector>

#include "core/ask_card.hpp"
#include "test.hpp"

using namespace uagfx;

// A request: accept and decline, the game's own buttons 0x76 and 0x77; an input: its OK (0x76)
TEST(ask_card_buttons_by_kind) {
    using B = askcard::Button;
    for (const askcard::Kind k : {askcard::Kind::Trade, askcard::Kind::Party, askcard::Kind::Guild,
                                  askcard::Kind::Friend, askcard::Kind::Alliance}) {
        CHECK(askcard::request(k));
        CHECK((askcard::buttons(k) == std::vector<B>{B::Accept, B::Decline}));
    }
    CHECK(!askcard::request(askcard::Kind::Number) && !askcard::request(askcard::Kind::Text));
    CHECK((askcard::buttons(askcard::Kind::Number) == std::vector<B>{B::Ok}));
    CHECK(askcard::gameButton(B::Accept) == 0x76 && askcard::gameButton(B::Decline) == 0x77);
    CHECK(askcard::gameButton(B::Ok) == 0x76);
}

// What Esc and the controller's B press of each pair, the other one the card's main button
TEST(ask_card_the_button_that_refuses) {
    using B = askcard::Button;
    for (const B b : {B::Decline, B::No, B::Cancel}) CHECK(askcard::refuses(b));
    for (const B b : {B::Accept, B::Ok, B::Yes}) CHECK(!askcard::refuses(b));
}

// 3.0.11-beta.170 (R-KD2UQQ: «Failed to Connect to Server.» 29 times over half a second - the game's login asks for its
// box again each turn while one is up; the game answers such a call at once and adds its line only when the call asks
// for that, its fourth argument): the box's words after a call - a new box its own; another call while one is up: the
// line added only when asked, else the words as they were
TEST(ask_card_the_box_words_after_another_call) {
    CHECK(askcard::boxWords("", "Unregistered ID.", false, false) == "Unregistered ID.");
    CHECK(askcard::boxWords("Old.", "Unregistered ID.", false, true) == "Unregistered ID.");  // a new box
    const std::string once = "Failed to Connect to Server.";
    CHECK(askcard::boxWords(once, once, true, false) == once);
    CHECK(askcard::boxWords("A line.", "Another.", true, true) == "A line.\nAnother.");
    CHECK(askcard::boxWords("A line.", "", true, true) == "A line.");
}

// 3.0.18-beta.190 (the tester: «жму ентер не кидає на склад, а мишкою на Готово - все перекине»): Enter on a count
// takes the most when its field is empty, as «Готово» does; the player's digits stay as they are
TEST(ask_card_enter_on_an_empty_count_takes_the_most) {
    CHECK_EQ(askcard::onEnter("", 57), std::string("57"));
    CHECK_EQ(askcard::onEnter("  ", 57), std::string("57"));
    CHECK_EQ(askcard::onEnter("10", 57), std::string());   // typed: the game's own Enter takes it
    CHECK_EQ(askcard::onEnter("0", 57), std::string());
    CHECK_EQ(askcard::onEnter("", 0), std::string());      // nothing known to take
    CHECK_EQ(askcard::onEnter("", -1), std::string());
}
