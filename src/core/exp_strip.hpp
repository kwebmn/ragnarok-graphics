#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/char_block.hpp"
#include "core/config_choices.hpp"

namespace uagfx::expstrip {

// 3.0.11-beta.236 (the concept «Блок персонажа»: «внизу экрана показывать опыт бейз/джоб полосками» - «включить»): the
// base's and the job's experience along the screen's bottom edge. 3.0.29-beta.78 (the owner 2.01.2027: «полоска внизу с
// опытом такая маленькая что вообще не понятно что там, не информативно»): in three looks - [interface]
// exp_bars_look: one row, the base's bar and the job's side by side, or two rows, each bar with words in it - its
// level, its per cent, the experience now and the level's, what is left to the next level and how long that takes, a
// kill's for a moment; or the two thin lines it was. A place is in the target's pixels.

constexpr int kLeastSize = 70, kMostSize = 160;  // [interface] exp_bars_size, per cent
constexpr float kWord = 13, kBig = 15;           // the words' sizes, the per cent's (times the strip's scale)

// The strip's scale: the interface's own on that picture (`part`: uistyle::partScale), in the looks with words larger
// where the picture has more points in its height (`points`: its pixels over the game's k) - the interface's 13 are
// 1.1 % of the height of a whole screen of 3840 x 2160 at Windows' 175 % and 2.1 % in a window half as high
float scaleOf(ExpBarsLook look, float part, float points, int percent);

struct Bar {
    bool job = false;
    bool last = false;                 // its last level: whole and dim (the thin look alone shows it)
    float x = 0, y = 0, w = 0, h = 0;  // from the strip's top left
    float fill = 0;                    // its lit share
};
struct Strip {
    bool words = false;
    float scale = 1;
    int height = 0;
    std::vector<Bar> bars;
};
// What stands at the foot of a picture `targetWidth` wide. A level that is the last one has no bar in the looks with
// words: the other's is as wide as the screen
Strip stripOf(ExpBarsLook look, const charblock::Data& d, int targetWidth, float scale);

struct Spot {
    float x = 0, y = 0;
};
// 3.0.29-beta.74: where a kill's number flies to (core/exp_digits) - the end of the lit share of its bar (the other's,
// when it has none), never so near the screen's edge that the number goes out of it
Spot endOf(const Strip& s, bool job, int targetWidth, int targetHeight);

// 3.0.26-beta.35 (the MCP check 15.12): the bar pointed at (its tip) - the strip and a little over it, and no window
// there (`covered`: the chat's, the stack's: the tip is drawn over them all). -1 none
int pointed(const Strip& s, float x, float y, int targetHeight, bool covered);

// A bar's words, each with its left edge from the bar's own; "" no room for it, or nothing to say. The level and its
// per cent stand first, a kill's experience after them; what is left at the right end, with its time while that fits;
// the numbers in the middle, when all of those leave them room
struct Word {
    std::string text;
    float x = 0;
};
struct Words {
    Word level, pct, gain, numbers, left;
};
using Measure = std::function<float(const std::string& utf8, float px, bool bold)>;
Words wordsIn(float room, const charblock::ExpWords& e, float scale, const Measure& width);

}  // namespace uagfx::expstrip
