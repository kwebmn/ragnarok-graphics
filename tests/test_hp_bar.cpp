// 3.0.29-beta.62 (the owner 31.12: «когда бьют то на персонаже она не меняется. возможно надо подумать как сделать эту
// полоску более красивее но под стиль старой»): [interface] hp_bars - the HP bars under the characters in our look.
// The game's moves by whole pixels of 60: a blow under 1.7 % of the HP could leave it as it was.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "core/gauge_scale.hpp"
#include "core/head_bars.hpp"
#include "core/hp_bar.hpp"
#include "test.hpp"

using namespace uagfx;
using hpbar::Motion;
using hpbar::Now;
using hpbar::Piece;

namespace {
bool near(float a, float b, float by = 0.002f) { return std::fabs(a - b) < by; }

const std::vector<HpBars> kLooks{HpBars::Clean, HpBars::Gold, HpBars::Smooth};

hpbar::Bar barAt(float unit, bool sp) {
    hpbar::Bar b;
    b.middle = 300, b.top = 200, b.unit = unit;
    b.hp.share = 0.5f;
    b.sp = sp ? 0.4f : -1;
    return b;
}

std::vector<Piece> painted(HpBars look, const hpbar::Bar& b) {
    std::vector<Piece> to;
    hpbar::paint(to, look, b);
    return to;
}

// what a pixel shows: the pieces over one another on black (#rrggbb)
uint32_t pixel(const std::vector<Piece>& all, int x, int y) {
    float c[3] = {0, 0, 0};
    for (const Piece& p : all) {
        if (x < p.x || y < p.y || x >= p.x + p.w || y >= p.y + p.h) continue;
        const float t = p.h > 1 ? (float(y - p.y) + 0.5f) / float(p.h) : 0;
        const auto at = [&](int shift) {
            return float(p.top >> shift & 255) + (float(p.bottom >> shift & 255) - float(p.top >> shift & 255)) * t;
        };
        const float a = at(0) / 255;
        for (int i = 0; i < 3; ++i) c[i] = c[i] * (1 - a) + at(24 - 8 * i) * a;
    }
    return uint32_t(c[0] + 0.5f) << 16 | uint32_t(c[1] + 0.5f) << 8 | uint32_t(c[2] + 0.5f);
}

struct Bounds {
    int x0 = 1 << 20, y0 = 1 << 20, x1 = -(1 << 20), y1 = -(1 << 20);
};
Bounds boundsOf(const std::vector<Piece>& all) {
    Bounds b;
    for (const Piece& p : all) {
        b.x0 = std::min(b.x0, p.x), b.y0 = std::min(b.y0, p.y);
        b.x1 = std::max(b.x1, p.x + p.w), b.y1 = std::max(b.y1, p.y + p.h);
    }
    return b;
}

// how many pixels of the HP strip's middle row differ between two states of a bar
int changed(HpBars look, const hpbar::Bar& a, const hpbar::Bar& b) {
    const std::vector<Piece> one = painted(look, a), two = painted(look, b);
    const int y = int(a.top) + 5;
    int n = 0;
    for (int x = 200; x < 400; ++x) n += pixel(one, x, y) != pixel(two, x, y);
    return n;
}
}  // namespace

TEST(hp_bar_the_first_hp_lights_nothing) {
    Motion m;
    CHECK(near(m.now(5).share, 0) && !m.moving(5));  // nothing known yet
    m.step(600, 1000, 10000);
    const Now n = m.now(10000);
    CHECK(near(n.share, 0.6f) && near(n.lost, 0) && near(n.light, 0) && near(n.flash, 0));
    CHECK(!m.moving(10000));
    m.step(600, 1000, 10500);  // the same again
    CHECK(!m.moving(10500));
}

