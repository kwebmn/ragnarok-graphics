// 3.0.29-beta.90 (the owner 2.01.2027: «надо както визуально кружечек с персонажем влевом верхнем углу всетаки
// улучшить», of the page's looks «В. «Шар»»): the character's circle - how it lives (core/circle_life), its still
// pictures (core/circle_sheet), its triangles (core/circle_draw)
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/circle_draw.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::herocircle;

namespace {

bool near(float a, float b, float by = 0.01f) { return std::fabs(a - b) < by; }

const CircleLook kLooks[] = {CircleLook::Orb, CircleLook::Arcs, CircleLook::Glass};

constexpr uint64_t kStart = 9000 * 100;  // it looks straight at us for the next five seconds

Now at(int hp, int sp = 100) {
    Now n;
    n.hp = hp, n.hpMost = 1000, n.sp = sp, n.spMost = 200;
    n.low = hp < 250;
    n.pictures = {3, 4, 3, 6};
    return n;
}
bool hurt(const Shown& s) { return s.picture >= 7 && s.picture < 10; }
bool ready(const Shown& s) { return s.picture >= 3 && s.picture < 7; }

// Frames of 16 ms for `ms`; the last of them
Shown run(Life& life, const Now& n, uint64_t& now, int ms, bool motion = true) {
    Shown s;
    for (int t = 0; t <= ms; t += 16, now += 16) s = life.step(n, now, motion);
    return s;
}
// The same: did it flinch in them, did a light of a blow shine
struct Seen {
    bool flinched = false, flashed = false;
};
Seen watch(Life& life, const Now& n, uint64_t& now, int ms) {
    Seen seen;
    for (int t = 0; t <= ms; t += 16, now += 16) {
        const Shown& s = life.step(n, now, true);
        seen.flinched |= hurt(s), seen.flashed |= s.flash > 0;
    }
    return seen;
}

uint32_t at(const panel::Picture& p, int x, int y) { return p.px[size_t(y) * size_t(p.width) + size_t(x)]; }
bool premultiplied(uint32_t c) {
    const uint32_t a = c >> 24;
    return (c >> 16 & 255) <= a && (c >> 8 & 255) <= a && (c & 255) <= a;
}

}  // namespace

TEST(circle_stands_at_its_shares_from_the_first_frame) {
    Life life;
    const Shown s = life.step(at(500), kStart, true);
    CHECK(near(s.hp, 0.5f) && near(s.sp, 0.5f) && near(s.lost, 0.5f));
    CHECK(s.lostShown == 0 && s.flash == 0 && s.heal == 0 && s.gold == 0 && s.picture == 0);
}

// The part a blow took stays a light stripe for 0.4 s, then flows away
TEST(circle_a_blow_leaves_a_stripe_that_flows_away) {
    Life life;
    uint64_t now = kStart;
    run(life, at(800), now, 300);
    life.struck(now);
    Shown s = life.step(at(500), now, true);
    CHECK(s.flash > 0.3f && s.slosh > 0.5f && hurt(s));
    s = run(life, at(500), now, 380);
    CHECK(near(s.hp, 0.5f) && s.lost > 0.79f && s.lostShown > 0.5f);
    s = run(life, at(500), now, 200);
    CHECK(s.lost < 0.75f && s.lost > 0.55f && s.lostShown > 0.5f);
    s = run(life, at(500), now, 400);
    CHECK(s.lost == s.hp && s.lostShown == 0);
}

