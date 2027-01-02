// 3.0.29-beta.62 (the owner 31.12 «когда показывается опыт от мома, надо в какойто стилизации как например урон
// проходит или как хил, а не просто желтые цифры, чтобы красиво было»): core/exp_digits - a kill's experience in the
// game's damage digits, its signs, its ways over the monster; core/exp_gain's place in the world
#include <algorithm>
#include <cmath>
#include <string>

#include "core/config.hpp"
#include "core/exp_digits.hpp"
#include "core/exp_gain.hpp"
#include "core/live_config.hpp"
#include "exp_glyphs.hpp"
#include "test.hpp"

using namespace uagfx;
using expdigits::Moment;
using expdigits::Placed;

namespace {

using expglyphs::dots;

std::string spelt(const std::vector<Placed>& all) {
    std::string out;
    for (const Placed& p : all)
        out += p.glyph < 10 ? char('0' + p.glyph) : p.glyph == expdigits::kPlus ? '+'
                                                  : p.glyph == expdigits::kExp ? 'E' : 'J';
    return out;
}

constexpr float kWait = float(expdigits::kWaitMs), kGone = float(expdigits::kLifeMs - expdigits::kWaitMs);
Moment heal(bool job, float ms, bool alone = false) {  // `ms` from where they begin
    return expdigits::at(ExpGainLook::Heal, job, alone, kWait + ms);
}

}  // namespace

TEST(exp_digits_the_signs_are_drawn_as_the_digits) {
    for (const int g : {expdigits::kPlus, expdigits::kExp, expdigits::kJob}) {
        const spritefile::Image s = expdigits::sign(g);
        CHECK(s.w > 0 && s.h > 0 && s.argb.size() == size_t(s.w) * size_t(s.h));
        int ink = 0, rim = 0;
        for (int y = 0; y < s.h; ++y)
            for (int x = 0; x < s.w; ++x) {
                const uint32_t c = s.argb[size_t(y) * size_t(s.w) + size_t(x)];
                if (c == 0xFF000000u) {
                    ++rim;
                } else if (c) {
                    ++ink;
                    CHECK(x > 0 && y > 0 && x < s.w - 1 && y < s.h - 1);  // the rim goes all round
                }
            }
        CHECK(ink > 20 && rim > 20);
    }
    CHECK(expdigits::sign(3).w == 0);  // a digit is the file's
}

// 3.0.29-beta.76 (the owner 2.01.2027: «цифры с опытом надо сделать побольше ... и както поярче»): each glyph light
// above and deep below, gold or blue, a thick dark rim of its colour round it
TEST(exp_digits_made_bright) {
    const spritefile::Image plus = expdigits::sign(expdigits::kPlus), big = expdigits::enlarged(plus);
    CHECK(big.w == 80 && big.h == 80);
    CHECK(expdigits::enlarged(spritefile::Image{}).w == 0 && expdigits::bright(spritefile::Image{}, false).w == 0);
    const int rim = int(expdigits::kRimDots * 8);
    for (const bool job : {false, true}) {
        const spritefile::Image s = expdigits::bright(plus, job);
        CHECK(s.w == 80 + 2 * rim && s.h == 80 + 2 * rim && s.argb.size() == size_t(s.w) * size_t(s.h));
        struct Of {
            int a, r, g, b;
        };
        const auto at = [&](int x, int y) {
            const uint32_t c = s.argb[size_t(y) * size_t(s.w) + size_t(x)];
            return Of{int(c >> 24), int(c >> 16 & 255), int(c >> 8 & 255), int(c & 255)};
        };
        const int stem = s.w / 2;  // straight down the plus: its own black rim, then its ink, eight dots of it
        const Of top = at(stem, rim + 12), foot = at(stem, s.h - rim - 13), edge = at(stem, rim + 2);
        CHECK(top.a == 255 && top.r > 220 && top.g > 235 && top.b > 200);  // nearly white
        CHECK(foot.a == 255 && (job ? foot.b > 240 && foot.r < 90 : foot.r > 240 && foot.b < 50));
        CHECK(foot.g < top.g - 40);
        CHECK(edge.a == 255 && edge.r < 90 && edge.g < 40 && (job ? edge.b > edge.r : edge.r > edge.b));
        CHECK(at(stem, rim - 4).a == 255 && at(stem, 1).a == 0);  // grown past the file's rim, a clear line round it
        CHECK(at(0, 0).a == 0);
    }
}

