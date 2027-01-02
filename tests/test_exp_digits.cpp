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
#include "test.hpp"

using namespace uagfx;
using expdigits::Moment;
using expdigits::Placed;

namespace {

// the client's file's sizes (이팩트\숫자.spr), then the signs' own
expdigits::Dots dots() {
    expdigits::Dots d{{{8, 11}, {6, 11}, {8, 11}}};
    for (size_t g = 3; g < 10; ++g) d[g] = {10, 13};
    for (int g = expdigits::kPlus; g < expdigits::kGlyphs; ++g) {
        const spritefile::Image s = expdigits::sign(g);
        d[size_t(g)] = {s.w, s.h};
    }
    return d;
}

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

TEST(exp_digits_made_as_large_as_shown) {
    const spritefile::Image big = expdigits::enlarged(expdigits::sign(expdigits::kPlus));
    CHECK(big.w == 80 && big.h == 80);
    const spritefile::Image gold = expdigits::coloured(big, expdigits::kGold, 25, 25);
    CHECK(gold.w == 25 && gold.h == 25);
    const uint32_t middle = gold.argb[12 * 25 + 12];
    CHECK(middle >> 24 == 255 && (middle >> 16 & 255) > 220 && (middle & 255) < 90);  // gold, not white
    CHECK(gold.argb[0] >> 24 == 0);
    for (const uint32_t c : gold.argb) CHECK((c >> 16 & 255) <= (c >> 24) && (c & 255) <= (c >> 24));  // premultiplied
    CHECK(expdigits::enlarged(spritefile::Image{}).w == 0);
}

TEST(exp_digits_a_row_of_them) {
    const std::vector<Placed> row = expdigits::row(1234, false, 500, 200, 32, dots());
    CHECK_EQ(spelt(row), std::string("+1234E"));
    const int left = row.front().x, right = row.back().x + row.back().w;
    CHECK(std::abs((left + right) / 2 - 500) <= 1);  // in the middle of its place
    for (size_t i = 1; i < row.size(); ++i) {
        const int gap = row[i].x - (row[i - 1].x + row[i - 1].w);
        CHECK(gap >= -3 && gap <= 2);  // their rims over each other, as the game's digits stand
    }
    for (const Placed& p : row) CHECK(p.y >= 200 - 17 && p.y + p.h <= 200 + 17);
    CHECK(row.back().y + row.back().h > 200 + 12);  // the word at the digits' foot
    CHECK_EQ(spelt(expdigits::row(7, true, 0, 0, 20, dots())), std::string("+7J"));
    CHECK(expdigits::row(0, false, 0, 0, 20, dots()).empty());
    // from five figures on by threes: a wider gap before the third from the end
    const std::vector<Placed> many = expdigits::row(1234567, false, 500, 200, 32, dots());
    CHECK_EQ(spelt(many), std::string("+1234567E"));
    const auto gap = [&](size_t i) { return many[i].x - (many[i - 1].x + many[i - 1].w); };
    CHECK(gap(2) >= 3 && gap(5) >= 3 && gap(3) <= 0 && gap(4) <= 0 && gap(6) <= 0);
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
    CHECK(first.high > 2 * stands.high && first.opacity > 0.5f);  // large, falling
    CHECK(heal(false, 240).high < stands.high);                   // a little too deep
    CHECK(stands.opacity == 1 && stands.y == heal(false, 490).y && stands.y < -10);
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
    CHECK(fly(false, 40).high > 1.8f * fly(false, 900).high);         // smaller as they go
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
    const Moment off = fly(false, 700), on = fly(false, 900), last = fly(false, 1095);
    CHECK(off.across > 0.15f && off.across < 0.35f && off.down < off.across);  // aside first, then down
    CHECK(on.across > off.across && on.down > off.down && last.across > 0.99f && last.down > 0.98f);
    CHECK(off.high > on.high && on.high > last.high);
    CHECK(std::fabs(last.high / expdigits::restHigh(false, false) - 0.35f) < 0.01f);
    CHECK(off.opacity > on.opacity && std::fabs(last.opacity - 0.3f) < 0.02f);
    CHECK(fly(false, 1101).opacity == 0);
    // the job's after it, alone at once; each one gone the moment it comes in
    CHECK(fly(true, 1101).opacity > 0 && fly(true, 1221).opacity == 0 && fly(true, 1101, true).opacity == 0);
    CHECK_EQ(expdigits::landsMs(false, false), expdigits::kWaitMs + 1100);
    CHECK_EQ(expdigits::landsMs(true, false), expdigits::kWaitMs + 1220);
    CHECK_EQ(expdigits::landsMs(true, true), expdigits::kWaitMs + 1100);
    CHECK(heal(false, 900).across == 0 && heal(false, 900).down == 0);
}

// ... the bars wait for them: nothing of it there from the packet on, all of it once they came in, with a flash
TEST(exp_digits_the_bars_wait_for_the_numbers) {
    expgain::Tracker t;
    t.experience(1, 1000, 0), t.experience(2, 500, 0);
    t.hit(7, 10600);
    uint64_t shown = 0;
    CHECK(t.died(7, &shown));
    t.experience(1, 1250, 10000), t.experience(2, 540, 10000);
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
        t.experience(1, 1250 + (id - 7) * 100, at);
        t.step(at);
    }
    CHECK_EQ(t.floaters().size(), size_t(2));
    CHECK(expdigits::bars(t, 20600).base == 200);
    CHECK(expdigits::bars(t, 20000 + expdigits::landsMs(false, true) + 300).base == 100);
    // the job's alone comes in as early as the character's own does
    t.hit(10, 30000), t.died(10);
    t.killedAt(expgain::Place{}, 30000, 30000);
    t.experience(2, 600, 30000);
    t.step(30000);
    b = expdigits::bars(t, 30000 + expdigits::landsMs(true, true));
    CHECK(b.job == 60 && b.jobLit == 1 && b.base == 0 && b.baseLit == 0);
    // with no kill of the character's - the party's share, a quest's: there at once, no flash
    expgain::Tracker party;
    party.experience(1, 1000, 0);
    party.experience(1, 1100, 5000);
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
    CHECK(d.expGainLook == ExpGainLook::Bar);  // the owner 2.01.2027: «2. В»
    for (const ExpGainLook v : {ExpGainLook::Words, ExpGainLook::Heal, ExpGainLook::Damage, ExpGainLook::Bar}) {
        const Config c = parseConfig(std::string("[interface]\nexp_gain_look = ") + expGainLookToken(v) + "\n");
        CHECK(c.expGainLook == v);
        CHECK(classicLook(c).expGainLook == ExpGainLook::Words);
        CHECK_EQ(liveUpdate(d, c).applied.size(), size_t(v == ExpGainLook::Bar ? 0 : 1));
    }
}