// A poison, the price of a skill - the HP goes down with no blow: no flinch, no flash; the blow's packet and the HP it
// took come in either order
TEST(circle_only_a_blow_makes_it_flinch) {
    {
        Life life;
        uint64_t now = kStart;
        run(life, at(800), now, 100);
        const Seen seen = watch(life, at(780), now, 1000);
        CHECK(!seen.flinched && !seen.flashed);
        life.struck(now);  // the blow after it took nothing
        const Seen later = watch(life, at(780), now, 600);
        CHECK(!later.flinched && !later.flashed);
    }
    {
        Life life;
        uint64_t now = kStart;
        run(life, at(800), now, 100);
        CHECK(!watch(life, at(700), now, 200).flinched);
        life.struck(now);  // heard of after the HP was
        const Seen seen = watch(life, at(700), now, 400);
        CHECK(seen.flinched && seen.flashed);
    }
    {  // one blow upon another: a flinch has to end before the next
        Life life;
        uint64_t now = kStart;
        run(life, at(1000), now, 100);
        int began = 0, hp = 1000;
        bool was = false;
        for (int i = 0; i < 125; ++i, now += 16) {  // two seconds, a blow every 80 ms
            if (i % 5 == 0) life.struck(now), hp -= 10;
            const Shown& s = life.step(at(hp), now, true);
            const bool is = s.picture == 7;
            began += is && !was;
            was = is;
        }
        CHECK(began >= 4 && began <= 7);
    }
}

TEST(circle_healing_lights_it_the_body_s_own_rest_does_not) {
    Life life;
    uint64_t now = kStart;
    run(life, at(300), now, 100);
    CHECK(life.step(at(600), now, true).heal > 0.9f);
    run(life, at(600), now, 1000);
    CHECK(life.step(at(620), now += 16, true).heal == 0);
}

// A new level's larger whole: the share is less, yet nothing was lost
TEST(circle_a_larger_whole_is_no_loss) {
    Life life;
    uint64_t now = kStart;
    run(life, at(900), now, 100);
    Now n = at(900);
    n.hpMost = 1500;
    for (int i = 0; i < 60; ++i, now += 16) {
        const Shown& s = life.step(n, now, true);
        CHECK(s.lostShown == 0 && s.flash == 0 && !hurt(s));
    }
    CHECK(near(life.step(n, now, true).hp, 0.6f));
    // an armour taken off: the HP over the new whole goes with it, whichever of the two is heard of first
    n.hp = 1500;
    run(life, n, now, 1500);
    for (const bool wholeFirst : {true, false}) {
        life.struck(now);  // a blow about then, which took nothing
        n.hpMost = 1200;
        if (!wholeFirst) n.hp = 1200;
        const Seen seen = watch(life, n, now, 64);
        n.hp = 1200;
        const Seen later = watch(life, n, now, 64);
        CHECK(!seen.flinched && !seen.flashed && !later.flinched && !later.flashed);
        CHECK(life.step(n, now, true).lostShown == 0 && life.step(n, now, true).hp == 1);
        n.hp = n.hpMost = 1500;  // put on again
        run(life, n, now, 1500);
    }
}

TEST(circle_low_glows_and_the_fallen_is_grey) {
    Life life;
    uint64_t now = kStart;
    Shown s = run(life, at(200), now, 200);
    CHECK(s.low && s.alarm > 0.05f && s.alarm < 0.8f);
    s = run(life, at(0), now, 1500);
    CHECK(s.low && s.alarm == 0 && s.picture == at(0).pictures.all() - 1 && s.hp == 0);
    s = run(life, at(600), now, 200);
    CHECK(!s.low && s.alarm == 0 && s.picture != at(0).pictures.all() - 1);
}

// [interface] uaui_motion = 0: at once, and a frame as the one before it while nothing happens
TEST(circle_without_motion_nothing_moves) {
    Life life;
    life.step(at(800), kStart, false);
    life.struck(kStart + 16);
    const Shown hit = life.step(at(500), kStart + 16, false);
    CHECK(hit.hp == 0.5f && hit.lost == hit.hp && hit.lostShown == 0 && hit.slosh == 0);
    const Shown a = life.step(at(500), kStart + 5600, false), b = life.step(at(500), kStart + 7900, false);
    CHECK(a == b && !a.moving && a.picture == 0);
    const Shown low = life.step(at(200), kStart + 20000, false);
    CHECK(low.alarm == 0.5f);
}

