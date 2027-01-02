// The experience along the screen's bottom edge (core/exp_strip): 3.0.11-beta.236 two thin lines; 3.0.29-beta.78 (the
// owner 2.01.2027: «такая маленькая что вообще не понятно что там, не информативно») with words, in one row or in two
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/exp_strip.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "plex_face.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

charblock::Data fighter() {
    charblock::Data d;
    d.baseLevel = 47, d.jobLevel = 33;
    d.baseExp = 0.5f, d.baseNow = 5000, d.baseNext = 10000;
    d.jobExp = 0.02f, d.jobNow = 20, d.jobNext = 1000;
    return d;
}

charblock::Texts textsOf(settings::Lang l) {
    using T = settings::Text;
    charblock::Texts t;
    t.decimal = l == settings::Lang::En ? '.' : ',';
    t.expMax = settings::tr(l, T::CharExpMax);
    t.hour = settings::tr(l, T::CharHour), t.minute = settings::tr(l, T::CharMinute);
    t.toNext = settings::tr(l, T::CharToNext);
    t.toLevel = settings::tr(l, T::CharToLevel);
    return t;
}

// the strip on a picture of a player's: its pixels, `k` of them to one of the game's
expstrip::Strip on(ExpBarsLook look, const charblock::Data& d, int w, int h, float k, int percent = 100) {
    return expstrip::stripOf(look, d, w, expstrip::scaleOf(look, uistyle::partScale(k), float(h) / k, percent));
}

}  // namespace

// 3.0.29-beta.74: a kill's experience flies into the strip - its bar without it until then, the place it flies to
TEST(exp_strip_two_thin_lines) {
    const charblock::Data d = fighter();
    const expstrip::Strip s = expstrip::stripOf(ExpBarsLook::Thin, d, 1920, 1.75f);  // 14 px, its bars 4.375 px
    CHECK(!s.words && s.height == 14 && s.bars.size() == 2);
    CHECK(s.bars[0].fill == 0.5f && s.bars[1].fill == 0.02f && !s.bars[0].job && s.bars[1].job);
    const expstrip::Spot base = expstrip::endOf(s, false, 1920, 1080), job = expstrip::endOf(s, true, 1920, 1080);
    CHECK(base.x == 960 && std::fabs(base.y - (1066 + 1.75f + 4.375f / 2)) < 0.01f);
    CHECK(std::fabs(job.y - base.y - 1.75f - 4.375f) < 0.01f && job.y < 1080);
    CHECK(job.x > 40);  // a number whole on the screen at both edges
    charblock::Data last = d;
    last.baseNext = 0, last.baseExp = 0;  // the last level: whole, and told so
    const expstrip::Strip end = expstrip::stripOf(ExpBarsLook::Thin, last, 1920, 1.75f);
    CHECK(end.bars.size() == 2 && end.bars[0].last && end.bars[0].fill == 1 && !end.bars[1].last);
    CHECK(expstrip::endOf(end, false, 1920, 1080).x < 1880);
}

TEST(exp_strip_waits_for_what_flies_to_it) {
    charblock::Data d = fighter();
    charblock::withhold(d, 250, 15);
    CHECK(std::fabs(d.baseExp - 0.475f) < 1e-5f && std::fabs(d.jobExp - 0.005f) < 1e-5f);
    CHECK(d.baseNow == 4750 && d.jobNow == 5);
    charblock::withhold(d, 0, 900);  // a new level meanwhile: never less than nothing
    CHECK(d.jobExp == 0 && d.jobNow == 0 && d.baseNow == 4750);
    charblock::Data last = fighter();
    last.baseNext = 0;
    charblock::withhold(last, 250, 0);
    CHECK(last.baseExp == 0.5f && last.baseNow == 5000);
    charblock::Data unknown = fighter();
    unknown.baseNow = -1;
    charblock::withhold(unknown, 250, 0);
    CHECK(unknown.baseNow == -1);
}

