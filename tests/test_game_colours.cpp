// 3.0.27-beta.85 (F205: seen live 26.12 - what the other says in a whisper's window dark grey on our dark card, one's
// own words dark green): the colours the game writes its words in, meant for its own white windows, on the grounds of
// ours (core/game_colours)
#include <cmath>
#include <string>

#include "core/ai/picture_metrics.hpp"
#include "core/chat_panel.hpp"
#include "core/game_colours.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

constexpr uint32_t kCard = 0x10141C, kText = 0xEEF2F8;    // a window of ours and its words, dark
constexpr uint32_t kPaper = 0xF6F8FC, kInk = 0x181C26;    // and in the light look

// How far apart two colours' hues are, in degrees (OKLab's)
double hueApart(uint32_t a, uint32_t b) {
    float x[3], y[3];
    ai::oklabOf(a, x), ai::oklabOf(b, y);
    const double d = std::fabs(std::atan2(x[2], x[1]) - std::atan2(y[2], y[1])) * 57.29578;
    return d > 180 ? 360 - d : d;
}

}  // namespace

// Black and what is nearly black is the game's plain word - ours then, in the window's own colour: the whisper's
// #222222 (uaRO.exe 0x57F9C0) was all but the card's ground
TEST(game_colours_black_is_the_windows_own_word) {
    for (const uint32_t black : {0x000000u, 0x222222u, 0x2F2F2Fu, 0x00002Fu}) {
        CHECK_EQ(gamecolour::onGround(black, kCard, kText), kText);
        CHECK_EQ(gamecolour::onGround(black, kPaper, kInk), kInk);
    }
}

// A colour that is read on the ground stays the game's own
TEST(game_colours_one_that_reads_is_left) {
    for (const uint32_t c : {0xFF0000u, 0x0099FFu, 0xFFCC00u, 0xFFFFFFu, 0x00FF00u})
        CHECK_EQ(gamecolour::onGround(c, kCard, kText), c);
    // on white they were made for it - the whispers' green, the scripts' blues
    for (const uint32_t c : {0x007800u, 0x800000u, 0x3355FFu, 0x0000FFu, 0x006400u})
        CHECK_EQ(gamecolour::onGround(c, kPaper, kInk), c);
}

// A dark one is the same colour, lighter, till it is read with ease: the whispers' and the rooms' own (#007800 one's
// words, #008080 who came, #800000 who left), the NPCs' (the server's scripts: 3355FF 5721 times, 0000FF 2119, ...)
TEST(game_colours_a_dark_one_is_lit_and_keeps_its_hue) {
    for (const uint32_t c : {0x007800u, 0x008080u, 0x800000u, 0x3355FFu, 0x3131FFu, 0x4D4DFFu, 0x0000FFu, 0x0000CDu,
                             0x000099u, 0x006400u, 0x660000u, 0x993300u, 0x8B4513u, 0x483D8Bu, 0x871F78u, 0x0065DFu}) {
        const uint32_t lit = gamecolour::onGround(c, kCard, kText);
        const double reads = chatpanel::contrastOn(lit, kCard);
        CHECK(reads >= 5.4 && reads <= 6.0);
        CHECK(hueApart(c, lit) < 16);  // a blue stays blue: mixed with white it went violet
    }
    CHECK_EQ(gamecolour::onGround(0x333333, kCard, kText) & 0xFF, gamecolour::onGround(0x333333, kCard, kText) >> 16);
}

// On a light ground the pale ones are darkened the same way
TEST(game_colours_a_pale_one_is_darkened_on_a_light_ground) {
    for (const uint32_t c : {0x0099FFu, 0xFFCC00u, 0x00FF00u, 0xFF9900u}) {
        const double reads = chatpanel::contrastOn(gamecolour::onGround(c, kPaper, kInk), kPaper);
        CHECK(reads >= 5.4 && reads <= 6.0);
    }
}

// A ground of the player's own choice (their colours of the interface) between the two: the way that gets further, and
// an end to it
TEST(game_colours_any_ground) {
    for (const uint32_t ground : {0x808080u, 0x5A6072u, 0xB0A080u, 0x777777u})
        for (const uint32_t c : {0x007800u, 0x3355FFu, 0xFF0000u, 0x888888u}) {
            const uint32_t lit = gamecolour::onGround(c, ground, 0x123456);
            CHECK(chatpanel::contrastOn(lit, ground) >= 3.9);
        }
}
