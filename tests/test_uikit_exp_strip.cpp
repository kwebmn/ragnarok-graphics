// 3.0.29-beta.78: the experience along the screen's foot as RmlUi lays it out (uikit/exp_strip_live) - its words in
// their bars, none upon another, in each language; the thin lines without words, the last gain's label over them
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/settings/strings.hpp"
#include "plex_face.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/exp_strip_live.hpp"

using namespace uagfx;
namespace expbar = uagfx::uikit::expbar;

namespace {

expbar::Shown shownOf(ExpBarsLook look, int width, float scale, settings::Lang l) {
    using T = settings::Text;
    charblock::Data d;
    d.baseLevel = 98, d.jobLevel = 69;
    d.baseNow = 61234567, d.baseNext = 99999998, d.baseExp = 0.612f, d.basePerHour = 3000000;
    d.jobNow = 21456, d.jobNext = 33221, d.jobExp = 0.645f, d.jobPerHour = 9000;
    d.gainBase = 12345, d.gainJob = 987, d.gainShown = 0.75f;
    charblock::Texts t;
    t.expMax = settings::tr(l, T::CharExpMax);
    t.hour = settings::tr(l, T::CharHour), t.minute = settings::tr(l, T::CharMinute);
    t.toNext = settings::tr(l, T::CharToNext);
    expbar::Shown s;
    s.strip = expstrip::stripOf(look, d, width, scale);
    s.words = {charblock::expWords(d, t, false), charblock::expWords(d, t, true)};
    s.label = "+12 345 Base (0,01 %)";
    s.gain = d.gainShown;
    return s;
}

struct Box {
    float x0, y0, x1, y1;
};
Box boxOf(Rml::Element* e) {
    const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
    return {at.x, at.y, at.x + size.x, at.y + size.y};
}

std::vector<Rml::Element*> all(Rml::Element* from, const char* selector) {
    Rml::ElementList found;
    from->QuerySelectorAll(found, selector);
    std::vector<Rml::Element*> seen;
    for (Rml::Element* e : found)
        if (e->IsVisible(true)) seen.push_back(e);
    return seen;
}

struct Screen {  // the strip at the foot of a screen so large
    expbar::Model m;
    Rml::ElementDocument* doc = nullptr;
    Screen(const expbar::Shown& s, int width) : m(expbar::modelOf(s, width, plexface::width)) {
        rmlhost::context()->SetDensityIndependentPixelRatio(s.strip.scale);
        std::string err;
        const auto bind = [&](Rml::DataModelConstructor& c) { expbar::bind(c, m); };
        doc = rmlhost::load(expbar::rml(), bind, 0, 1080 - m.h, &err);
        CHECK(doc && err.empty());
    }
    ~Screen() {
        if (doc) rmlhost::close(doc);
        rmlhost::context()->SetDensityIndependentPixelRatio(1);
    }
};

}  // namespace

TEST(uikit_exp_strip_the_words_in_their_bars) {
    rmlhost::plex(true);
    for (const settings::Lang l : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru})
        for (const ExpBarsLook look : {ExpBarsLook::Row, ExpBarsLook::Two})
            for (const float scale : {1.0f, 1.75f}) {
                Screen s(shownOf(look, 1920, scale, l), 1920);
                if (!s.doc) return;
                const std::vector<Rml::Element*> bars = all(s.doc, ".bar");
                CHECK_EQ(bars.size(), size_t(2));
                Rml::Element* band = all(s.doc, ".band")[0];
                CHECK(boxOf(band).y1 == 1080 && boxOf(band).x1 == 1920 && band->IsClassSet("words"));
                CHECK_EQ(all(bars[0], ".lv")[0]->GetInnerRML(), std::string("Base 98"));
                CHECK_EQ(all(bars[1], ".lv")[0]->GetInnerRML(), std::string("Job 69"));
                size_t words = 0;
                for (Rml::Element* bar : bars) {
                    const Box b = boxOf(bar);
                    CHECK(b.y0 > 1080 - s.m.sh && b.y1 < 1080 && all(bar, ".tick").size() == 9);
                    float from = b.x0 + 4;
                    for (const char* kind : {".lv", ".pc", ".gn", ".nu", ".lf"})  // from left to right
                        for (Rml::Element* w : all(bar, kind)) {
                            const Box at = boxOf(w);
                            CHECK(at.x0 > from && at.x1 < b.x1 && at.y0 >= b.y0 - 0.5f && at.y1 <= b.y1 + 0.5f);
                            CHECK(at.x1 - at.x0 > 5);
                            from = at.x1;
                            ++words;
                        }
                }
                CHECK(words >= (look == ExpBarsLook::Two || scale == 1 ? 10u : 8u));  // all of them where there is room
                CHECK(all(s.doc, ".gain").empty() && all(s.doc, ".flash").empty());
                CHECK(std::fabs(all(bars[0], ".gn")[0]->GetProperty<float>("opacity") - 0.75f) < 0.01f);
                s.m.base.lit = 0.5f, s.m.job.gop = 0.25f;  // the fades alone
                rmlhost::update();
                CHECK_EQ(all(s.doc, ".flash").size(), size_t(1));
                CHECK(std::fabs(all(bars[1], ".gn")[0]->GetProperty<float>("opacity") - 0.25f) < 0.01f);
            }
    rmlhost::plex(false);
}

TEST(uikit_exp_strip_the_thin_lines_and_a_last_level) {
    {
        expbar::Shown thin = shownOf(ExpBarsLook::Thin, 1920, 1.75f, settings::Lang::Uk);
        thin.lit = {0, 0.5f}, thin.strip.bars[0].last = true;
        Screen s(thin, 1920);
        if (!s.doc) return;
        CHECK(all(s.doc, ".w").empty() && all(s.doc, ".bar").size() == 2);
        CHECK(!all(s.doc, ".band")[0]->IsClassSet("words"));
        CHECK(all(all(s.doc, ".bar")[0], ".flash").empty() && all(all(s.doc, ".bar")[1], ".flash").size() == 1);
        CHECK(all(all(s.doc, ".bar")[0], ".fill.last").size() == 1 && all(s.doc, ".last").size() == 1);
        CHECK_EQ(all(s.doc, ".gain").size(), size_t(1));
        const Box label = boxOf(all(s.doc, ".gain")[0]), band = boxOf(all(s.doc, ".band")[0]);
        CHECK(label.y1 <= band.y0 && label.y0 >= 1080 - s.m.h && label.x1 <= 1920 && band.y1 - band.y0 == 14);
        s.m.gainOn = false;
        rmlhost::update();
        CHECK(all(s.doc, ".gain").empty());
    }
    expbar::Shown last = shownOf(ExpBarsLook::Row, 1920, 1, settings::Lang::Uk);
    charblock::Data d;
    d.baseNext = 1000, d.baseNow = 10, d.baseExp = 0.01f;  // the job's at its last level
    last.strip = expstrip::stripOf(ExpBarsLook::Row, d, 1920, 1);
    Screen s(last, 1920);
    if (!s.doc) return;
    const std::vector<Rml::Element*> bars = all(s.doc, ".bar");
    CHECK(bars.size() == 1 && boxOf(bars[0]).x0 == 0 && boxOf(bars[0]).x1 == 1920);
}