// With the HP whole and nothing going on the triangles of the frame before stand: a game of hours draws them anew only
// where something moves
TEST(circle_at_rest_is_the_frame_before) {
    Life life;
    uint64_t now = kStart;
    const Shown a = run(life, at(1000, 200), now, 1000), b = run(life, at(1000, 200), now, 1000);
    CHECK(a == b);
    CHECK(!(run(life, at(990, 200), now, 100) == b));
}

// A skill cast over and over: a light now and then, not one that never goes out
TEST(circle_a_skill_lights_it_now_and_then) {
    Life life;
    uint64_t now = kStart;
    run(life, at(900), now, 100);
    life.skill(now);
    CHECK(life.step(at(900), now, true).cast > 0.95f);
    life.skill(now + 300);
    CHECK(near(life.step(at(900), now + 300, true).cast, 0.625f));
    life.skill(now + 640);
    CHECK(life.step(at(900), now + 640, true).cast > 0.95f);
}

TEST(circle_looks_about_it_and_stands_ready_in_a_fight) {
    Life life;
    CHECK(life.step(at(900), kStart + 1000, true).picture == 0);
    CHECK(life.step(at(900), kStart + 5500, true).picture == 1);
    CHECK(life.step(at(900), kStart + 7000, true).picture == 0);
    CHECK(life.step(at(900), kStart + 8000, true).picture == 2);
    uint64_t now = kStart + 9000;
    life.fought(now);
    CHECK(ready(life.step(at(900), now, true)) && ready(life.step(at(900), now + 3700, true)));
    CHECK(life.step(at(900), now + 3900, true).picture == 0);
    Now n = at(900);
    n.pose = 4;  // the game's own: on its guard
    CHECK(ready(life.step(n, now + 4000, true)));
    n.pictures = Counts{};  // nobody in it yet
    CHECK(life.step(n, now + 4016, true).picture == 0);
    n.pictures = Counts{1, 0, 0, 0};  // a portrait
    CHECK(life.step(n, now + 4032, true).picture == 0);
}

TEST(circle_another_character_begins_anew) {
    Life life;
    uint64_t now = kStart;
    run(life, at(900), now, 100);
    life.struck(now);
    run(life, at(300), now, 60);
    life.begin();
    const Shown s = life.step(at(700), now, true);
    CHECK(near(s.hp, 0.7f) && s.lostShown == 0 && s.flash == 0 && s.picture == 0);
}

TEST(circle_a_new_level_shines_and_goes_out) {
    Life life;
    uint64_t now = kStart;
    run(life, at(1000), now, 50);
    life.level(now);
    Shown s = life.step(at(1000), now, true);
    CHECK(s.gold == 1);
    s = life.step(at(1000), now + 210, true);
    CHECK(s.bump > 1.15f);
    s = life.step(at(1000), now + 1600, true);
    CHECK(s.gold == 0 && s.turn == 0 && s.bump == 1);
}

TEST(circle_sheet_has_every_part_in_its_place) {
    for (const CircleLook look : kLooks)
        for (const float unit : {1.0f, 1.6f, 2.39f, 2.8f, 4.0f}) {
            const Sheet s = paint(look, unit);
            CHECK(s.look == look && s.unit == unit);
            CHECK(s.picture.width > 0 && s.picture.width <= 2048 && s.picture.height > 0 && s.picture.height <= 2048);
            CHECK_EQ(s.picture.px.size(), size_t(s.picture.width) * size_t(s.picture.height));
            int shown = 0;
            for (size_t i = 0; i < s.at.size(); ++i) {
                const Place& p = s.at[i];
                if (p.side <= 0) continue;
                ++shown;
                CHECK(p.reach > 0 && p.x >= 0 && p.y >= 0);
                CHECK(p.x + p.side <= s.picture.width && p.y + p.side <= s.picture.height);
                for (size_t j = 0; j < i; ++j) {
                    const Place& q = s.at[j];
                    if (q.side > 0)
                        CHECK(p.x >= q.x + q.side || q.x >= p.x + p.side || p.y >= q.y + q.side ||
                              q.y >= p.y + p.side);
                }
            }
            CHECK(shown >= 10);
            size_t wrong = 0;
            for (const uint32_t c : s.picture.px) wrong += !premultiplied(c);
            CHECK_EQ(wrong, size_t(0));
        }
}