TEST(hp_bar_a_blow_lights_white_turns_amber_and_draws_in) {
    Motion m;
    m.step(1000, 1000, 5000);
    m.step(900, 1000, 6000);
    Now n = m.now(6000);
    CHECK(near(n.share, 0.9f) && near(n.lost, 0.1f) && near(n.heat, 0) && near(n.flash, 1));
    n = m.now(6150);  // half way to amber, the part lost still whole
    CHECK(near(n.lost, 0.1f) && near(n.heat, 0.5f) && n.flash > 0.3f && n.flash < 0.45f);
    n = m.now(6525);  // half drawn in
    CHECK(near(n.lost, 0.05f) && near(n.heat, 1) && near(n.flash, 0));
    CHECK(m.moving(6700));
    n = m.now(6750);
    CHECK(near(n.lost, 0) && !m.moving(6750));
}

TEST(hp_bar_one_blow_after_another_adds_up) {
    Motion m;
    m.step(1000, 1000, 5000);
    m.step(900, 1000, 6000);
    m.step(850, 1000, 6200);  // the first part still stands: both of them
    CHECK(near(m.now(6200).lost, 0.15f) && near(m.now(6200).flash, 1));
    Motion late;
    late.step(1000, 1000, 5000);
    late.step(900, 1000, 6000);
    late.step(850, 1000, 6525);  // half of the first drawn in already
    CHECK(near(late.now(6525).lost, 0.1f));
}

TEST(hp_bar_what_is_healed_lights_and_fades) {
    Motion m;
    m.step(400, 1000, 5000);
    m.step(700, 1000, 6000);
    Now n = m.now(6000);
    CHECK(near(n.share, 0.7f) && near(n.gainFrom, 0.4f) && near(n.light, 1) && near(n.lost, 0) && near(n.flash, 0));
    n = m.now(6350);
    CHECK(near(n.light, 0.5f));
    CHECK(!m.moving(6700) && near(m.now(6700).light, 0));
    // healed right after a blow, over what it took: nothing draws in any more
    Motion hurt;
    hurt.step(1000, 1000, 5000);
    hurt.step(900, 1000, 6000);
    hurt.step(1000, 1000, 6100);
    CHECK(near(hurt.now(6100).lost, 0) && near(hurt.now(6100).gainFrom, 0.9f));
    // ... and only a part of it: the rest goes on drawing in
    Motion part;
    part.step(1000, 1000, 5000);
    part.step(800, 1000, 6000);
    part.step(900, 1000, 6100);
    CHECK(near(part.now(6100).lost, 0.1f) && near(part.now(6100).share, 0.9f));
}

TEST(hp_bar_another_most_is_no_blow) {
    Motion m;
    m.step(1000, 1000, 5000);
    m.step(1000, 1250, 6000);  // a blessing's VIT: the share falls, nothing was lost
    CHECK(near(m.now(6000).share, 0.8f) && near(m.now(6000).lost, 0) && !m.moving(6000));
    m.step(1000, 1000, 7000);
    CHECK(near(m.now(7000).share, 1) && near(m.now(7000).light, 0));
    m.step(1200, 1000, 8000);  // more than the most: full
    CHECK(near(m.now(8000).share, 1));
}

TEST(hp_bar_red_as_the_games_own) {
    CHECK(hpbar::low(249, 1000) && !hpbar::low(250, 1000));  // its whole per cent under 25
    CHECK(hpbar::low(0, 100) && !hpbar::low(10, 0));
    CHECK(near(hpbar::share(50, 200), 0.25f) && near(hpbar::share(5, 0), 0) && near(hpbar::share(-3, 10), 0));
}

