#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/sharp_frames.hpp"

namespace uagfx::numberstyle {

// 3.0.25-beta.25 (RO Classic+ 8 - the owner 10.12 «1, 3,4,5,6,7,8,9»; my offer: «Стили цифр урона ... пару стилей, по
// умолчанию выключенных»; 3.0.16-beta.3 «новые цифры урону убери, фигня» - never words of ours): [display]
// number_style - the game's own damage digits (이팩트\숫자.spr: white, a black rim, the game colours each draw) with a
// thick dark edge round them (bold), and that edge with gold, red and green by whose number it is (gold), a critical
// hit's digits larger. The game still places, sizes, colours and fades every one; the copies are sharp_frames' own.

// A number's frame by its size: the digits (6..10 x 11..13), the critical hit's star of msg.spr and bluemsg.spr
// (70 x 60), the rest (Miss 49x16, Guard 67x16, Critical!! 112x18, the bubble 27x24, Lucky 38x8)
enum class Frame : uint8_t { Digit, Star, Other };
Frame frameOf(int w, int h);

// Whose number by the colour the game draws it with (ARGB, its alpha not asked): white - the character's hit, red -
// a hit it took, green - a heal; the rest (SP's blue, a combo's yellow) its own
enum class Kind : uint8_t { Dealt, Taken, Heal, Other };
Kind kindOf(uint32_t diffuse);

// The gold look's colours (RGB) at a digit's top and bottom; false: the game's colour kept (Kind::Other)
struct Pair {
    uint32_t top = 0, bottom = 0;
};
bool goldOf(Kind k, bool crit, Pair& out);

// The edge: a copy's texels (w x h ARGB) padded by `pad` each side, a dark rim `width` texels wide laid under the glyph
// round it (soft by the distance: two chamfer passes) - (w + 2 pad) x (h + 2 pad)
std::vector<uint32_t> edged(const uint32_t* argb, int w, int h, int pad, float width);

constexpr float kEdge = 0.7f;  // the edge's width in the frame's pixels (the game's own black rim is one)
// A digit's copy with that edge: sharpframes::makeCopy's level 0 edged, then halved down to the frame's size and its
// room; `pad`: its level 0's texels each side (the quad grows by as much) - a multiple of half the copy's scale, so
// every level halves evenly (win/sharp_frames sends level i as the size's i-th half)
sharpframes::Copy edgedCopy(const uint32_t* argb, int w, int h, int& pad);

// A draw's vertices (TL: x, y floats at byte 0, the diffuse at byte 16, stage 0's u, v at 24)
struct Box {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
Box boxOf(const uint8_t* vertices, uint32_t count, uint32_t stride);
// grown about its box's centre, the texture's coordinates kept (the copy's room is in the copy)
void grow(uint8_t* vertices, uint32_t count, uint32_t stride, float fx, float fy);
// above the box's middle `top`, below it `bottom` - the game's alpha kept (its fade)
void paint(uint8_t* vertices, uint32_t count, uint32_t stride, const Pair& p);
// moved away from (cx, cy) `f` times as far: a critical hit's digits larger about their star's centre, their places
// with them (each digit is a quad of its own)
void scaleAbout(uint8_t* vertices, uint32_t count, uint32_t stride, float cx, float cy, float f);
constexpr float kCritScale = 1.2f;

// The critical hits' stars drawn of late: a digit whose centre lies in one (grown by a tenth each side) is a critical
// hit's - whichever the game draws first, the star or the digits, the last frames' stars count
constexpr uint64_t kStarMs = 80;
class Stars {
public:
    void add(const Box& b, uint64_t ms);
    bool holds(float x, float y, uint64_t ms) const;
    bool find(float x, float y, uint64_t ms, Box& star) const;  // and which star

private:
    struct Seen {
        Box b;
        uint64_t ms = 0;
        bool used = false;
    };
    std::array<Seen, 32> seen_{};
    size_t next_ = 0;
};

}  // namespace uagfx::numberstyle
