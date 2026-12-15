// 3.0.26-beta.4 (the chat's way B, stage 3 - docs/superpowers/specs/2026-12-13-chat-b-design.md): the kind of each
// line the game pushes, from the chat packet whose words it carries (core/chat_match); the events' lines
#include <string>

#include "core/chat_match.hpp"
#include "core/chat_panel.hpp"
#include "test.hpp"

using namespace uagfx;
using chatpanel::Source;

namespace {

std::string words(const chatpanel::Line& l) {
    std::string s;
    for (const chatpanel::Span& sp : l.spans) s += sp.text;
    return s;
}

chatpanel::Line systemLine(const std::string& text, uint64_t ms) {
    chatpanel::Line l;
    l.kind = chatpanel::Kind::System;
    l.event = true;
    l.ms = ms;
    l.spans.push_back(chatpanel::Span{text, chatpanel::kText, false, false});
    return l;
}

}  // namespace

TEST(chat_match_party_line) {
    chatmatch::Matcher m;
    m.heard(Source::Party, "Ann : hi all", "", 1000);
    bool known = false;
    std::string who;
    CHECK(m.match("Ann : hi all", 1000, known, who) == Source::Party);
    CHECK(known);
    // taken once: the same words again are no packet's
    CHECK(m.match("Ann : hi all", 1000, known, who) == Source::Other);
    CHECK(!known);
}

TEST(chat_match_split_whisper_both_rows) {
    chatmatch::Matcher m;
    const std::string said = "one two three four five six seven eight nine ten eleven twelve thirteen fourteen 15";
    m.heard(Source::Whisper, said, "Bob", 1000);
    const std::string head = "( From Bob ) : ";
    const std::string first = head + said.substr(0, 60), second = said.substr(60);
    bool known = false;
    std::string who;
    CHECK(m.match(first, 1000, known, who) == Source::Whisper);
    CHECK(known);
    CHECK_EQ(who, std::string("Bob"));
    who.clear();
    CHECK(m.match(second, 1000, known, who) == Source::Whisper);  // the second row: no head, still Bob's
    CHECK(known);
    CHECK_EQ(who, std::string("Bob"));
    CHECK(m.match("You got Apple (1).", 1000, known, who) == Source::Other);
    CHECK(!known);
}

TEST(chat_match_whisper_result_next_line) {
    chatmatch::Matcher m;
    m.whisperResult(1000);
    bool known = false;
    std::string who;
    CHECK(m.match("( To Ann ) : hello", 1000, known, who) == Source::WhisperResult);
    CHECK(known);
    CHECK_EQ(who, std::string("Ann"));
    CHECK(m.match("Something else", 1000, known, who) == Source::Other);  // the next line only
    CHECK(!known);
    // a long own whisper the game cut: its second row right after is the same answer's
    const std::string longer = "( To Ann ) : " + std::string(85, 'w');
    m.whisperResult(2000);
    CHECK(m.match(longer, 2000, known, who) == Source::WhisperResult);
    who.clear();
    CHECK(m.match("www tail", 2000, known, who) == Source::WhisperResult);
    CHECK_EQ(who, std::string("Ann"));
    // a packet heard between: no row of the answer any more
    m.whisperResult(3000);
    CHECK(m.match(longer, 3000, known, who) == Source::WhisperResult);
    m.heard(Source::Public, "Cid : yo", "", 3000);
    CHECK(m.match("www tail", 3000, known, who) == Source::Other);
}

TEST(chat_match_none_is_system) {
    chatmatch::Matcher m;
    bool known = true;
    std::string who;
    CHECK(m.match("Welcome!", 1000, known, who) == Source::Other);
    CHECK(!known);
    CHECK(!m.live(1000));
    m.saw(1000);  // the packet tap works
    CHECK(m.live(1000));
    CHECK(m.live(1000 + 9 * 60 * 1000));
    CHECK(!m.live(1000 + 11 * 60 * 1000));
}

TEST(chat_match_old_packets_expire) {
    chatmatch::Matcher m;
    m.heard(Source::Guild, "Ann : later", "", 1000);
    bool known = true;
    std::string who;
    CHECK(m.match("Ann : later", 5000, known, who) == Source::Other);
    CHECK(!known);
    // an announcement the game cut: its pieces in turn, «blue» already off its words
    m.heard(Source::Announce, "The castle siege begins in ten minutes, gather at the gates of Prontera now!", "",
            6000);
    CHECK(m.match("The castle siege begins in ten minutes, ", 6000, known, who) == Source::Announce);
    CHECK(m.match("gather at the gates of Prontera now!", 6000, known, who) == Source::Announce);
    CHECK(m.match("gather at the gates of Prontera now!", 6000, known, who) == Source::Other);
}

TEST(chat_pickup_echo) {
    CHECK(chatmatch::pickupEcho("You got Tongue (1).", "Tongue"));
    CHECK(chatmatch::pickupEcho("You got Red Potion (12).", "Red Potion"));
    CHECK(!chatmatch::pickupEcho("You got Apple (1).", "Tongue"));
    CHECK(!chatmatch::pickupEcho("Tongue (1).", "Tongue"));
    CHECK(!chatmatch::pickupEcho("You got Tongue", ""));
}

// 3.0.27-beta.1 (the owner 15.12: «всякие системные сообщения объединять в одну строку плохая идея, не красиво»): the
// game's short lines one after another stay lines of their own - no «a · b»; the same line again is «×N», as before
TEST(chat_the_games_short_lines_stay_apart_the_same_one_counts) {
    chatpanel::Line a = systemLine("Blessing", 1000);
    CHECK(!chatmatch::sameAgain(a, systemLine("Increase AGI", 1800)));
    CHECK_EQ(words(a), std::string("Blessing"));
    CHECK(a.repeat == 1 && a.ms == 1000);
    CHECK(chatmatch::sameAgain(a, systemLine("Blessing", 2000)));
    CHECK(a.repeat == 2 && a.ms == 2000);
    CHECK(!chatmatch::sameAgain(a, systemLine("Blessing", 2000 + 60000)));  // a minute on: a line of its own
    chatpanel::Line said = systemLine("Blessing", 2100);
    said.kind = chatpanel::Kind::Public;  // another kind: its own
    CHECK(!chatmatch::sameAgain(a, said));
    chatpanel::Line hit = systemLine("Poring hit", 3000);
    hit.kind = chatpanel::Kind::Battle;
    const chatpanel::Line hitAgain = hit;
    CHECK(!chatmatch::sameAgain(hit, hitAgain));  // the battle's lines never count up
}

TEST(chat_screenshot_file_name) {
    std::string file;
    CHECK(chatmatch::screenshotLine("C:\\Games\\uaRO\\ScreenShot\\screen0042.jpg", file));
    CHECK_EQ(file, std::string("screen0042.jpg"));
    CHECK(chatmatch::screenshotLine("Saved: ScreenShot/shot 7.BMP", file));
    CHECK_EQ(file, std::string("shot 7.BMP"));
    CHECK(!chatmatch::screenshotLine("no picture here", file));
    CHECK(!chatmatch::screenshotLine("hello.jpg", file));  // no folder: not a path
}

TEST(chat_empty_exp) {
    CHECK(chatmatch::emptyExp("Experience Gained Base:0 (0.00%) Job:0 (0.00%)"));
    CHECK(!chatmatch::emptyExp("Experience Gained Base:12 (0.10%) Job:0 (0.00%)"));
    CHECK(!chatmatch::emptyExp("Experience Gained Base:0 (0.00%) Job:7 (0.03%)"));
    CHECK(!chatmatch::emptyExp("hello"));
}
