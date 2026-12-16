#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::headbars {

// 3.0.27-beta.12 (RO Classic+ idea 8, «Полоски над головами»; the owner 16.12 «идеи хорошие, можно сделать все»): HP
// bars over the heads instead of the game's under the feet - yours (HP, SP under it; the game's own numbers) and the
// party's (HP, from 0x0106 the server sends anyway); the numbers on them, a tick each 10 %, none at full HP. Each its
// own switch, off by default. The places in the game's pixels; win/head_bars draws them on uaUI's world layer.
struct Switches {
    bool self = false;      // [interface] head_bar_self - yours
    bool party = false;     // [interface] head_bars_party - the party's
    bool numbers = false;   // [interface] head_bar_numbers - «3412 / 5120» over the bar
    bool ticks = false;     // [interface] head_bar_ticks - a tick each 10 %
    bool hideFull = false;  // [interface] head_bar_hide_full - none at full HP (yours: and full SP)
    bool any() const { return self || party; }
};

struct Vitals {
    int hp = -1, hpMost = 0;  // -1: not known
    int sp = -1, spMost = 0;  // the character's own only
};

// Its bar shown now: its kind on, its HP known, and not full when hideFull
bool shown(const Vitals& v, bool self, const Switches& on);

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
};
struct Bars {
    Box frame;                 // the dark frame round them
    Box hp, hpFill;            // HP's place and its share
    Box sp, spFill;            // SP's - yours alone (w 0: none)
    std::vector<float> ticks;  // each tenth's x, across HP and SP
    std::string words;         // the numbers, "" none
    Box wordsBox;              // over the frame
    uint32_t hpRgb = 0;
};
// The bars over a head `tall` pixels over its feet (feetX, feetY), the game's pixels on a screen of `screenHeight`
// lines; `scale` [interface] far_bars' (1 the game's own size)
Bars place(const Vitals& v, bool self, float feetX, float feetY, float tall, int screenHeight, float scale,
           const Switches& on);
std::string numbers(int hp, int most);  // «3412 / 5120»

// The game's own bar's colours: HP green, red at a quarter or less; SP blue
constexpr uint32_t kGreen = 0x38C048, kRed = 0xE03C3C, kBlue = 0x3C78E0;
uint32_t hpColour(int hp, int most);

}  // namespace uagfx::headbars
