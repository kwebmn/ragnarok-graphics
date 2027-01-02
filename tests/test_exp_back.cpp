// 3.0.29-beta.76 (the owner 2.01.2027: «цифры с опытом ... как-то поярче, может с фоном какимто как у крита», «сделай
// возможность выбора режимов отображения, с фоном, по умолчанию сделай сияния с лучами»): core/exp_back - what stands
// behind a kill's experience, [interface] exp_gain_back
#include <algorithm>
#include <cmath>

#include "core/exp_back.hpp"
#include "exp_glyphs.hpp"
#include "test.hpp"

using namespace uagfx;
using expdigits::Number;

namespace {

const ExpGainBack kBacks[] = {ExpGainBack::Stars, ExpGainBack::Star, ExpGainBack::Rays, ExpGainBack::Ribbon};
const ExpGainLook kLooks[] = {ExpGainLook::Heal, ExpGainLook::Damage, ExpGainLook::Bar};
const std::array<expback::Star, 2> kStars{{{0.1f, 0.2f, 0.3f, 0.4f}, {0.5f, 0.6f, 0.7f, 0.8f}}};

struct Drawn {
    uaui::Triangles plain, pictured;
};

std::array<Number, 2> at(ExpGainLook look, float ms, long long base = 1250, long long job = 340) {
    return expdigits::numbers(look, base, job, float(expdigits::kWaitMs) + ms, 1000, 800, 3.5f, expglyphs::dots());
}

Drawn behind(ExpGainBack back, ExpGainLook look, const std::array<Number, 2>& now, float dim = 1,
             const std::array<expback::Star, 2>& stars = kStars) {
    Drawn d;
    expback::behind(back, look, now, dim, stars, d.plain, d.pictured);
    return d;
}

struct Bounds {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
};
Bounds boundsOf(const uaui::Triangles& t, size_t from = 0, size_t to = size_t(-1)) {
    Bounds b;
    for (size_t i = from; i < std::min(to, t.points.size()); ++i) {
        b.x0 = std::min(b.x0, t.points[i].x), b.x1 = std::max(b.x1, t.points[i].x);
        b.y0 = std::min(b.y0, t.points[i].y), b.y1 = std::max(b.y1, t.points[i].y);
    }
    return b;
}

int alphaMost(const uaui::Triangles& t) {
    int most = 0;
    for (const uaui::Point& p : t.points) most = std::max(most, int(p.argb >> 24));
    return most;
}

}  // namespace

TEST(exp_back_bursts_stands_and_is_out_before_its_number) {
    for (const ExpGainLook look : kLooks) {
        const float from = look == ExpGainLook::Damage ? 0.05f : 0.17f;
        CHECK(expback::burst(look, from - 0.01f).bright == 0 && expback::burst(look, -1).bright == 0);
        CHECK(expback::burst(look, from + 0.01f).size < 0.6f);          // small at first
        CHECK(expback::burst(look, from + 0.11f).size > 1.1f);          // a little too large
        const expback::Burst stands = expback::burst(look, from + 0.25f);
        CHECK(std::fabs(stands.size - 1) < 0.01f && stands.bright == 1);
        bool out = false;
        for (float s = from; s < 2; s += 0.01f) {
            const expback::Burst b = expback::burst(look, s);
            CHECK(b.bright >= 0 && b.bright <= 1 && b.size < 1.3f);
            const float number = expdigits::at(look, false, false, float(expdigits::kWaitMs) + 1000 * s).opacity;
            if (number <= 0) CHECK(b.bright <= 0);  // nothing is left behind where no number is
            out = out || (s > 0.5f && b.bright <= 0);
        }
        CHECK(out);
    }
}

TEST(exp_back_every_look_s_triangles_are_sound) {
    for (const ExpGainBack back : kBacks)
        for (const ExpGainLook look : kLooks) {
            int seen = 0;
            for (float ms = -50; ms < 2000; ms += 25) {
                const Drawn d = behind(back, look, at(look, ms));
                const bool star = back == ExpGainBack::Stars || back == ExpGainBack::Star;
                CHECK((star ? d.plain : d.pictured).points.empty());  // the card's two lots: each its own
                for (const uaui::Triangles* t : {&d.plain, &d.pictured}) {
                    CHECK(t->indices.size() % 3 == 0);
                    for (const int i : t->indices) CHECK(i >= 0 && size_t(i) < t->points.size());
                    for (const uaui::Point& p : t->points) {
                        CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::fabs(p.x - 1000) < 900 &&
                              std::fabs(p.y - 800) < 700);
                        const uint32_t a = p.argb >> 24;  // premultiplied
                        CHECK((p.argb >> 16 & 255) <= a && (p.argb >> 8 & 255) <= a && (p.argb & 255) <= a);
                    }
                    seen += !t->indices.empty();
                }
            }
            CHECK(seen > 15);  // about half a second and more
        }
}

TEST(exp_back_nothing_when_there_is_nothing_to_stand_behind) {
    const auto none = [](const Drawn& d) { return d.plain.points.empty() && d.pictured.points.empty(); };
    const std::array<Number, 2> now = at(ExpGainLook::Heal, 500);
    CHECK(none(behind(ExpGainBack::None, ExpGainLook::Heal, now)));
    for (const ExpGainBack back : kBacks) {
        CHECK(!none(behind(back, ExpGainLook::Heal, now)));
        CHECK(none(behind(back, ExpGainLook::Words, now)));
        CHECK(none(behind(back, ExpGainLook::Heal, now, 0)));      // another kill's over it
        CHECK(none(behind(back, ExpGainLook::Heal, at(ExpGainLook::Heal, -10))));
        CHECK(none(behind(back, ExpGainLook::Heal, at(ExpGainLook::Heal, 500, 0, 0))));
    }
    for (const ExpGainBack back : {ExpGainBack::Stars, ExpGainBack::Star})  // the client's star not read
        CHECK(none(behind(back, ExpGainLook::Heal, now, 1, {})));
}

