// 3.0.25-beta.25 (RO Classic+ 8 - the owner 10.12 «1, 3,4,5,6,7,8,9»: «Стили цифр урона ... пару стилей, по умолчанию
// выключенных»): core/number_styles - the game's own digits restyled, never words of ours
#include <algorithm>
#include <cstring>
#include <vector>

#include "core/number_styles.hpp"
#include "test.hpp"

using namespace uagfx;
namespace ns = uagfx::numberstyle;

namespace {

uint32_t alphaOf(uint32_t c) { return c >> 24; }
int lumaOf(uint32_t c) { return int((c >> 16) & 0xFF) * 3 + int((c >> 8) & 0xFF) * 6 + int(c & 0xFF); }

// A TL quad: x y z rhw, diffuse, specular, u v - 32 bytes a vertex
std::vector<uint8_t> quad(float x0, float y0, float x1, float y1, uint32_t diffuse) {
    std::vector<uint8_t> v(4 * 32, 0);
    const float xy[4][2] = {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}};
    const float uv[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    for (int i = 0; i < 4; ++i) {
        std::memcpy(&v[size_t(i) * 32], xy[i], 8);
        std::memcpy(&v[size_t(i) * 32 + 16], &diffuse, 4);
        std::memcpy(&v[size_t(i) * 32 + 24], uv[i], 8);
    }
    return v;
}

float at(const std::vector<uint8_t>& v, int vertex, int offset) {
    float f = 0;
    std::memcpy(&f, &v[size_t(vertex) * 32 + size_t(offset)], 4);
    return f;
}

uint32_t colourAt(const std::vector<uint8_t>& v, int vertex) {
    uint32_t c = 0;
    std::memcpy(&c, &v[size_t(vertex) * 32 + 16], 4);
    return c;
}

}  // namespace

TEST(number_styles_know_the_digits_and_the_critical_star_by_their_frames) {
    // 이팩트\숫자.spr: 8x11, 6x11, 8x11, then 10x13; msg.spr / bluemsg.spr: Miss 49x16, Guard 67x16, Critical!! 112x18,
    // the star 70x60, the bubble 27x24, Lucky 38x8
    CHECK(ns::frameOf(8, 11) == ns::Frame::Digit);
    CHECK(ns::frameOf(6, 11) == ns::Frame::Digit);
    CHECK(ns::frameOf(10, 13) == ns::Frame::Digit);
    CHECK(ns::frameOf(70, 60) == ns::Frame::Star);
    CHECK(ns::frameOf(49, 16) == ns::Frame::Other);
    CHECK(ns::frameOf(112, 18) == ns::Frame::Other);
    CHECK(ns::frameOf(27, 24) == ns::Frame::Other);
    CHECK(ns::frameOf(38, 8) == ns::Frame::Other);
}

TEST(number_styles_tell_whose_number_by_the_colour_the_game_gives_it) {
    CHECK(ns::kindOf(0xFFFFFFFFu) == ns::Kind::Dealt);
    CHECK(ns::kindOf(0x40FFFFFFu) == ns::Kind::Dealt);  // fading: its alpha not asked
    CHECK(ns::kindOf(0xFFFF0000u) == ns::Kind::Taken);
    CHECK(ns::kindOf(0xFFE02828u) == ns::Kind::Taken);
    CHECK(ns::kindOf(0xFF00FF00u) == ns::Kind::Heal);
    CHECK(ns::kindOf(0xFF40E040u) == ns::Kind::Heal);
    CHECK(ns::kindOf(0xFF3060FFu) == ns::Kind::Other);  // SP's blue
    CHECK(ns::kindOf(0xFFFFFF00u) == ns::Kind::Other);  // a combo's yellow
}

TEST(number_styles_gold_paints_each_kind_lighter_at_the_top) {
    ns::Pair dealt, crit, taken, heal, other;
    CHECK(ns::goldOf(ns::Kind::Dealt, false, dealt));
    CHECK(ns::goldOf(ns::Kind::Dealt, true, crit));
    CHECK(ns::goldOf(ns::Kind::Taken, false, taken));
    CHECK(ns::goldOf(ns::Kind::Heal, false, heal));
    CHECK(!ns::goldOf(ns::Kind::Other, false, other));
    for (const ns::Pair* p : {&dealt, &crit, &taken, &heal}) CHECK(lumaOf(p->top) > lumaOf(p->bottom));
    CHECK(((dealt.bottom >> 16) & 0xFF) > (dealt.bottom & 0xFF));  // gold: warm
    CHECK(crit.bottom != dealt.bottom);                            // a critical hit its own
    CHECK(((taken.bottom >> 16) & 0xFF) > ((taken.bottom >> 8) & 0xFF) * 2);  // red
    CHECK(((heal.bottom >> 8) & 0xFF) > ((heal.bottom >> 16) & 0xFF) * 2);    // green
}