// Its owner has it in the screen's very corner: only its soft shadow and glow may be cut there
TEST(circle_sheet_is_within_its_square) {
    for (const CircleLook look : kLooks) {
        const Sheet s = paint(look, 2.8f);
        for (const Part part : {Part::Ground, Part::GroundLow, Part::Front, Part::Hp, Part::HpLow, Part::Sp}) {
            const Place& p = s.of(part);
            if (p.side <= 0) continue;
            uint32_t past = 0;
            for (int y = 0; y < p.side; ++y)
                for (int x = 0; x < p.side; ++x) {
                    const float k = 2 * p.reach / float(p.side);
                    const float dx = std::fabs((float(x) + 0.5f) * k - p.reach);
                    const float dy = std::fabs((float(y) + 0.5f) * k - p.reach);
                    if (std::max(dx, dy) > kHalf + 0.4f) past = std::max(past, at(s.picture, p.x + x, p.y + y) >> 24);
                }
            CHECK(past < 128);
        }
        const Plate plate = plateOf(look);
        CHECK(plate.down + plate.h / 2 <= kHalf + 0.5f);
    }
}

TEST(circle_sheet_of_the_plain_look_is_none) {
    CHECK(paint(CircleLook::Plain, 2).picture.px.empty());
    CHECK(paint(CircleLook::Orb, 0).picture.px.empty());
}

namespace {

Figures figuresFor(float unit) {
    Figures f;
    f.unit = unit, f.side = 2 * int(std::lround(kHalf * unit)), f.across = 6, f.counts = {3, 4, 3, 6};
    f.picture.width = 6 * (f.side + 1), f.picture.height = 3 * (f.side + 1);
    return f;
}
// How high the liquid reaches, in units under the middle: of the plain opaque points of what lies under the character
float liquidTop(const Sheet& sheet, const Drawn& d, float middle, float unit) {
    const Place& w = sheet.of(Part::White);
    const float u = (float(w.x) + float(w.side) / 2) / float(sheet.picture.width);
    const float v = (float(w.y) + float(w.side) / 2) / float(sheet.picture.height);
    float top = 1e9f;
    for (const auto& p : d.under.points)
        if (p.u == u && p.v == v && p.argb >> 24 == 255 && std::fabs(p.x - middle) < 4 * unit)
            top = std::min(top, (p.y - middle) / unit);
    return top;
}

}  // namespace

TEST(circle_draw_keeps_to_its_square_and_its_sheet) {
    for (const CircleLook look : kLooks) {
        const float unit = 2.8f, middle = float(std::lround(kHalf * unit));
        const Sheet sheet = paint(look, unit);
        const Figures figures = figuresFor(unit);
        for (const float hp : {0.0f, 0.004f, 0.02f, 0.3f, 0.5f, 0.98f, 0.997f, 1.0f})
            for (const float sp : {0.0f, 0.01f, 0.4f, 1.0f})
                for (const bool busy : {false, true}) {
                    Shown s;
                    s.hp = hp, s.sp = sp, s.lost = busy ? std::min(1.0f, hp + 0.2f) : hp, s.lostShown = busy ? 0.9f : 0;
                    s.low = hp < 0.25f, s.alarm = s.low ? 0.6f : 0;
                    if (busy) s.flash = s.heal = s.cast = s.gold = s.slosh = 1, s.turn = 2, s.bump = 1.22f;
                    s.moving = true, s.ms = 123456, s.picture = busy ? 9 : 0;
                    Drawn d;
                    draw(sheet, figures, s, middle, middle, unit, d);
                    CHECK(!d.under.points.empty() && d.person.points.size() == 4);
                    bool inside = true, whole = true, onSheet = true, colours = true;
                    for (const auto* t : {&d.under, &d.person, &d.over}) {
                        whole &= t->indices.size() % 3 == 0;
                        for (const int i : t->indices) whole &= i >= 0 && size_t(i) < t->points.size();
                        for (const auto& p : t->points) {
                            const float far = std::max(std::fabs(p.x - middle), std::fabs(p.y - middle)) / unit;
                            inside &= far < kHalf + 14;  // the glow's picture is the widest
                            onSheet &= p.u >= -0.001f && p.u <= 1.001f && p.v >= -0.001f && p.v <= 1.001f;
                            colours &= premultiplied(p.argb);
                        }
                    }
                    CHECK(inside && whole && onSheet && colours);
                }
    }
}