// ... and as large to the picture on a whole 4K screen as in a window: the game's own damage grows so
TEST(exp_digits_grow_with_the_picture) {
    CHECK(std::fabs(expdigits::unitOf(617, 100) - 1) < 1e-5f);
    for (const int high : {480, 1080, 1440, 2160})
        CHECK(std::fabs(expdigits::unitOf(high, 100) / float(high) - expdigits::unitOf(617, 100) / 617) < 1e-6f);
    CHECK(std::fabs(expdigits::unitOf(2160, 150) - 1.5f * expdigits::unitOf(2160, 100)) < 1e-4f);
    CHECK(expdigits::unitOf(0, 100) == 0 && expdigits::unitOf(-5, 100) == 0);
}

TEST(exp_digits_a_row_of_them) {
    const std::vector<Placed> row = expdigits::row(1234, false, 500, 200, 32, dots());
    CHECK_EQ(spelt(row), std::string("+1234E"));
    const int left = row.front().x, right = row.back().x + row.back().w;
    CHECK(std::abs((left + right) / 2 - 500) <= 1);  // in the middle of its place
    const float dot = 32.0f / expdigits::kDigitDots, rim = expdigits::kRimDots * dot;
    const auto bare = [&](const std::vector<Placed>& all, size_t i) {  // from the glyph before it, no rims
        return float(all[i].x - (all[i - 1].x + all[i - 1].w)) + 2 * rim;
    };
    for (size_t i = 1; i < row.size(); ++i) CHECK(bare(row, i) > -1.5f && bare(row, i) < 2.5f);  // side by side
    for (const Placed& p : row) {
        CHECK(float(p.y) >= 200 - 16 - rim - 1 && float(p.y + p.h) <= 200 + 16 + rim + 1);
        const std::array<int, 2> box = expdigits::sizeOf(p.glyph, 32, dots());
        CHECK(p.w == box[0] && p.h == box[1]);
    }
    CHECK(float(row.back().y + row.back().h) - 0.8f * rim > 200 + 12);  // the word at the digits' foot
    CHECK_EQ(spelt(expdigits::row(7, true, 0, 0, 20, dots())), std::string("+7J"));
    CHECK(expdigits::row(0, false, 0, 0, 20, dots()).empty());
    // from five figures on by threes: a wider gap before the third from the end
    const std::vector<Placed> many = expdigits::row(1234567, false, 500, 200, 32, dots());
    CHECK_EQ(spelt(many), std::string("+1234567E"));
    CHECK(bare(many, 2) > 4 && bare(many, 5) > 4 && bare(many, 3) < 1 && bare(many, 4) < 1 && bare(many, 6) < 1);
}

// it goes up as one: whatever part of a pixel its place falls on
TEST(exp_digits_a_row_goes_up_as_one) {
    const std::vector<Placed> was = expdigits::row(980, true, 300, 200, 23, dots());
    for (float y = 199.9f; y > 190; y -= 0.37f) {
        const std::vector<Placed> now = expdigits::row(980, true, 300, y, 23, dots());
        CHECK_EQ(now.size(), was.size());
        for (size_t i = 0; i < now.size() && i < was.size(); ++i)
            CHECK(now[i].x == was[i].x && now[i].y - was[i].y == now[0].y - was[0].y);
    }
}

TEST(exp_digits_fall_into_their_place_and_rise) {
    CHECK(heal(false, 0).opacity == 0 && heal(false, -kWait).opacity == 0 && heal(true, -40, true).opacity == 0);
    const Moment first = heal(false, 30), stands = heal(false, 400);
    const Moment rises = heal(false, 1000), last = heal(false, 1750);
    CHECK(first.high > 1.8f * stands.high && first.opacity > 0.5f);  // large, falling
    CHECK(heal(false, 240).high < stands.high);                      // a little too deep
    CHECK(stands.opacity == 1 && stands.y == heal(false, 490).y && stands.y < 0 && stands.y > -10);  // on its place
    CHECK(rises.y < stands.y && rises.high == stands.high && rises.opacity == 1);
    CHECK(last.y < rises.y && last.opacity > 0 && last.opacity < 0.2f);
    CHECK(heal(false, 1810).opacity == 0);
    // the job's: after it, smaller, under it; the two rise as one
    CHECK(heal(true, 100).opacity == 0 && heal(true, 200).opacity == 1);
    CHECK(heal(true, 600).high < heal(false, 600).high && heal(true, 600).y > heal(false, 600).y + 12);
    CHECK(std::fabs((heal(true, 1500).y - heal(true, 700).y) - (heal(false, 1500).y - heal(false, 700).y)) < 0.01f);
    CHECK(heal(true, kGone).opacity == 0);
    // alone: in the first one's place, at once, as large
    CHECK(heal(true, 400, true).y == stands.y && heal(true, 400, true).high == stands.high);
    CHECK(heal(true, 30, true).opacity == first.opacity);
    CHECK(expdigits::kLifeMs <= expgain::kKeptMs);
}