// where the game's own gauge stands: its box's corners at the target's pixels, far off toward its top's middle
TEST(hp_bar_for_a_gauge_of_the_games) {
    hpbar::Gauge g;
    g.x = 518, g.y = 181, g.w = 60, g.h = 9;
    g.hp = 200, g.most = 853, g.sp = 53, g.spMost = 106, g.withSp = true;
    hpbar::Now now;
    now.share = hpbar::share(g.hp, g.most);
    const hpbar::Bar b = hpbar::barOf(g, now, 1.75f, 1);
    CHECK(b.low && b.sp == 0.5f && b.hp.share == now.share && b.unit == 1.75f);
    const Bounds at = boundsOf(painted(HpBars::Clean, b));
    CHECK(std::abs(float(at.x0) - 518 * 1.75f) <= 1 && std::abs(float(at.x1) - 578 * 1.75f) <= 1);
    CHECK(std::abs(float(at.y0) - 181 * 1.75f) <= 1 && std::abs(float(at.y1) - 190 * 1.75f) <= 1);
    const Bounds far = boundsOf(painted(HpBars::Clean, hpbar::barOf(g, now, 1.75f, 0.6f)));
    CHECK(std::abs((far.x0 + far.x1) - (at.x0 + at.x1)) <= 2 && far.y0 == at.y0);
    CHECK_EQ(far.x1 - far.x0, 63);
    CHECK(!hpbar::full(g));
    g.hp = g.most;
    CHECK(!hpbar::full(g));  // SP is not
    g.sp = g.spMost;
    CHECK(hpbar::full(g));
    g.withSp = false, g.sp = 0;  // the party's: HP alone
    CHECK(hpbar::full(g) && hpbar::barOf(g, now, 1, 1).sp < 0);
}

// 3.0.29-beta.76: on the owner's whole 4K screen (2194 x 1234 of the game's pixels) as large to the picture as in the
// window the look was chosen in, and still over the name
TEST(hp_bar_as_large_to_the_picture_on_every_screen) {
    hpbar::Gauge g;
    g.x = 1067, g.y = 640, g.w = 60, g.h = 9, g.hp = g.most = g.sp = g.spMost = 100, g.withSp = true;
    for (const float high : {617.0f, 768.0f, 1080.0f, 1234.0f, 1440.0f, 2160.0f}) {
        const hpbar::Bar b = hpbar::barOf(g, hpbar::Now{1}, 1.75f, gaugescale::byPicture(high));
        const Bounds at = boundsOf(painted(HpBars::Clean, b));
        CHECK(std::fabs(float(at.x1 - at.x0) / (high * 1.75f) - 105.0f / 1080) < 0.0025f);
        CHECK(std::fabs(float(at.x0 + at.x1) / 2 - 1097 * 1.75f) <= 1 && std::abs(at.y0 - int(640 * 1.75f)) <= 1);
        // the game's gauge stands 12/480 of the picture under the feet, the name 20/480
        CHECK(float(at.y1) < 640 * 1.75f + high * 1.75f * 8 / 480 + 1);
    }
}

TEST(hp_bar_every_blow_is_seen) {
    // 1 HP of 20000 at any fill: the game's own bar stays as it was (0.005 % of 58 pixels)
    for (const HpBars look : kLooks)
        for (const int hp : {20000, 19990, 15000, 7321, 400, 1}) {
            Motion m;
            m.step(hp, 20000, 5000);
            hpbar::Bar before = barAt(1.75f, true), after = before;
            before.hp = m.now(5900);
            m.step(hp - 1, 20000, 6000);
            after.hp = m.now(6000);
            CHECK(changed(look, before, after) >= 2);
            after.hp = m.now(6290);  // and it stays for a while
            CHECK(changed(look, before, after) >= 2);
            CHECK(pixel(painted(look, after), 300 - 30, 200) != pixel(painted(look, before), 300 - 30, 200) ||
                  m.now(6290).flash <= 0);
        }
}