TEST(circle_draw_the_plain_look_draws_nothing) {
    Drawn d;
    d.under.points.resize(3);
    draw(Sheet{}, Figures{}, Shown{}, 31, 31, 1, d);
    CHECK(d.under.points.empty() && d.person.points.empty() && d.over.points.empty());
}

// The ball: full - to the top of the glass, half - to its middle
TEST(circle_draw_the_liquid_stands_at_the_hp_s_share) {
    const float unit = 2.8f, middle = float(std::lround(kHalf * unit)), r = holeOf(CircleLook::Orb).r;
    const Sheet sheet = paint(CircleLook::Orb, unit);
    const auto topOf = [&](float hp) {
        Shown s;
        s.hp = s.lost = hp;
        Drawn d;
        draw(sheet, figuresFor(unit), s, middle, middle, unit, d);
        return liquidTop(sheet, d, middle, unit);
    };
    for (const float hp : {0.2f, 0.5f, 0.8f}) CHECK(near(topOf(hp), r - 2 * r * hp, 2.2f));
    CHECK(topOf(1) < -r + 1.5f);
    CHECK(topOf(0) > 1000);  // none of it
    for (const double ms : {0.0, 777.0, 51234.0})
        for (float x = -r; x <= r; x += 2) CHECK(std::fabs(wave(x, ms, 0)) < 2.2f);
}

// The character at the size it was made for: a pixel of its picture to a pixel of the screen
TEST(circle_draw_the_character_dot_for_dot) {
    for (const float unit : {1.0f, 1.4f, 2.39f, 2.8f}) {
        const float middle = float(std::lround(kHalf * unit));
        const Sheet sheet = paint(CircleLook::Orb, unit);
        const Figures f = figuresFor(unit);
        Shown s;
        s.picture = 8;  // the third of the second row
        Drawn d;
        draw(sheet, f, s, middle, middle, unit, d);
        CHECK_EQ(d.person.points.size(), size_t(4));
        if (d.person.points.size() != 4) continue;
        const auto &a = d.person.points[0], &b = d.person.points[3];
        CHECK(near(a.x, 0, 0.001f) && near(a.y, 0, 0.001f));
        CHECK(near(b.x - a.x, float(f.side), 0.001f) && near(b.y - a.y, float(f.side), 0.001f));
        const float w = float(f.picture.width), h = float(f.picture.height);
        CHECK(near(a.u * w, float(2 * (f.side + 1)), 0.02f) && near(a.v * h, float(f.side + 1), 0.02f));
        CHECK(near((b.u - a.u) * w, float(f.side), 0.02f) && near((b.v - a.v) * h, float(f.side), 0.02f));
        // a picture it has not (the hero's after a portrait's): the last one it has
        s.picture = 99;
        draw(sheet, f, s, middle, middle, unit, d);
        CHECK(near(d.person.points[0].u * w, float(4 * (f.side + 1)), 0.02f));
        CHECK(near(d.person.points[0].v * h, float(2 * (f.side + 1)), 0.02f));
    }
}