TEST(exp_digits_fly_off_as_damage) {
    const auto fly = [](bool job, float ms) { return expdigits::at(ExpGainLook::Damage, job, false, kWait + ms); };
    CHECK(fly(false, 400).x > 15 && fly(true, 600).x < -15);          // apart
    CHECK(fly(false, 700).y < fly(false, 100).y);                     // up
    CHECK(fly(false, 1500).y > fly(false, 700).y);                    // and down
    const float falls = fly(false, 40).high / fly(false, 900).high;
    CHECK(falls > 1.5f && falls < 1.75f);  // smaller as they go, and no such giant that it hides the place
    CHECK(fly(false, 900).opacity == 1 && fly(false, 1750).opacity == 0);
    CHECK(fly(true, 150).opacity == 0 && fly(false, -40).opacity == 0);
    CHECK(fly(true, kGone).opacity == 0);
    CHECK(expdigits::at(ExpGainLook::Words, false, false, 300).opacity == 0);  // the line's own way: core/exp_gain
}

// 3.0.29-beta.74 (the owner 2.01.2027, of the page's three looks: «2. В»): they stand as a heal's, then fly down into
// the experience's bar, smaller and paler as they go
TEST(exp_digits_fly_into_the_bar) {
    const auto fly = [](bool job, float ms, bool alone = false) {
        return expdigits::at(ExpGainLook::Bar, job, alone, kWait + ms);
    };
    CHECK(fly(false, -40).opacity == 0 && fly(false, 30).high == heal(false, 30).high);
    for (const bool job : {false, true}) {
        const Moment stands = fly(job, 490), there = heal(job, 490);
        CHECK(stands.across == 0 && stands.down == 0 && stands.opacity == 1);
        CHECK(stands.y == there.y && stands.high == there.high);  // where a heal's stand
    }
    CHECK(fly(false, 740).across == 0 && fly(false, 740).opacity == 1);  // 3.0.29-beta.76: three quarters of a second
    const Moment off = fly(false, 950), on = fly(false, 1150), last = fly(false, 1345);
    CHECK(off.across > 0.15f && off.across < 0.35f && off.down < off.across);  // aside first, then down
    CHECK(on.across > off.across && on.down > off.down && last.across > 0.99f && last.down > 0.98f);
    CHECK(off.high > on.high && on.high > last.high);
    CHECK(std::fabs(last.high / expdigits::restHigh(false, false) - 0.35f) < 0.01f);
    CHECK(off.opacity > on.opacity && std::fabs(last.opacity - 0.3f) < 0.02f);
    CHECK(fly(false, 1351).opacity == 0);
    // the job's after it, alone at once; each one gone the moment it comes in
    CHECK(fly(true, 1351).opacity > 0 && fly(true, 1471).opacity == 0 && fly(true, 1351, true).opacity == 0);
    CHECK_EQ(expdigits::landsMs(false, false), expdigits::kWaitMs + 1350);
    CHECK_EQ(expdigits::landsMs(true, false), expdigits::kWaitMs + 1470);
    CHECK_EQ(expdigits::landsMs(true, true), expdigits::kWaitMs + 1350);
    CHECK(heal(false, 1150).across == 0 && heal(false, 1150).down == 0);
}

