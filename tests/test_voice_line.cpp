#include "core/voice_line.hpp"

#include <string>
#include <vector>
#include "test.hpp"

using namespace uagfx::voiceline;

// 3.0.26-beta.14: a phrase as the chat takes it - single spaces, no lone final full stop, nothing without two letters
TEST(voice_tidy_takes_a_phrase_as_the_chat_writes) {
    CHECK_EQ(tidy("  \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82   all.  "),
             std::string("\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 all"));  // «привет all»
    CHECK_EQ(tidy("who goes to Baphomet?"), std::string("who goes to Baphomet?"));
    CHECK_EQ(tidy("Hurray!"), std::string("Hurray!"));
    CHECK_EQ(tidy("Hello. World."), std::string("Hello. World"));  // only the final one
    CHECK_EQ(tidy("Wait..."), std::string("Wait..."));             // dots, not a full stop
    CHECK_EQ(tidy("one\ttwo\r\nthree"), std::string("one two three"));
    CHECK_EQ(tidy("ok"), std::string("ok"));
}

TEST(voice_tidy_drops_what_is_no_phrase) {
    CHECK_EQ(tidy(""), std::string());
    CHECK_EQ(tidy("   "), std::string());
    CHECK_EQ(tidy("."), std::string());
    CHECK_EQ(tidy("..."), std::string());
    CHECK_EQ(tidy("a"), std::string());  // one letter: a cough, a word cut
    CHECK_EQ(tidy("\xD0\xB8."), std::string());  // «и.»
}

// An empty line: the phrase goes in 2 s; one more phrase before that joins it and starts the wait anew
TEST(voice_put_into_an_empty_line_goes_by_itself) {
    Pending p;
    std::string out;
    CHECK(put(p, "", "hi all", 255, 1000, out));
    CHECK_EQ(out, std::string("hi all"));
    CHECK(p.armed);
    CHECK_EQ(p.text, out);
    CHECK_EQ(p.sendAt, uint64_t(1000 + kSendAfterMs));
    CHECK(put(p, out, "who goes", 255, 2500, out));
    CHECK_EQ(out, std::string("hi all who goes"));
    CHECK(p.armed);
    CHECK_EQ(p.sendAt, uint64_t(2500 + kSendAfterMs));
}

// The player's own words in the line: the phrase after them, and Enter sends (the next phrase too)
TEST(voice_put_after_the_players_words_waits_for_enter) {
    Pending p;
    std::string out;
    CHECK(put(p, "hi ", "all", 255, 1000, out));
    CHECK_EQ(out, std::string("hi all"));  // one space between, not two
    CHECK(!p.armed);
    CHECK_EQ(p.text, out);
    CHECK(put(p, out, "again", 255, 1500, out));
    CHECK_EQ(out, std::string("hi all again"));
    CHECK(!p.armed);
    CHECK(!due(p, out, 99999));
}

TEST(voice_put_refuses_an_empty_phrase_or_a_line_past_its_most) {
    Pending p;
    std::string out = "kept";
    CHECK(!put(p, "", "", 255, 1000, out));
    CHECK_EQ(out, std::string("kept"));
    const std::string line(250, 'x');
    CHECK(!put(p, line, "too long", 255, 1000, out));
    CHECK_EQ(out, std::string("kept"));
    CHECK(!p.armed);
    CHECK(p.text.empty());
    CHECK(put(p, std::string(), std::string(254, 'y'), 255, 1000, out));  // 254 letters fit
}

// Letters count, not bytes: «привіт» is 6 letters (12 bytes)
TEST(voice_put_counts_letters_not_bytes) {
    Pending p;
    std::string out;
    const std::string word = "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD1\x96\xD1\x82";  // «привіт»
    CHECK(put(p, "", word, 6, 1000, out));
    Pending q;
    CHECK(!put(q, "", word, 5, 1000, out));
}

// The line touched by hand: the voice's words are the player's now - nothing goes by itself
TEST(voice_watch_lets_go_of_a_line_touched_by_hand) {
    Pending p;
    std::string out;
    CHECK(put(p, "", "hi all", 255, 1000, out));
    watch(p, out);
    CHECK(p.armed);
    watch(p, out + "!");
    CHECK(!p.armed);
    CHECK(p.text.empty());
    CHECK(!due(p, out + "!", 99999));
    Pending q;
    CHECK(put(q, "", "sent", 255, 1000, out));
    watch(q, "");  // sent or cleared
    CHECK(!q.armed);
}