TEST(hp_bar_stands_where_the_games_did) {
    for (const HpBars look : kLooks)
        for (const float unit : {0.6f, 1.0f, 1.05f, 1.25f, 1.5f, 1.75f, 2.0f, 2.5f, 3.5f})
            for (const bool sp : {false, true}) {
                const Bounds b = boundsOf(painted(look, barAt(unit, sp)));
                const float w = 60 * unit, h = (sp ? 9 : 5) * unit, more = 2 + unit;
                CHECK(std::fabs(float(b.x0 + b.x1) / 2 - 300) <= 1);  // its middle
                CHECK(std::fabs(float(b.x1 - b.x0) - w) <= 2 * more);
                CHECK(b.y0 >= 200 - int(more) && b.y0 <= 201);
                CHECK(std::fabs(float(b.y1 - b.y0) - h) <= 2 * more + 1);
                CHECK_EQ(hpbar::height(look, unit, sp), b.y1 - b.y0);
                hpbar::Bar over = barAt(unit, sp);  // over a head: it ends where it is told to
                over.top = hpbar::topOver(look, 150, unit, sp);
                CHECK_EQ(boundsOf(painted(look, over)).y1, 150);
            }
}

TEST(hp_bar_its_strips_are_seen_at_every_size) {
    for (const HpBars look : kLooks)
        for (const float unit : {0.6f, 1.0f, 1.25f, 1.75f, 2.5f, 3.5f}) {
            const std::vector<Piece> p = painted(look, barAt(unit, true));
            const Bounds b = boundsOf(p);
            int green = 0, blue = 0, lastGreen = 0;
            const int x = 300 - int(15 * unit);  // within HP's half and SP's four tenths
            for (int y = b.y0; y < b.y1; ++y) {
                const uint32_t c = pixel(p, x, y);
                const int r = int(c >> 16), g = int(c >> 8 & 255), bl = int(c & 255);
                if (g > r + 40 && g > bl + 40) {
                    ++green, lastGreen = y;
                } else if (bl > r + 60 && g > r + 30) {  // not the frame's blue
                    ++blue;
                    CHECK(y > lastGreen);  // SP under HP
                }
            }
            CHECK(green >= 2 && blue >= 1);
            CHECK(green >= blue);  // HP's the thicker
        }
}

// 3.0.29-beta.67: over a head each look's strips are no thinner than the plain bar's there (core/head_bars), and the
// bar ends where that one does; the bars under the feet are told no height and stay as they are
TEST(hp_bar_over_a_head_no_thinner_than_the_plain_one) {
    headbars::Switches on;
    on.self = on.party = true;
    for (const HpBars look : kLooks)
        for (const float scale : {0.66f, 1.0f, 1.6f})
            for (const int lines : {617, 1080, 1234})
                for (const bool self : {false, true}) {
                    headbars::Vitals v;
                    v.hp = v.hpMost = 500;
                    if (self) v.sp = v.spMost = 100;
                    const headbars::Bars plain = headbars::place(v, self, 300 / 1.75f, 200, 40, lines, scale, on);
                    hpbar::Bar b = barAt(plain.hp.w / 60 * 1.75f, self);
                    b.hp.share = 1, b.sp = self ? 1.0f : -1;
                    b.tall = plain.hp.h * 1.75f;
                    const float foot = (plain.frame.y + plain.frame.h) * 1.75f;
                    b.top = hpbar::topOver(look, foot, b.unit, self, b.tall);
                    const std::vector<Piece> p = painted(look, b);
                    const Bounds at = boundsOf(p);
                    CHECK_EQ(at.y1, int(std::lround(foot)));
                    CHECK_EQ(at.y1 - at.y0, hpbar::height(look, b.unit, self, b.tall));
                    CHECK(at.y1 - at.y0 >= hpbar::height(look, b.unit, self));
                    CHECK(std::fabs(float(at.y1 - at.y0) - plain.frame.h * 1.75f) < 3 + 2 * b.unit);  // near its size
                    int green = 0, blue = 0;
                    for (int y = at.y0; y < at.y1; ++y) {
                        const uint32_t c = pixel(p, 300, y);
                        const int r = int(c >> 16), g = int(c >> 8 & 255), bl = int(c & 255);
                        if (g > r + 40 && g > bl + 40) ++green;
                        if (bl > r + 60 && g > r + 20) ++blue;  // its light edge too, not the frame's blue
                    }
                    CHECK(float(green) > plain.hp.h * 1.75f - 0.1f);
                    if (self) CHECK(float(blue) > plain.sp.h * 1.75f - 0.1f);
                }
}