TEST(number_styles_edge_lies_round_the_glyph_under_it) {
    // a white 4x4 square in an 8x8 frame, padded 3 each side, its edge 2 texels wide
    std::vector<uint32_t> frame(64, 0);
    for (int y = 2; y < 6; ++y)
        for (int x = 2; x < 6; ++x) frame[size_t(y) * 8 + size_t(x)] = 0xFFFFFFFFu;
    const std::vector<uint32_t> out = ns::edged(frame.data(), 8, 8, 3, 2.0f);
    CHECK_EQ(out.size(), size_t(14 * 14));
    const auto px = [&out](int x, int y) { return out[size_t(y) * 14 + size_t(x)]; };
    CHECK_EQ(px(5 + 2, 5 + 2), 0xFFFFFFFFu);             // the glyph itself as it was
    CHECK(alphaOf(px(4, 7)) >= 200 && lumaOf(px(4, 7)) < 200);  // one texel left of it: dark, solid
    CHECK(alphaOf(px(3, 7)) >= 100);                      // two: still the edge
    CHECK_EQ(alphaOf(px(0, 7)), 0u);                      // five: past it
    CHECK_EQ(alphaOf(px(0, 0)), 0u);
    CHECK_EQ(alphaOf(px(13, 13)), 0u);
}

TEST(number_styles_edged_copy_keeps_the_sharp_copy_and_its_room) {
    std::vector<uint32_t> digit(8 * 11, 0);
    for (int y = 1; y < 10; ++y)
        for (int x = 2; x < 6; ++x) digit[size_t(y) * 8 + size_t(x)] = 0xFFFFFFFFu;
    int pad = 0;
    const sharpframes::Copy c = ns::edgedCopy(digit.data(), 8, 11, pad);
    CHECK(pad > 0);
    CHECK_EQ(pad % 8, 0);                  // the levels halve evenly - their sizes as the card is sent them
    CHECK_EQ(c.width, 8 * 16 + 2 * pad);   // a digit's copy is 16 times its frame (core/sharp_frames)
    CHECK_EQ(c.height, 11 * 16 + 2 * pad);
    CHECK_EQ(c.levels.size(), size_t(5));
    int lw = c.width, lh = c.height;
    for (size_t i = 0; i < c.levels.size(); ++i) {
        CHECK_EQ(c.levels[i].size(), size_t(lw) * size_t(lh));  // win/sharp_frames sends level i as (w >> i, h >> i)
        lw = std::max(1, lw / 2), lh = std::max(1, lh / 2);
    }
    CHECK_EQ(c.width >> 4, 8 + 2 * pad / 16);  // down to the frame's own size and its room
}

TEST(number_styles_grow_the_quad_about_its_centre_and_paint_it_top_and_bottom) {
    std::vector<uint8_t> v = quad(10, 20, 30, 60, 0x80FFFFFFu);
    const ns::Box b = ns::boxOf(v.data(), 4, 32);
    CHECK(b.x0 == 10 && b.y0 == 20 && b.x1 == 30 && b.y1 == 60);
    ns::grow(v.data(), 4, 32, 1.5f, 1.25f);
    CHECK(at(v, 0, 0) == 5 && at(v, 0, 4) == 15);
    CHECK(at(v, 3, 0) == 35 && at(v, 3, 4) == 65);
    CHECK(at(v, 3, 24) == 1 && at(v, 3, 28) == 1);  // its texture's coordinates kept
    ns::paint(v.data(), 4, 32, ns::Pair{0x00FFEEAAu, 0x00CC5500u});
    CHECK_EQ(colourAt(v, 0), 0x80FFEEAAu);  // the top, the game's alpha kept
    CHECK_EQ(colourAt(v, 1), 0x80FFEEAAu);
    CHECK_EQ(colourAt(v, 2), 0x80CC5500u);  // the bottom
    CHECK_EQ(colourAt(v, 3), 0x80CC5500u);
    // a critical hit's number larger about its star's centre - its digits' places with them
    std::vector<uint8_t> d = quad(10, 20, 30, 60, 0xFFFFFFFFu);
    ns::scaleAbout(d.data(), 4, 32, 20, 40, 1.2f);
    CHECK(at(d, 0, 0) == 8 && at(d, 0, 4) == 16);
    CHECK(at(d, 3, 0) == 32 && at(d, 3, 4) == 64);
}

TEST(number_styles_a_digit_on_a_star_just_seen_is_a_critical_hits) {
    ns::Stars stars;
    CHECK(!stars.holds(135, 130, 1000));
    stars.add(ns::Box{100, 100, 170, 160}, 1000);
    CHECK(stars.holds(135, 130, 1050));
    CHECK(stars.holds(176, 130, 1010));   // its box grown by a tenth: the digits sit across its middle
    CHECK(!stars.holds(180, 130, 1010));
    CHECK(!stars.holds(135, 130, 1000 + ns::kStarMs + 1));  // gone by then
    CHECK(!stars.holds(300, 300, 1010));
    ns::Box star;
    CHECK(stars.find(150, 120, 1020, star));
    CHECK(star.x0 == 100 && star.y1 == 160);  // the star itself: its centre the number's
}
