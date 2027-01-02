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
constexpr uint32_t kGold = 0xFFCE46, kBlue = 0x78CDFF;  // the texel times it, as the game colours its digits

// A glyph as large as it is shown: 8 times the file's (`big`), `tint` in, shrunk to w x h; premultiplied
spritefile::Image coloured(const spritefile::Image& big, uint32_t tint, int w, int h);
spritefile::Image enlarged(const spritefile::Image& dots);  // 8 times, xBR; empty: nothing to enlarge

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

// The glyphs of «+1234 EXP»: each one's box in whole pixels, the number's middle at (x, y), its digits `high`; five
// figures and more by threes. `dots`: the glyphs' sizes in the file
struct Placed {
    int glyph = 0;
    int x = 0, y = 0, w = 0, h = 0;
};
using Dots = std::array<std::array<int, 2>, kGlyphs>;
std::vector<Placed> row(long long value, bool job, float x, float y, float high, const Dots& dots);

}  // namespace uagfx::expdigits