// 3.0.29-beta.76: a kill's two numbers on the screen - neither over the other, whatever they say
TEST(exp_digits_two_numbers_of_a_kill) {
    struct Box {
        float x0, y0, x1, y1;
    };
    const float unit = 3.5f;
    const auto boxOf = [&](const expdigits::Number& n) {  // the digits with their own rims
        const std::vector<Placed> row = expdigits::row(n.value, n.job, n.x, n.y, n.high, dots());
        const float grown = (expdigits::kRimDots - 1) * n.high / expdigits::kDigitDots;
        return Box{float(row.front().x) + grown, n.y - n.high / 2, float(row.back().x + row.back().w) - grown,
                   n.y + n.high / 2};
    };
    const std::pair<long long, long long> gains[] = {{7, 3}, {1250, 340}, {84379, 1200400}, {12, 8900}};
    for (const ExpGainLook look : {ExpGainLook::Heal, ExpGainLook::Damage, ExpGainLook::Bar})
        for (const auto& [base, job] : gains) {
            int both = 0;
            for (int ms = 0; ms < 2600; ms += 20) {
                const auto n = expdigits::numbers(look, base, job, float(ms), 1000, 800, unit, dots());
                CHECK(n[0].value == base && !n[0].job && n[1].value == job && n[1].job);
                for (const expdigits::Number& one : n) {
                    const Moment m = expdigits::at(look, one.job, false, float(ms));
                    CHECK(one.opacity == m.opacity && std::fabs(one.high - m.high * unit) < 0.01f);
                    CHECK(one.across == m.across && one.down == m.down && one.restX == 1000);
                    CHECK(std::fabs(one.rest - unit * expdigits::restHigh(one.job, false)) < 0.01f);
                    CHECK(one.opacity <= 0 || one.since >= 0);
                }
                if (n[0].opacity <= 0 || n[1].opacity <= 0 || n[1].since < 0.3f) continue;  // both down and apart
                const Box a = boxOf(n[0]), b = boxOf(n[1]);
                CHECK(a.x1 <= b.x0 || b.x1 <= a.x0 || a.y1 <= b.y0 + 1 || b.y1 <= a.y0 + 1);
                ++both;
            }
            CHECK(both > 20);
        }
    // as damage: the job's comes up well under the character's - a light behind each - before they go aside
    const auto two = expdigits::numbers(ExpGainLook::Damage, 1250, 340, 500, 1000, 800, unit, dots());
    CHECK(two[1].opacity == 1 && two[1].y - two[0].y > 1.3f * unit * expdigits::restHigh(false, false));
    // one alone: on its own way, in the first one's place
    for (const bool job : {false, true}) {
        const auto n =
            expdigits::numbers(ExpGainLook::Damage, job ? 0 : 500, job ? 500 : 0, 700, 1000, 800, unit, dots());
        const expdigits::Number &is = n[job ? 1 : 0], &none = n[job ? 0 : 1];
        CHECK(none.value == 0 && none.opacity == 0 && none.since < 0);
        const Moment m = expdigits::at(ExpGainLook::Damage, job, true, 700);
        CHECK(std::fabs(is.x - (1000 + m.x * unit)) < 0.01f && std::fabs(is.y - (800 + m.y * unit)) < 0.01f);
        CHECK(is.restY < 800 && std::fabs(is.rest - unit * expdigits::restHigh(false, false)) < 0.01f);
    }
}