TEST(hp_bar_low_is_red_and_an_empty_one_dark) {
    for (const HpBars look : kLooks) {
        hpbar::Bar b = barAt(1.75f, false);
        b.hp.share = 0.2f, b.low = true;
        const std::vector<Piece> p = painted(look, b);
        const uint32_t c = pixel(p, 300 - 42, 204);  // within its fifth
        CHECK((c >> 16) > 150 && (c >> 8 & 255) < 120);
        const uint32_t dark = pixel(p, 320, 204);  // past it: the ground
        CHECK((dark >> 16) < 70 && (dark >> 8 & 255) < 70);
        b.hp.share = 0;
        for (int x = 260; x < 340; x += 7) CHECK((pixel(painted(look, b), x, 204) >> 16) < 70);
    }
}

TEST(hp_bar_ticks_each_tenth) {
    for (const HpBars look : kLooks) {
        hpbar::Bar b = barAt(1.75f, true);
        b.hp.share = 1;
        const size_t plain = painted(look, b).size();
        b.ticks = true;
        CHECK_EQ(painted(look, b).size(), plain + 9);
    }
}

// 3.0.29-beta.76 (the owner 2.01.2027: «с полосками хп чтото не получилось, старые»): the monsters' bars in the same
// looks - each in the plain one's place, its strip no thinner, its foot where that one's was
TEST(hp_bar_in_a_plain_one_s_place) {
    // a monster's, the target's, a boss', an MVP's: in a small window, on a whole full-HD and a 4K screen
    const std::array<float, 2> kSizes[] = {{27.6f, 3}, {48.3f, 5.3f},  {92, 10},
                                           {128, 13},  {124.2f, 13}, {217.6f, 20.8f}};
    for (const HpBars look : kLooks)
        for (const auto& [w, h] : kSizes)
            for (const float y : {200.0f, 200.4f, 200.8f}) {
                const float edge = 1.3f;
                hpbar::Bar b = hpbar::inPlaceOf(look, 300 - w / 2, y, w, h, edge);
                b.hp.share = 1;
                const std::vector<Piece> p = painted(look, b);
                const Bounds at = boundsOf(p);
                CHECK_EQ(at.y1, int(std::lround(y + h + edge)));
                CHECK(std::fabs(float(at.x0 + at.x1) / 2 - 300) <= 1);
                CHECK(std::fabs(float(at.x1 - at.x0) - (w + 2 * edge)) <= 4 + 2 * b.unit);
                CHECK(float(at.y1 - at.y0) < h + 2 * edge + 3 + 2 * b.unit);
                int green = 0;
                for (int i = at.y0; i < at.y1; ++i) {
                    const uint32_t c = pixel(p, 300, i);
                    green += int(c >> 8 & 255) > int(c >> 16) + 40 && int(c >> 8 & 255) > int(c & 255) + 40;
                }
                CHECK(float(green) > h - 1);
            }
}

TEST(hp_bar_a_boss_s_and_an_mvp_s_by_their_colour) {
    for (const HpBars look : kLooks) {
        hpbar::Bar b = barAt(1.75f, false);
        b.hp.share = 1;
        const auto middle = [&](hpbar::Tone tone, bool low) {
            b.tone = tone, b.low = low;
            const uint32_t c = pixel(painted(look, b), 300, 204);
            return std::array<int, 3>{int(c >> 16), int(c >> 8 & 255), int(c & 255)};
        };
        const auto green = middle(hpbar::Tone::Green, false), gold = middle(hpbar::Tone::Gold, false);
        const auto violet = middle(hpbar::Tone::Violet, false);
        CHECK(green[1] > green[0] + 60 && green[1] > green[2] + 60);
        CHECK(gold[0] > 200 && gold[1] > 140 && gold[2] < gold[1] - 40);
        CHECK(violet[2] > violet[0] + 30 && violet[0] > violet[1] + 20);
        CHECK(middle(hpbar::Tone::Gold, true) == middle(hpbar::Tone::Green, true));  // low: red, whoever it is
        CHECK(middle(hpbar::Tone::Violet, true)[0] > middle(hpbar::Tone::Violet, true)[1] + 80);
    }
}