TEST(exp_back_one_for_both_or_one_each) {
    const std::array<Number, 2> now = at(ExpGainLook::Heal, 500);
    CHECK_EQ(behind(ExpGainBack::Star, ExpGainLook::Heal, now).pictured.points.size(), size_t(4));
    const uaui::Triangles two = behind(ExpGainBack::Stars, ExpGainLook::Heal, now).pictured;
    CHECK_EQ(two.points.size(), size_t(8));
    if (two.points.size() == 8) CHECK(two.points[0].u == kStars[0].u0 && two.points[4].u == kStars[1].u0);
    // the job's alone: its own star, either way
    for (const ExpGainBack back : {ExpGainBack::Stars, ExpGainBack::Star}) {
        const uaui::Triangles one = behind(back, ExpGainLook::Heal, at(ExpGainLook::Heal, 500, 0, 340)).pictured;
        CHECK_EQ(one.points.size(), size_t(4));
        if (one.points.size() == 4) CHECK(one.points[0].u == kStars[1].u0 && one.points[3].v == kStars[1].v1);
    }
    // a light each: as many points again; the ribbon one band for both where they stand, one each as they fly
    const auto points = [](ExpGainBack back, ExpGainLook look, const std::array<Number, 2>& n) {
        return behind(back, look, n).plain.points.size();
    };
    const size_t alone = points(ExpGainBack::Rays, ExpGainLook::Heal, at(ExpGainLook::Heal, 500, 9, 0));
    CHECK(alone > 100);
    CHECK_EQ(points(ExpGainBack::Rays, ExpGainLook::Heal, now), 2 * alone);
    const size_t band = points(ExpGainBack::Ribbon, ExpGainLook::Heal, now);
    CHECK_EQ(points(ExpGainBack::Ribbon, ExpGainLook::Damage, at(ExpGainLook::Damage, 500)), 2 * band);
}

// it goes where its number goes, and reaches past it on both sides
TEST(exp_back_stands_behind_its_number) {
    for (const ExpGainLook look : kLooks)
        for (const float ms : {450.0f, 600.0f}) {
            for (const bool job : {false, true}) {
                const std::array<Number, 2> now = at(look, ms, job ? 0 : 1250, job ? 340 : 0);
                const Number& n = now[job ? 1 : 0];
                for (const ExpGainBack back : {ExpGainBack::Stars, ExpGainBack::Rays, ExpGainBack::Ribbon}) {
                    const Drawn d = behind(back, look, now);
                    const Bounds b = boundsOf(back == ExpGainBack::Stars ? d.pictured : d.plain);
                    CHECK(std::fabs((b.x0 + b.x1) / 2 - n.x) < 0.15f * n.wide);
                    CHECK(std::fabs((b.y0 + b.y1) / 2 - n.y) < 0.35f * n.rest);
                    CHECK(b.x0 < n.x - n.wide / 2 && b.x1 > n.x + n.wide / 2);
                    CHECK(b.y0 < n.y - 0.6f * n.rest && b.y1 > n.y + 0.6f * n.rest);
                    CHECK(alphaMost(back == ExpGainBack::Stars ? d.pictured : d.plain) > 200);  // bright
                }
            }
        }
    // one star for two that fly apart stays where the monster fell, and is out as they are
    const auto star = [](float ms) {
        return behind(ExpGainBack::Star, ExpGainLook::Damage, at(ExpGainLook::Damage, ms)).pictured;
    };
    const Bounds b = boundsOf(star(250));
    CHECK(std::fabs((b.x0 + b.x1) / 2 - 1000) < 2 && alphaMost(star(250)) == 255);
    CHECK(star(560).points.empty());
}

// several monsters fall at once: the lights do not pile up, the newest stands whole
TEST(exp_back_kills_one_upon_another) {
    using expback::Place;
    const float apart = 100;
    std::vector<Place> all{{500, 500, 1}};
    CHECK(expback::dimmed(all, 0, apart) == 1);
    all = {{500, 500, 1}, {540, 520, 1}};  // at once
    CHECK(expback::dimmed(all, 0, apart) == 0 && expback::dimmed(all, 1, apart) == 1);
    all = {{500, 500, 0.5f}, {540, 520, 0}};  // the second comes half a second later: the first goes out softly
    CHECK(expback::dimmed(all, 0, apart) == 1);
    all[1].since = 0.075f, all[0].since = 0.575f;
    CHECK(std::fabs(expback::dimmed(all, 0, apart) - 0.5f) < 0.01f && expback::dimmed(all, 1, apart) == 1);
    all[1].since = 0.2f, all[0].since = 0.7f;
    CHECK(expback::dimmed(all, 0, apart) == 0);
    all[1].since = -0.1f;  // not in sight yet
    CHECK(expback::dimmed(all, 0, apart) == 1);
    all = {{500, 500, 1}, {601, 500, 1}};  // further off: both
    CHECK(expback::dimmed(all, 0, apart) == 1 && expback::dimmed(all, 1, apart) == 1);
}
