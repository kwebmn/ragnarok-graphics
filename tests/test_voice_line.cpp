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

// What went wrong, from the code a step failed with or the status a recognition ended with
TEST(voice_problems_from_codes_and_statuses) {
    CHECK(problemOfCode(0) == Problem::None);
    CHECK(problemOfCode(0x80045509u) == Problem::Privacy);     // the speech privacy policy not accepted
    CHECK(problemOfCode(0x80070005u) == Problem::Microphone);  // E_ACCESSDENIED: desktop programs kept from it
    CHECK(problemOfCode(0x8004503Au) == Problem::Microphone);  // no audio device
    CHECK(problemOfCode(0x80040154u) == Problem::NoSpeech);    // the class not registered
    CHECK(problemOfCode(0x80004005u) == Problem::Other);
    CHECK(problemOfStatus(0) == Problem::None);
    CHECK(problemOfStatus(1) == Problem::Language);
    CHECK(problemOfStatus(2) == Problem::Language);
    CHECK(problemOfStatus(3) == Problem::Other);
    CHECK(problemOfStatus(4) == Problem::None);  // a phrase too quiet or noisy: listen on
    CHECK(problemOfStatus(5) == Problem::None);
    CHECK(problemOfStatus(6) == Problem::Other);
    CHECK(problemOfStatus(7) == Problem::None);  // silence
    CHECK(problemOfStatus(8) == Problem::None);
    CHECK(problemOfStatus(9) == Problem::Network);
    CHECK(problemOfStatus(10) == Problem::Microphone);
    CHECK(problemOfStatus(42) == Problem::Other);
}

TEST(voice_language_asked_among_those_windows_takes_down) {
    const std::vector<std::string> offered = {"en-US", "ru-RU"};
    bool missing = true;
    CHECK_EQ(chooseLanguage("", offered, missing), std::string());  // Windows' own
    CHECK(!missing);
    CHECK_EQ(chooseLanguage("ru-RU", offered, missing), std::string("ru-RU"));
    CHECK(!missing);
    CHECK_EQ(chooseLanguage("ru-ru", offered, missing), std::string("ru-RU"));  // as Windows spells it
    CHECK_EQ(chooseLanguage("ru", offered, missing), std::string("ru-RU"));
    CHECK_EQ(chooseLanguage("en-GB", offered, missing), std::string("en-US"));  // the same language
    CHECK(!missing);
    CHECK_EQ(chooseLanguage("uk-UA", offered, missing), std::string());
    CHECK(missing);
    CHECK_EQ(chooseLanguage("uk-UA", {}, missing), std::string());
    CHECK(missing);
}

// The owner's PC 13.12 (.14): «voice: Windows takes speech down in no language; its own speech language - ()», then
// 0x80070490 making the recogniser - the bar said only a code; no speech language at all is its own problem
TEST(voice_no_speech_language_at_all) {
    CHECK(noSpeechLanguage({}, ""));
    CHECK(!noSpeechLanguage({"en-US"}, ""));
    CHECK(!noSpeechLanguage({}, "en-US"));
    CHECK(Problem::NoLanguage != Problem::Other);
}
