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

// 3.0.29-beta.59: the game's message box by its keys - Enter's button at first the one the game's own Enter answers
// (yes of «quit?», no of «delete the homunculus?»), Esc always the refusing one; each button told the key it has
TEST(ask_card_the_keys_of_a_question) {
    using K = askcard::Kind;
    CHECK_EQ(askcard::enterButton(K::Question, 0x79), size_t(0));  // yes
    CHECK_EQ(askcard::enterButton(K::Question, 0x7A), size_t(1));  // no
    CHECK_EQ(askcard::enterButton(K::Question, 0x75), size_t(0));  // none of its own
    CHECK_EQ(askcard::enterButton(K::Choice, 0x77), size_t(1));
    CHECK_EQ(askcard::enterButton(K::Message, 0x76), size_t(0));
    CHECK_EQ(askcard::refusing(K::Question), size_t(1));
    CHECK_EQ(askcard::refusing(K::Choice), size_t(1));
    CHECK_EQ(askcard::refusing(K::Message), size_t(0));  // the only one: Esc closes a message too
    const auto keys = [](K k, size_t chosen) {
        std::string out;
        for (size_t i = 0; i < askcard::buttons(k).size(); ++i) out += std::string(askcard::keyOn(k, i, chosen)) + "|";
        return out;
    };
    CHECK_EQ(keys(K::Question, 0), std::string("Enter|Esc|"));
    CHECK_EQ(keys(K::Question, 1), std::string("|Enter|"));  // Esc is «no» as well, one word is enough
    CHECK_EQ(keys(K::Choice, 1), std::string("|Enter|"));
    CHECK_EQ(keys(K::Message, 0), std::string("Enter|"));
    CHECK_EQ(keys(K::Wait, 0), std::string());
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

// 3.0.29-beta.70 (R-QHN995, a bad_alloc as the box was drawn): a login the server has not answered in fifteen
// seconds asks for «Failed to Connect to Server.» each turn while a box is up - nine thousand lines in a minute and a
// half. The box takes each line once, and has an end whatever the lines are
TEST(ask_card_a_line_the_box_has_is_not_added_again) {
    const std::string lost = "Failed to Connect to Server.";
    std::string now = askcard::boxWords("", "Server Closed.", false, false);
    for (int i = 0; i < 9000; ++i) now = askcard::boxWords(now, lost, true, true);
    CHECK_EQ(now, "Server Closed.\n" + lost);
    CHECK(askcard::boxHas(now, lost) && askcard::boxHas(now, "Server Closed.") && askcard::boxHas(now, now));
    CHECK(askcard::boxHas("One.\nTwo.\nThree.", "Two."));
    // A part of a line is no line
    CHECK_EQ(askcard::boxWords("Server Closed.", "Closed.", true, true), std::string("Server Closed.\nClosed."));
    CHECK_EQ(askcard::boxWords("Server Closed.", "Server", true, true), std::string("Server Closed.\nServer"));
    CHECK(askcard::boxHas("No way.\nNo", "No"));  // the first place is a part, the next one the line
    CHECK(!askcard::boxHas("", lost) && !askcard::boxHas(lost, ""));
    std::string many = "Wait.";
    for (int i = 0; i < 2000; ++i) many = askcard::boxWords(many, "Try " + std::to_string(i), true, true);
    CHECK(many.size() <= askcard::kMostBoxWords && many.size() > askcard::kMostBoxWords / 2);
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
