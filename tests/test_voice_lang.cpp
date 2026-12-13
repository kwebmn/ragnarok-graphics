#include "core/voice_lang.hpp"

#include <string>
#include "test.hpp"

using namespace uagfx::voicelang;

// 3.0.26-beta.17: «auto» leans to the game's own language (its interface's, uk or ru) - a phrase goes to the other of
// the two only when Whisper finds it three times likelier. Measured 13.12 on LibriVox's readings: short Ukrainian
// phrases came out Russian at uk 0.30 / ru 0.63 and 0.11 / 0.76; the Russian ones were 7 times likelier or more
TEST(voice_lang_leans_to_the_game_s_language) {
    CHECK_EQ(pick(0.30f, 0.63f, 0.00f, "uk"), std::string("uk"));
    CHECK_EQ(pick(0.11f, 0.76f, 0.00f, "uk"), std::string("ru"));  // 6.9 times likelier: Russian after all
    CHECK_EQ(pick(0.08f, 0.56f, 0.03f, "uk"), std::string("ru"));  // the least sure Russian one measured: 7 times
    CHECK_EQ(pick(0.40f, 0.50f, 0.00f, "ru"), std::string("ru"));
    CHECK_EQ(pick(0.50f, 0.14f, 0.00f, "ru"), std::string("uk"));  // over 3 times likelier
    CHECK_EQ(pick(0.77f, 0.03f, 0.00f, "uk"), std::string("uk"));
}

// No lean with no such language (the interface in English): the likeliest; English is never leaned off
TEST(voice_lang_takes_the_likeliest_without_a_lean) {
    CHECK_EQ(pick(0.30f, 0.63f, 0.00f, ""), std::string("ru"));
    CHECK_EQ(pick(0.30f, 0.63f, 0.00f, "en"), std::string("ru"));
    CHECK_EQ(pick(0.25f, 0.10f, 0.60f, "uk"), std::string("en"));
    CHECK_EQ(pick(0.10f, 0.25f, 0.60f, "ru"), std::string("en"));
    CHECK_EQ(pick(0.00f, 0.00f, 0.00f, "uk"), std::string("uk"));  // nothing found: the lean's own
    CHECK_EQ(pick(0.00f, 0.00f, 0.00f, ""), std::string("uk"));
}

// The lean travels in the language's word itself («auto:uk»): the helper's --language and the game's «language» order
// carry it with no new order; a chosen language takes none
TEST(voice_lang_carries_the_lean_in_the_language_word) {
    CHECK_EQ(withLean("auto", "uk"), std::string("auto:uk"));
    CHECK_EQ(withLean("auto", "ru"), std::string("auto:ru"));
    CHECK_EQ(withLean("auto", "en"), std::string("auto"));
    CHECK_EQ(withLean("auto", ""), std::string("auto"));
    CHECK_EQ(withLean("uk", "ru"), std::string("uk"));
    CHECK_EQ(withLean("en", "uk"), std::string("en"));
    std::string language, lean;
    split("auto:uk", language, lean);
    CHECK_EQ(language, std::string("auto"));
    CHECK_EQ(lean, std::string("uk"));
    split("auto:ru", language, lean);
    CHECK_EQ(lean, std::string("ru"));
    split("ru", language, lean);
    CHECK_EQ(language, std::string("ru"));
    CHECK_EQ(lean, std::string(""));
    split("auto:de", language, lean);  // no such lean: none
    CHECK_EQ(language, std::string("auto"));
    CHECK_EQ(lean, std::string(""));
    split("auto", language, lean);
    CHECK_EQ(language, std::string("auto"));
    CHECK_EQ(lean, std::string(""));
}
