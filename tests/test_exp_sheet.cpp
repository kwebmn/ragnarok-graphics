// 3.0.29-beta.76: core/exp_sheet - the one picture a kill's experience is drawn from: whole before a monster can die, a
// glyph a frame; a number at rest pixel for pixel
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

#include "core/exp_sheet.hpp"
#include "exp_glyphs.hpp"
#include "test.hpp"

using namespace uagfx;
using expdigits::Number;
using expsheet::Sheet;

namespace {

spritefile::Image crit() {  // as large as the client's star, all red
    spritefile::Image s;
    s.w = 70, s.h = 60;
    s.argb.assign(70 * 60, 0xFFED6447u);
    s.argb[0] = 0;
    return s;
}

int made(Sheet& s, float unit, bool stars) {  // ... in so many frames; -1 never
    for (int i = 1; i < 100; ++i)
        if (s.make(unit, stars)) return i;
    return -1;
}

Number number(long long value, bool job, bool alone, float unit, float times) {
    Number n;
    n.value = value, n.job = job, n.x = 700, n.y = 400, n.opacity = 1;
    n.rest = expdigits::restHigh(job, alone) * unit, n.high = n.rest * times;
    return n;
}

struct Quad {
    float w, h;              // on the screen
    float x0, y0, x1, y1;    // in the picture, its pixels
};
std::vector<Quad> quads(const Sheet& s, const Number& n) {
    uaui::Triangles t;
    s.draw(t, n);
    std::vector<Quad> out;
    const float w = float(s.picture().width), h = float(s.picture().height);
    for (size_t i = 0; i + 3 < t.points.size(); i += 4) {
        const uaui::Point &a = t.points[i], &b = t.points[i + 3];
        out.push_back({b.x - a.x, b.y - a.y, a.u * w, a.v * h, b.u * w, b.v * h});
    }
    return out;
}

bool whole(float v) { return std::fabs(v - std::round(v)) < 0.01f; }

}  // namespace

TEST(exp_sheet_made_a_glyph_a_frame) {
    Sheet s;
    CHECK(!s.make(1, false) && !s.whole());  // nothing given yet
    s.give(expglyphs::images(), crit());
    const int frames = made(s, 1.75f, true);
    CHECK(frames > 10 && frames < 40 && s.whole());
    CHECK(s.picture().width <= 2048 && s.picture().height > 50);
    for (const uint32_t c : s.picture().px) {  // premultiplied
        const uint32_t a = c >> 24;
        CHECK((c >> 16 & 255) <= a && (c >> 8 & 255) <= a && (c & 255) <= a);
    }
    const unsigned serial = s.picture().serial;
    s.picture().changed.clear();
    CHECK(s.make(1.75f, true) && s.picture().serial == serial && s.picture().changed.empty());  // nothing more to do
    CHECK(!s.make(3.5f, true) && !s.whole());  // another window: all of it anew, and no number drawn till then
    uaui::Triangles t;
    s.draw(t, number(12, false, false, 3.5f, 1));
    CHECK(t.points.empty());
    CHECK(made(s, 3.5f, true) > 0 && s.picture().serial != serial);
    CHECK(!s.make(3.5f, false));  // the stars no longer asked for
    CHECK(made(s, 3.5f, false) > 0);
    CHECK(!s.make(0.1f, false) && made(s, 0.1f, false) == -1);  // no picture to draw on
}

TEST(exp_sheet_a_number_at_rest_pixel_for_pixel) {
    for (const float unit : {0.8f, 1.75f, 3.5f, 7.0f}) {
        Sheet s;
        s.give(expglyphs::images(), {});
        CHECK(made(s, unit, false) > 0);
        for (const auto& [job, alone] : {std::pair(false, false), std::pair(true, false), std::pair(true, true)}) {
            const std::vector<Quad> q = quads(s, number(1234567890, job, alone, unit, 1));
            CHECK_EQ(q.size(), size_t(12));
            for (const Quad& one : q) {
                CHECK(whole(one.x0) && whole(one.y0) && whole(one.x1) && whole(one.y1));
                CHECK(std::fabs(one.x1 - one.x0 - one.w) < 0.02f && std::fabs(one.y1 - one.y0 - one.h) < 0.02f);
            }
        }
        // falling, and small on its way: from a picture about as large - neither stretched soft nor thinned out
        for (const float times : {1.9f, 1.6f, 1.3f, 1.1f, 0.9f, 0.7f, 0.5f, 0.35f})
            for (const Quad& one : quads(s, number(1234567890, true, false, unit, times))) {
                const float ratio = one.w / (one.x1 - one.x0);
                CHECK(ratio > 0.45f && ratio < 1.45f);
            }
    }
}

TEST(exp_sheet_no_glyph_lies_in_another) {
    Sheet s;
    s.give(expglyphs::images(), crit());
    CHECK(made(s, 3.5f, true) > 0);
    std::set<std::tuple<int, int, int, int>> all;
    for (const bool job : {false, true})
        for (const bool alone : {false, true})
            for (const float times : {1.9f, 1.0f, 0.35f})
                for (const Quad& q : quads(s, number(1234567890, job, alone, 3.5f, times)))
                    all.insert({int(q.x0 + 0.5f), int(q.y0 + 0.5f), int(q.x1 + 0.5f), int(q.y1 + 0.5f)});
    const auto in = [](float part, int of) { return int(part * float(of) + 0.5f); };
    const int w = s.picture().width, h = s.picture().height;
    for (const expback::Star& star : s.stars())
        all.insert({in(star.u0, w), in(star.v0, h), in(star.u1, w), in(star.v1, h)});
    CHECK(all.size() > 60);
    for (auto a = all.begin(); a != all.end(); ++a) {
        const auto& [ax0, ay0, ax1, ay1] = *a;
        CHECK(ax0 >= 1 && ay0 >= 1 && ax1 < w && ay1 < h);
        for (auto b = std::next(a); b != all.end(); ++b) {
            const auto& [bx0, by0, bx1, by1] = *b;
            CHECK(ax1 < bx0 || bx1 < ax0 || ay1 < by0 || by1 < ay0);  // an empty pixel between them
        }
    }
}

TEST(exp_sheet_the_stars_when_asked_for) {
    Sheet s;
    s.give(expglyphs::images(), crit());
    CHECK(made(s, 1.75f, false) > 0 && s.stars()[0].u1 == 0 && s.stars()[1].u1 == 0);
    CHECK(made(s, 1.75f, true) > 0);
    const auto stars = s.stars();
    const float w = float(s.picture().width), h = float(s.picture().height);
    for (const bool job : {false, true}) {
        const expback::Star& star = stars[job ? 1 : 0];
        CHECK(star.u1 > star.u0 && star.v1 > star.v0);
        const int x = int((star.u0 + star.u1) / 2 * w), y = int((star.v0 + star.v1) / 2 * h);
        const uint32_t c = s.picture().px[size_t(y) * size_t(s.picture().width) + size_t(x)];
        const int r = int(c >> 16 & 255), b = int(c & 255);
        CHECK(c >> 24 == 255 && (job ? b > r + 60 : r > b + 60));  // amber the character's, blue the job's
    }
    Sheet none;  // the client's star not read: the digits all the same
    none.give(expglyphs::images(), {});
    CHECK(made(none, 1.75f, true) > 0 && none.stars()[0].u1 == 0);
}