TEST(voice_due_when_its_time_comes_and_the_line_is_its_own) {
    Pending p;
    std::string out;
    CHECK(put(p, "", "hi all", 255, 1000, out));
    CHECK(!due(p, out, 1000 + kSendAfterMs - 1));
    CHECK(due(p, out, 1000 + kSendAfterMs));
    CHECK(!due(p, "other words", 1000 + kSendAfterMs));
    CHECK_EQ(secondsLeft(p, 1000), 2);
    CHECK_EQ(secondsLeft(p, 1001), 2);
    CHECK_EQ(secondsLeft(p, 2000), 1);
    CHECK_EQ(secondsLeft(p, 2999), 1);
    CHECK_EQ(secondsLeft(p, 3000), 0);
    CHECK_EQ(secondsLeft(Pending{}, 1000), 0);
}

// 3.0.26-beta.16 (Whisper): the player speaks again while a phrase waits - it waits on (the next words join it); the
// words that came to nothing (dropped) - it waits its 2 s anew; a wait held this long (20 s) goes after all
TEST(voice_hold_waits_while_the_player_speaks) {
    Pending p;
    std::string out;
    CHECK(put(p, "", "hello all", 255, 1000, out));
    CHECK_EQ(p.sendAt, uint64_t(3000));
    hold(p, 2500);
    CHECK(!due(p, out, 3000));
    CHECK(!due(p, out, 22000));
    CHECK(due(p, out, 22500));
    rearm(p, 4000);
    CHECK_EQ(p.sendAt, uint64_t(6000));
    Pending none;
    hold(none, 100);
    rearm(none, 100);
    CHECK(!none.armed);  // nothing waiting: nothing armed
    Pending mine;
    CHECK(put(mine, "my", "words", 255, 1000, out));  // after the player's own: Enter sends, no wait to hold
    hold(mine, 1500);
    CHECK(!mine.armed);
}

// 3.0.26-beta.18 (the owner's test 14.12 00:05:37: a phrase waited, the microphone off by its button - it never went;
// a «speech» before had held it 20 s and no «faded» could come any more): off by its button (or the recogniser gone) -
// a waiting phrase goes in 2 s, its hold dropped; off otherwise (a setting, the game behind) - Enter sends it
TEST(voice_mic_off_lets_a_held_phrase_go) {
    Pending p;
    std::string out;
    CHECK(put(p, "", "hello all", 255, 1000, out));
    hold(p, 1500);
    micOff(p, 2000, true);
    CHECK(p.armed);
    CHECK_EQ(p.sendAt, uint64_t(2000) + kSendAfterMs);
    CHECK(due(p, out, 4000));
    Pending q;
    CHECK(put(q, "", "hello all", 255, 1000, out));
    hold(q, 1500);
    micOff(q, 2000, false);
    CHECK(!q.armed);
    CHECK(!due(q, out, 30000));
    Pending none;
    micOff(none, 2000, true);
    CHECK(!none.armed);  // nothing waiting: nothing armed
}

// uaro-voice.exe's «fail» -> the problem the chat's bar names
TEST(voice_problems_from_the_helper) {
    CHECK(problemOf("model") == Problem::Model);
    CHECK(problemOf("mic") == Problem::Microphone);
    CHECK(problemOf("download") == Problem::Other);
    CHECK(problemOf("other") == Problem::Other);
    CHECK(problemOf("") == Problem::Other);
}

// [interface] chat_voice_language: the Whisper's codes; 3.0.26-beta.14/.15's Windows tags read as their language
TEST(voice_language_setting_words) {
    CHECK_EQ(languageCode(""), std::string("auto"));
    CHECK_EQ(languageCode("auto"), std::string("auto"));
    CHECK_EQ(languageCode("uk"), std::string("uk"));
    CHECK_EQ(languageCode("ru-RU"), std::string("ru"));
    CHECK_EQ(languageCode("en-US"), std::string("en"));
    CHECK_EQ(languageCode("uk-UA"), std::string("uk"));
    CHECK_EQ(languageCode("de-DE"), std::string("auto"));  // none of the three: each phrase's own
}