TEST(hp_bar_of_one_that_hits_you_has_a_red_edge) {
    for (const HpBars look : kLooks)
        for (const float unit : {0.8f, 1.6f, 2.2f, 3.7f}) {
            hpbar::Bar b = barAt(unit, false);
            const std::vector<Piece> plain = painted(look, b);
            b.hitting = true;
            const std::vector<Piece> red = painted(look, b);
            const Bounds was = boundsOf(plain), is = boundsOf(red);
            const int wide = was.x0 - is.x0;
            CHECK(wide >= 2 && wide <= 2 + int(2 * unit));
            CHECK(was.y0 - is.y0 == wide && is.x1 - was.x1 == wide && is.y1 - was.y1 == wide);  // the same all round
            const uint32_t over = pixel(red, 300, is.y0 + wide / 2), under = pixel(red, 300, is.y1 - 1 - wide / 2);
            for (const uint32_t c : {over, under})
                CHECK(int(c >> 16) > 180 && int(c >> 8 & 255) < 110 && int(c & 255) < 110);
            for (int x = int(300 - 24 * unit); x < int(300 + 24 * unit); x += 5)  // within: as it was
                for (int y = was.y0; y < was.y1; ++y) {
                    const uint32_t a = pixel(red, x, y), c = pixel(plain, x, y);
                    for (const int shift : {0, 8, 16})  // (a smooth one's edge lets a twentieth of it through)
                        CHECK(std::abs(int(a >> shift & 255) - int(c >> shift & 255)) < 15);
                }
        }
}

// a crowd's bars as triangles for the card: the same boxes, their colours premultiplied
TEST(hp_bar_as_triangles) {
    const std::vector<Piece> p{{10, 20, 30, 4, 0xFF8040FF, 0x20406080}, {5, 6, 1, 1, 0xFFFFFF00, 0xFFFFFF00}};
    uaui::Triangles t;
    hpbar::meshOf(t, p);
    CHECK_EQ(t.points.size(), size_t(8));
    CHECK_EQ(t.indices.size(), size_t(12));
    if (t.points.size() != 8 || t.indices.size() != 12) return;
    CHECK(t.points[0].x == 10 && t.points[0].y == 20 && t.points[3].x == 40 && t.points[3].y == 24);
    CHECK_EQ(t.points[0].argb, 0xFFFF8040u);
    CHECK_EQ(t.points[1].argb, t.points[0].argb);
    CHECK_EQ(t.points[2].argb, 0x80102030u);  // half see-through
    CHECK_EQ(t.points[4].argb, 0u);
    for (size_t i = 0; i < 12; ++i) CHECK(t.indices[i] >= int(i / 6 * 4) && t.indices[i] < int(i / 6 * 4 + 4));
    hpbar::meshOf(t, p);  // the next one's beside them
    CHECK_EQ(t.points.size(), size_t(16));
    CHECK_EQ(t.indices.back(), 14);
}

TEST(hp_bar_the_games_look_paints_nothing) { CHECK(painted(HpBars::Game, barAt(1.75f, true)).empty()); }

TEST(hp_bar_motions_by_whose_they_are) {
    hpbar::Motions all;
    all.step(1, 100, 100, 1000);
    all.step(2, 50, 100, 1000);
    CHECK(near(all.step(1, 90, 100, 1016).now(1016).lost, 0.1f));
    CHECK(near(all.step(2, 50, 100, 1016).now(1016).lost, 0));
    all.sweep(1100);
    CHECK(near(all.step(1, 90, 100, 1100).now(1100).lost, 0.1f));
    // not on the screen for a while: the next one under its key starts anew
    all.sweep(2000);
    CHECK(near(all.step(2, 10, 100, 2000).now(2000).lost, 0));
}