// ... the bars wait for them: nothing of it there from the packet on, all of it once they came in, with a flash
TEST(exp_digits_the_bars_wait_for_the_numbers) {
    expgain::Tracker t;
    t.hit(7, 10600);
    uint64_t shown = 0;
    CHECK(t.died(7, &shown));
    t.gained(false, 250, 10000), t.gained(true, 40, 10000);
    expdigits::Bars b = expdigits::bars(t, 10001);
    CHECK(b.base == 250 && b.job == 40 && b.baseLit == 0 && b.jobLit == 0);  // its kill looked for
    t.killedAt(expgain::Place{}, 10010, shown);
    t.step(10020);
    b = expdigits::bars(t, 10020);
    CHECK(t.floaters().empty() && b.base == 250 && b.job == 40);  // the game has not shown the death yet
    t.step(10600);
    CHECK(t.floaters().size() == 1 && t.waiting().base == 0);
    const uint64_t in = 10600 + expdigits::landsMs(false, false), jobIn = 10600 + expdigits::landsMs(true, false);
    b = expdigits::bars(t, in - 1);
    CHECK(b.base == 250 && b.baseLit == 0);
    b = expdigits::bars(t, in);
    CHECK(b.base == 250 && b.baseLit == 1 && b.job == 40 && b.jobLit == 0);  // the job's is not in yet
    b = expdigits::bars(t, in + 100);
    CHECK(b.base > 50 && b.base < 100 && b.baseLit > 0.8f && b.baseLit < 0.9f);  // grows, quick first
    b = expdigits::bars(t, in + 300);
    CHECK(b.base == 0 && b.baseLit > 0.5f);
    b = expdigits::bars(t, jobIn + 690);
    CHECK(b.base == 0 && b.job == 0 && b.baseLit == 0 && b.jobLit > 0);
    t.step(jobIn + 701);
    CHECK_EQ(t.floaters().size(), size_t(1));  // kept until the last flash is out
    b = expdigits::bars(t, jobIn + 701);
    CHECK(b.base == 0 && b.job == 0 && b.baseLit == 0 && b.jobLit == 0);
    // two kills one after the other: each in its own time
    for (const uint32_t id : {8u, 9u}) {
        const uint64_t at = 20000 + (id - 8) * 500;
        t.hit(id, at);
        t.died(id);
        t.killedAt(expgain::Place{}, at, at);
        t.gained(false, 100, at);
        t.step(at);
    }
    CHECK_EQ(t.floaters().size(), size_t(2));
    CHECK(expdigits::bars(t, 20600).base == 200);
    CHECK(expdigits::bars(t, 20000 + expdigits::landsMs(false, true) + 300).base == 100);
    // the job's alone comes in as early as the character's own does
    t.hit(10, 30000), t.died(10);
    t.killedAt(expgain::Place{}, 30000, 30000);
    t.gained(true, 60, 30000);
    t.step(30000);
    b = expdigits::bars(t, 30000 + expdigits::landsMs(true, true));
    CHECK(b.job == 60 && b.jobLit == 1 && b.base == 0 && b.baseLit == 0);
    // with no kill of the character's - the party's share, a quest's: there at once, no flash
    expgain::Tracker party;
    party.gained(false, 100, 5000);
    CHECK(expdigits::bars(party, 5100).base == 100);
    party.step(5000 + expgain::kGainWaitMs);
    b = expdigits::bars(party, 5000 + expgain::kGainWaitMs);
    CHECK(b.base == 0 && b.baseLit == 0 && party.label().base == 100);
}

// the number stays by the place as the camera goes on
TEST(exp_gain_a_place_in_the_world) {
    const camera::Projection p = camera::projectionFor(1097, 617);
    float view[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 400};  // straight on, 400 away
    const float feet[3] = {10, -4, 0};
    float x = 0, y = 0;
    const expgain::Place at = expgain::placeOf(feet, 600, 250, view, p);
    CHECK(at.world && expgain::seenAt(at, view, p, x, y));
    CHECK(std::fabs(x - 600) < 0.01f && std::fabs(y - 250) < 0.01f);
    view[9] += 5;  // the camera goes on
    float moved = 0, same = 0;
    CHECK(expgain::seenAt(at, view, p, moved, same));
    CHECK(std::fabs(moved - 600) > 5 && std::fabs(same - 250) < 0.01f);
    view[9] -= 5, view[11] = 200;  // twice as near: twice as far over the feet
    const expgain::Place again = expgain::placeOf(feet, 0, 0, view, p);
    CHECK(expgain::seenAt(at, view, p, x, y));
    CHECK(std::fabs((y + again.dy) - 2 * at.dy) < 0.5f);
    view[11] = -50;  // behind the eye
    CHECK(!expgain::seenAt(at, view, p, x, y));
    expgain::Place screen;  // its feet not known: where it was
    screen.x = 33, screen.y = 44;
    CHECK(expgain::seenAt(screen, view, p, x, y) && x == 33 && y == 44);
}

TEST(exp_gain_look_is_a_choice) {
    const Config d = parseConfig("");
    CHECK(d.expGainLook == ExpGainLook::Damage);  // the owner 2.01.2027: «поставь по умолчанию в настройках как урон»
    for (const ExpGainLook v : {ExpGainLook::Words, ExpGainLook::Heal, ExpGainLook::Damage, ExpGainLook::Bar}) {
        const Config c = parseConfig(std::string("[interface]\nexp_gain_look = ") + expGainLookToken(v) + "\n");
        CHECK(c.expGainLook == v);
        CHECK(classicLook(c).expGainLook == ExpGainLook::Words);
        CHECK_EQ(liveUpdate(d, c).applied.size(), size_t(v == ExpGainLook::Damage ? 0 : 1));
    }
}