TEST(exp_strip_with_words_in_one_row_and_in_two) {
    const charblock::Data d = fighter();
    const expstrip::Strip row = expstrip::stripOf(ExpBarsLook::Row, d, 1921, 2);
    CHECK(row.words && row.bars.size() == 2);
    const expstrip::Bar &a = row.bars[0], &b = row.bars[1];
    CHECK(a.x == 0 && a.y == b.y && a.h == b.h && a.h == 34 && a.y > 0);  // side by side
    CHECK(b.x == a.w + 4 && b.x + b.w == 1921 && std::fabs(a.w - b.w) <= 1);
    CHECK(row.height == int(a.y + a.h) + int(a.y));  // as much under them as over
    const expstrip::Strip two = expstrip::stripOf(ExpBarsLook::Two, d, 1921, 2);
    CHECK(two.bars.size() == 2 && two.bars[0].w == 1921 && two.bars[1].w == 1921 && two.bars[1].x == 0);
    CHECK(two.bars[1].y >= two.bars[0].y + two.bars[0].h + 2 && two.height >= int(two.bars[1].y + two.bars[1].h) + 2);
    CHECK(two.height > row.height && two.height < 2 * row.height);
    // the job's ends within its own bar
    CHECK(std::fabs(expstrip::endOf(row, true, 1921, 1080).x - (b.x + 0.02f * b.w)) < 0.01f);
    CHECK(std::fabs(expstrip::endOf(row, false, 1921, 1080).x - 0.5f * a.w) < 0.01f);
    CHECK(expstrip::endOf(row, false, 1921, 1080).y == float(1080 - row.height) + a.y + a.h / 2);

    // one at its last level says nothing: the other is as wide as the screen, in one row, and takes its numbers
    charblock::Data last = d;
    last.jobNext = 0;
    for (const ExpBarsLook look : {ExpBarsLook::Row, ExpBarsLook::Two}) {
        const expstrip::Strip s = expstrip::stripOf(look, last, 1921, 2);
        CHECK(s.bars.size() == 1 && !s.bars[0].job && s.bars[0].w == 1921 && s.height == row.height);
        CHECK(expstrip::endOf(s, true, 1921, 1080).y == expstrip::endOf(s, false, 1921, 1080).y);
    }
    charblock::Data unknown = d;
    unknown.baseExp = -1;
    CHECK(expstrip::stripOf(ExpBarsLook::Row, unknown, 1921, 2).bars.size() == 1);
}

// As large on a whole 4K screen as in a window half as high - the owner's 2194 x 1234 points at Windows' 175 %
TEST(exp_strip_as_large_on_every_screen) {
    const charblock::Data d = fighter();
    struct Screen {
        int w, h;
        float k;
    };
    for (const Screen& s : {Screen{3840, 2160, 1.75f}, Screen{1920, 1080, 1.75f}, Screen{1920, 1080, 1.0f},
                            Screen{2560, 1440, 1.0f}, Screen{1600, 863, 1.143f}, Screen{1024, 768, 1.0f}}) {
        const expstrip::Strip row = on(ExpBarsLook::Row, d, s.w, s.h, s.k);
        const float share = float(row.height) / float(s.h);
        CHECK(share > 0.018f && share < 0.036f);
        CHECK(expstrip::kWord * row.scale >= 13);  // never less than can be read
        CHECK(on(ExpBarsLook::Row, d, s.w, s.h, s.k, 160).height > row.height);
        CHECK(on(ExpBarsLook::Row, d, s.w, s.h, s.k, 70).height < row.height);
        CHECK(row.height > 2 * on(ExpBarsLook::Thin, d, s.w, s.h, s.k).height);
    }
    CHECK(expstrip::scaleOf(ExpBarsLook::Thin, 1.75f, 1234, 100) == 1.75f);  // the thin one as it was
    CHECK(expstrip::scaleOf(ExpBarsLook::Row, 1, 600, 5) == expstrip::scaleOf(ExpBarsLook::Row, 1, 600, 70));
    CHECK(expstrip::scaleOf(ExpBarsLook::Row, 1, 5000, 100) == 1.6f);  // on a screen however tall
}

