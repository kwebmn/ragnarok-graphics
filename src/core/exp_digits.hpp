#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/config_choices.hpp"
#include "core/exp_gain.hpp"
#include "core/sprite_file.hpp"

namespace uagfx::expdigits {

// 3.0.29-beta.62 (the owner 31.12 «когда показывается опыт от мома, надо в какойто стилизации как например урон
// проходит или как хил, а не просто желтые цифры, чтобы красиво было»): [interface] exp_gain_look - a kill's
// experience in the game's own damage digits (이팩트\숫자.spr, magnified as core/sharp_frames does it): gold the
// character's, blue the job's, with signs of ours in their manner - +, EXP, JOB. `heal`: they fall large into their
// place, stand and rise as a heal's do; `damage`: they fly off in the game's own arc, the character's to the right,
// the job's to the left. 3.0.29-beta.74 (the owner 2.01.2027, of the page's three: «2. В»): `bar` - they fall into
// their place as a heal's, then fly down to the end of the experience's bar at the screen's foot, smaller as they go;
// the bar flashes where they came in and grows by them.

// The digits 0-9, then the signs
enum Glyph : int { kPlus = 10, kExp = 11, kJob = 12, kGlyphs = 13 };
// A sign dot for dot (straight ARGB): white shaded downwards, a black rim - as the digits of the file are
spritefile::Image sign(int glyph);
constexpr int kDigitDots = 13;  // a digit's height in the file, its rim with it (the lower ones stand in its middle)

spritefile::Image enlarged(const spritefile::Image& dots);  // 8 times, xBR; empty: nothing to enlarge
// 3.0.29-beta.76 (the owner 2.01.2027: «побольше ... и както поярче»): a glyph as it is shown, 8 pixels to a dot of the
// file's: its face light above and deep below - gold, the job's blue - and a thick dark rim of that colour round it,
// kRimDots of the file's dots beyond the glyph on every side. Straight ARGB; empty: nothing to draw
constexpr float kRimDots = 1.5f;
spritefile::Image bright(const spritefile::Image& dots, bool job);
// The laws' pixels are those of a picture 617 of them high: the numbers grow with the picture, as the game's own
// damage does (on a whole 4K screen they stood half as large to it as in a window). The target's pixels in one of them;
// `percent` [interface] exp_gain_size
float unitOf(int targetHeight, int percent);

// Where a number is `ms` after it came: its middle from the head of the monster that died, the game's pixels (down
// positive), its digits' height; opacity 0 - not there (yet)
struct Moment {
    float x = 0, y = 0, high = 0, opacity = 0;
    float across = 0, down = 0;  // `bar`: how much of the way to the bar's end is behind it - 0 none, 1 there
};
Moment at(ExpGainLook look, bool job, bool alone, float ms);  // `alone`: the other one gave nothing
float restHigh(bool job, bool alone);  // its digits' height where it stands
// 3.0.29-beta.63: not at once - the number of the blow that killed starts from the same place (live 1.01.2027: one lay
// in the other)
constexpr uint64_t kWaitMs = 300;
constexpr uint64_t kLifeMs = kWaitMs + 1950;  // all of them gone by then

// 3.0.29-beta.74: what the bars do not show yet of the experience given - its numbers still on their way - and the
// flash where the last one came in: 1 at once, 0 none
struct Bars {
    double base = 0, job = 0;
    float baseLit = 0, jobLit = 0;
};
uint64_t landsMs(bool job, bool alone);  // a number comes into its bar so long after it came
Bars bars(const expgain::Tracker& t, uint64_t ms);

// The glyphs of «+1234 EXP»: each one's box in whole pixels, its rim (kRimDots) with it, the number's middle at (x, y),
// its digits `high`; five figures and more by threes. `dots`: the glyphs' sizes in the file
struct Placed {
    int glyph = 0;
    int x = 0, y = 0, w = 0, h = 0;
};
using Dots = std::array<std::array<int, 2>, kGlyphs>;
std::vector<Placed> row(long long value, bool job, float x, float y, float high, const Dots& dots);
std::array<int, 2> sizeOf(int glyph, float high, const Dots& dots);  // a glyph's box in such a row

// 3.0.29-beta.76: one number on the screen now, the target's pixels: its middle, its digits' height, and where and how
// large it stands at rest (what is behind it stays there as it leaves for its bar)
struct Number {
    long long value = 0;  // 0: none
    bool job = false;
    float x = 0, y = 0, high = 0, opacity = 0;
    float restX = 0, restY = 0, rest = 0, wide = 0;
    float since = -1;           // seconds in sight; below 0 not yet
    float across = 0, down = 0;  // as Moment's
};
// ... a kill's (base, job) `ms` after it came, over the place (x, y); `unit` unitOf's
std::array<Number, 2> numbers(ExpGainLook look, long long base, long long job, float ms, float x, float y, float unit,
                              const Dots& dots);
// 3.0.29-beta.78: how far from it one like it must start for both to be read, the target's pixels
expgain::Room roomOf(ExpGainLook look, long long base, long long job, float unit, const Dots& dots);

}  // namespace uagfx::expdigits
