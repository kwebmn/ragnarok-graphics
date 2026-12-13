#include "core/voice_text.hpp"

#include <string>
#include "test.hpp"

using namespace uagfx::voicetext;

// 3.0.26-beta.16 (the owner 13.12: «А» - Whisper): its words as they are, spaces single
TEST(voice_text_keeps_real_words) {
    const std::string who =  // «Кто идет на Бафомета?»
        "\xD0\x9A\xD1\x82\xD0\xBE \xD0\xB8\xD0\xB4\xD0\xB5\xD1\x82 \xD0\xBD\xD0\xB0 \xD0\x91\xD0\xB0\xD1\x84\xD0\xBE"
        "\xD0\xBC\xD0\xB5\xD1\x82\xD0\xB0?";
    CHECK_EQ(clean(" " + who), who);
    CHECK_EQ(clean("Hello   all"), std::string("Hello all"));
}

// Whisper's made-up lines on silence or music (its subtitles' credits): none of them goes to the chat
TEST(voice_text_drops_whispers_made_up_lines) {
    // «Продолжение следует...»
    CHECK_EQ(clean(" \xD0\x9F\xD1\x80\xD0\xBE\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5 "
                   "\xD1\x81\xD0\xBB\xD0\xB5\xD0\xB4\xD1\x83\xD0\xB5\xD1\x82..."),
             std::string());
    // «Субтитры сделал DimaTorzok»
    CHECK_EQ(clean("\xD0\xA1\xD1\x83\xD0\xB1\xD1\x82\xD0\xB8\xD1\x82\xD1\x80\xD1\x8B \xD1\x81\xD0\xB4\xD0\xB5\xD0\xBB"
                   "\xD0\xB0\xD0\xBB DimaTorzok"),
             std::string());
    // «Дякую за перегляд!»
    CHECK_EQ(clean("\xD0\x94\xD1\x8F\xD0\xBA\xD1\x83\xD1\x8E \xD0\xB7\xD0\xB0 \xD0\xBF\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB3"
                   "\xD0\xBB\xD1\x8F\xD0\xB4!"),
             std::string());
    // «СПАСИБО ЗА ПРОСМОТР»: any case
    CHECK_EQ(clean("\xD0\xA1\xD0\x9F\xD0\x90\xD0\xA1\xD0\x98\xD0\x91\xD0\x9E \xD0\x97\xD0\x90 \xD0\x9F\xD0\xA0\xD0\x9E"
                   "\xD0\xA1\xD0\x9C\xD0\x9E\xD0\xA2\xD0\xA0"),
             std::string());
    CHECK_EQ(clean("Thanks for watching!"), std::string());
    CHECK_EQ(clean("Subtitles by the Amara.org community"), std::string());
}

// Sounds in brackets or between stars are not words: gone, the rest kept
TEST(voice_text_drops_sounds_in_brackets) {
    CHECK_EQ(clean("[\xD0\xBC\xD1\x83\xD0\xB7\xD1\x8B\xD0\xBA\xD0\xB0]"), std::string());  // «[музыка]»
    CHECK_EQ(clean("(\xD1\x81\xD0\xBC\xD0\xB5\xD1\x85) ok go"), std::string("ok go"));       // «(смех) ok go»
    CHECK_EQ(clean("*cough* heal me"), std::string("heal me"));
    CHECK_EQ(clean("\xE2\x99\xAA la la \xE2\x99\xAA"), std::string());  // «♪ la la ♪»
    CHECK_EQ(clean("go [MUSIC] now"), std::string("go now"));
}

// A phrase that only says the same word over and over (Whisper's loop) is dropped
TEST(voice_text_drops_a_loop) {
    CHECK_EQ(clean("go go go go go go go go go go go go"), std::string());
    CHECK_EQ(clean("go go go"), std::string("go go go"));  // a short cheer stays
}