// 3.0.26-beta.35 (the MCP check 15.12 04:24: the strip's tip over the chat's whisper name field): the tip's band is the
// strip and a little over it, but a window over that band is the window's - the chat's line docked on the strip had
// its lowest 12 px in the band (the desktop: 1344 high, the scale 2 - the strip 16 px, the band from 1316, the line
// to 1328)
TEST(exp_strip_pointed_in_its_band_not_where_a_window_lies) {
    const charblock::Data d = fighter();
    const expstrip::Strip thin = expstrip::stripOf(ExpBarsLook::Thin, d, 1920, 2);
    CHECK(thin.height == 16);
    CHECK(expstrip::pointed(thin, 500, 1340, 1344, false) >= 0);  // on the strip
    CHECK(expstrip::pointed(thin, 500, 1316, 1344, false) == 0);  // the band's top row
    CHECK(expstrip::pointed(thin, 500, 1315, 1344, false) < 0);   // over the band
    CHECK(expstrip::pointed(thin, 500, 1320, 1344, true) < 0);    // the chat's line there
    CHECK(expstrip::pointed(thin, 500, 1340, 1344, true) < 0);    // a window over the strip itself
    const expstrip::Strip row = expstrip::stripOf(ExpBarsLook::Row, d, 1920, 2);
    const float top = float(1344 - row.height);
    CHECK(expstrip::pointed(row, 500, top + 10, 1344, false) == 0);
    CHECK(expstrip::pointed(row, 1500, top + 10, 1344, false) == 1);
    CHECK(expstrip::pointed(row, 1500, 1343, 1344, false) == 1 && expstrip::pointed(row, 0, 1343, 1344, false) == 0);
    CHECK(expstrip::pointed(row, 1500, top - 8, 1344, false) < 0);  // the panels stand there
    const expstrip::Strip two = expstrip::stripOf(ExpBarsLook::Two, d, 1920, 2);
    CHECK(expstrip::pointed(two, 1500, float(1344 - two.height) + 10, 1344, false) == 0);
    CHECK(expstrip::pointed(two, 1500, 1340, 1344, false) == 1);
    CHECK(expstrip::pointed(expstrip::Strip{}, 5, 1343, 1344, false) < 0);
}

TEST(exp_strip_what_a_bar_says) {
    charblock::Data d = fighter();
    d.basePerHour = 2500;
    d.gainBase = 27;
    const charblock::Texts t = textsOf(settings::Lang::Uk);
    charblock::ExpWords w = charblock::expWords(d, t, false);
    CHECK(w.name == "Base" && w.level == "47" && w.pct == "50,0\xC2\xA0%" && w.gain.empty());
    CHECK(w.numbers == "5\xC2\xA0" "000 / 10\xC2\xA0" "000");
    CHECK(w.toLevel == "До 48 рівня: 5\xC2\xA0" "000" && w.time == "~2 год");
    d.gainShown = 0.5f;
    CHECK(charblock::expWords(d, t, false).gain == "+27 (0,27\xC2\xA0%)");
    CHECK(charblock::expWords(d, t, true).gain.empty());
    w = charblock::expWords(d, t, true);
    CHECK(w.name == "Job" && w.level == "33" && w.time.empty() && w.toLevel == "До 34 рівня: 980");
    CHECK(!w.tip.empty());
    d.jobNext = 0;
    w = charblock::expWords(d, t, true);
    CHECK(w.pct == t.expMax && w.numbers.empty() && w.toLevel.empty());
    // 3.0.29-beta.79 (seen in the game: «+2 (0.00 %)», «To level 48: 65 461 · ~> 999 h»): a tiny gain, a slow pace
    d = fighter();
    d.baseNow = 4431, d.baseNext = 69892, d.basePerHour = 34;
    d.gainBase = 2, d.gainShown = 1;
    w = charblock::expWords(d, t, false);
    CHECK(w.gain == "+2" && w.time.empty() && w.toLevel == "До 48 рівня: 65\xC2\xA0" "461");
}