// 3.0.29-beta.76 (the same day: «сделай возможность выбора режимов отображения, с фоном, по умолчанию сделай сияния с
// лучами»): what stands behind them, and their size
TEST(exp_gain_back_is_a_choice) {
    const Config d = parseConfig("");
    CHECK(d.expGainBack == ExpGainBack::Rays && d.expGainSize == 100);
    const std::pair<const char*, ExpGainBack> all[] = {{"none", ExpGainBack::None},
                                                       {"stars", ExpGainBack::Stars},
                                                       {"star", ExpGainBack::Star},
                                                       {"rays", ExpGainBack::Rays},
                                                       {"ribbon", ExpGainBack::Ribbon}};
    for (const auto& [token, v] : all) {
        const Config c = parseConfig(std::string("[interface]\nexp_gain_back = ") + token + "\n");
        CHECK(c.expGainBack == v);
        CHECK_EQ(std::string(expGainBackToken(v)), std::string(token));
        CHECK(classicLook(c).expGainBack == ExpGainBack::None);
        CHECK_EQ(liveUpdate(d, c).applied.size(), size_t(v == ExpGainBack::Rays ? 0 : 1));
    }
    CHECK_EQ(parseConfig("[interface]\nexp_gain_size = 500\n").expGainSize, 200);
    CHECK_EQ(parseConfig("[interface]\nexp_gain_size = 10\n").expGainSize, 50);
    CHECK_EQ(liveUpdate(d, parseConfig("[interface]\nexp_gain_size = 150\n")).applied.size(), size_t(1));
}

// 3.0.29-beta.78 (seen live: +27 and +77 one upon the other): two kills' numbers as near as the room says lie one upon
// another for most of the time; further apart than that each can be read
TEST(exp_digits_the_room_two_of_them_need) {
    const expdigits::Dots dots = expglyphs::dots();
    const auto lies = [&](ExpGainLook look, long long base, long long job, float dx, float dy, float unit) {
        int over = 0, seen = 0;
        for (float ms = float(expdigits::kWaitMs); ms < float(expdigits::kLifeMs); ms += 50) {
            const auto a = expdigits::numbers(look, base, job, ms, 0, 0, unit, dots);
            const auto b = expdigits::numbers(look, base, job, ms, dx, dy, unit, dots);
            bool is = false, any = false;
            for (const expdigits::Number& p : a)
                for (const expdigits::Number& q : b) {
                    if (p.value <= 0 || q.value <= 0 || std::min(p.opacity, q.opacity) < 0.3f) continue;
                    if (p.across > 0.15f || q.across > 0.15f) continue;  // on its way to the bar
                    any = true;
                    const float high = 0.84f * (p.high + q.high) / 2, wide = (p.wide * p.high / p.rest +
                                                                              q.wide * q.high / q.rest) / 2;
                    const float w = wide - std::fabs(p.x - q.x), h = high - std::fabs(p.y - q.y);
                    is |= w > 0.15f * wide && h > 0.25f * high;
                }
            seen += any, over += is;
        }
        return float(over) / float(std::max(1, seen));
    };
    const long long values[][2] = {{5, 1}, {27, 15}, {777, 444}, {12345, 9876}, {1234567, 987654}, {777, 0}, {0, 44}};
    for (const ExpGainLook look : {ExpGainLook::Damage, ExpGainLook::Heal, ExpGainLook::Bar})
        for (const auto& v : values)
            for (const float unit : {1.0f, 3.5f}) {
                const expgain::Room room = expdigits::roomOf(look, v[0], v[1], unit, dots);
                CHECK(room.across > 20 * unit && room.down > 10 * unit);
                CHECK(lies(look, v[0], v[1], room.across * 0.7f, 0, unit) > 0.8f);
                CHECK(lies(look, v[0], v[1], 0, room.down * 0.7f, unit) > 0.5f);
                CHECK(lies(look, v[0], v[1], 0, room.down, unit) < 0.25f);
                // those that fly aside cross half-way at most
                CHECK(lies(look, v[0], v[1], room.across, 0, unit) < (look == ExpGainLook::Damage ? 0.55f : 0.25f));
            }
    const expgain::Room small = expdigits::roomOf(ExpGainLook::Damage, 5, 1, 1, dots);
    const expgain::Room wide = expdigits::roomOf(ExpGainLook::Damage, 1234567, 5, 1, dots);
    CHECK(wide.across > 2 * small.across && wide.down == small.down);
    CHECK(expdigits::roomOf(ExpGainLook::Heal, 5, 1, 1, dots).down > small.down);  // two lines
}