// The words have room in their bar, none upon another, from a window 800 wide to a 4K screen, with the longest numbers
// the game has, in each language. What has none is left out: first the numbers, then the time; the level, its per cent
// stay
TEST(exp_strip_the_words_have_room) {
    charblock::Data d = fighter();
    d.basePerHour = 3000000, d.jobPerHour = 90000;
    d.gainBase = 1234567, d.gainJob = 98765;
    struct Screen {
        int w, h;
        float k;
    };
    size_t whole = 0, short_ = 0;
    for (const settings::Lang l : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru}) {
        const charblock::Texts t = textsOf(l);
        for (const bool large : {false, true})
            for (const float shown : {0.0f, 1.0f})
                for (const ExpBarsLook look : {ExpBarsLook::Row, ExpBarsLook::Two})
                    for (const int percent : {70, 100, 160})
                        for (const Screen& sc : {Screen{3840, 2160, 1.75f}, Screen{1920, 1080, 1.75f},
                                                 Screen{1920, 1080, 1}, Screen{1024, 768, 1}, Screen{800, 600, 1}}) {
                            d.gainShown = shown;
                            d.baseLevel = large ? 98 : 47, d.jobLevel = large ? 69 : 33;
                            d.baseNow = large ? 161234567 : 5000, d.baseNext = large ? 343210000 : 10000;
                            d.jobNow = large ? 134567890 : 20, d.jobNext = large ? 208045432 : 1000;
                            d.baseExp = float(double(d.baseNow) / double(d.baseNext));
                            d.jobExp = float(double(d.jobNow) / double(d.jobNext));
                            const expstrip::Strip s = on(look, d, sc.w, sc.h, sc.k, percent);
                            for (const expstrip::Bar& b : s.bars) {
                                const charblock::ExpWords e = charblock::expWords(d, t, b.job);
                                const expstrip::Words w = expstrip::wordsIn(b.w, e, s.scale, plexface::width);
                                CHECK(!w.level.text.empty() && !w.pct.text.empty());
                                if (!w.numbers.text.empty()) CHECK(!w.left.text.empty());  // it goes first
                                w.left.text.size() > e.toLevel.size() ? ++whole : ++short_;
                                float from = 9 * s.scale;
                                const expstrip::Word* const all[] = {&w.level, &w.pct, &w.gain, &w.numbers, &w.left};
                                for (const expstrip::Word* one : all) {
                                    if (one->text.empty()) continue;
                                    const float px = one == &w.pct ? expstrip::kBig : expstrip::kWord;
                                    CHECK(one->x >= from);
                                    from = one->x + plexface::width(one->text, px * s.scale, true) + 6 * s.scale;
                                }
                                CHECK(from <= b.w);
                            }
                        }
    }
    CHECK(whole > short_);  // mostly all of it is there
    const charblock::ExpWords e = charblock::expWords(fighter(), textsOf(settings::Lang::Uk), false);
    const expstrip::Words wide = expstrip::wordsIn(900, e, 1, plexface::width);
    CHECK(std::fabs(wide.numbers.x + plexface::width(e.numbers, 13, true) / 2 - 450) < 0.5f);  // in the middle
    CHECK(std::fabs(wide.left.x + plexface::width(wide.left.text, 13, true) - 890) < 0.5f);   // at the right end
    const expstrip::Words narrow = expstrip::wordsIn(120, e, 1, plexface::width);
    CHECK(narrow.numbers.text.empty() && narrow.left.text.empty() && !narrow.pct.text.empty());
}
