#include <string>
#include <vector>

#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/fills.hpp"

using namespace uagfx;

namespace {

struct Row {
    float x = 0, y = 0, w = 0, h = 0;
    Rml::String bg;
};

const char* kRows = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head><body class="sh">
<div class="a" data-for="b : rows"><div class="paint" data-style-left="b.x + 'px'" data-style-top="b.y + 'px'"
  data-style-width="b.w + 'px'" data-style-height="b.h + 'px'" data-style-background-color="b.bg"></div></div>
</body></rml>)RML";
const char* kOne = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head><body class="sh">
<ua-fills class="a" data-attr-boxes="fills"></ua-fills></body></rml>)RML";

// the bars over a few monsters: a dark frame and what is left of their HP, at places between the pixels
std::vector<uikit::Fill> bars(float moved) {
    std::vector<uikit::Fill> out;
    for (int i = 0; i < 12; ++i) {
        const float x = 31.37f * float(i) + moved, y = 100.25f + 17.5f * float(i % 5) + moved * 0.4f;
        out.push_back({x - 1.5f, y - 1.5f, 63.0f, 9.0f, 0x000000B4u});
        out.push_back({x, y, 60.0f * float(i) / 12.0f, 6.0f, 0x22CC44FFu - uint32_t(i) * 0x0A000000u % 0x22000000u});
    }
    return out;
}

}  // namespace

TEST(uikit_fills_their_string_and_back) {
    const std::vector<uikit::Rect> r = uikit::fillsOf(uikit::fillsText(
        {{10.4f, 20.6f, 5.2f, 3.0f, 0x112233FFu}, {-3.5f, 0.5f, 2.0f, 2.0f, 0xFF0000F0u}, {7, 7, 0.3f, 4, 0xFFFFFFFFu},
         {7, 7, 4, 4, 0xFFFFFF00u}}));
    CHECK_EQ(r.size(), size_t(2));  // one no pixel wide and one wholly clear are not there
    if (r.size() != 2) return;
    CHECK(r[0].x == 10 && r[0].y == 21 && r[0].w == 6 && r[0].h == 3 && r[0].rgba == 0x112233FFu);
    CHECK(r[1].x == -3 && r[1].y == 1 && r[1].w == 2 && r[1].h == 2 && r[1].rgba == 0xFF0000F0u);
    CHECK(uikit::fillsText({}).empty() && uikit::fillsOf("").empty());
    CHECK_EQ(uikit::fillsOf("1 2 3 4 ff;5 6 7").size(), size_t(1));  // cut short: what reads
    CHECK(uikit::fillsOf("one two").empty());
}

// 3.0.29-beta.62: a box shaded from its top to its foot (the HP bars under the characters)
TEST(uikit_fills_shaded_ones) {
    const Rml::String text = uikit::fillsText({{1, 2, 30, 7, 0xA6FFACFFu, 0x0F9A20FFu, true},
                                               {1, 2, 30, 7, 0x112233FFu, 0x112233FFu, true},
                                               {4, 5, 6, 7, 0x112233FFu, 0x99999999u},  // not shaded: one colour
                                               {4, 5, 6, 7, 0x00000000u, 0x000000FFu, true}});
    const std::vector<uikit::Rect> r = uikit::fillsOf(text);
    CHECK_EQ(r.size(), size_t(4));
    if (r.size() != 4) return;
    CHECK(r[0].rgba == 0xA6FFACFFu && r[0].foot == 0x0F9A20FFu && r[0].w == 30);
    CHECK(r[1].foot == r[1].rgba && r[2].foot == 0x112233FFu);
    CHECK(r[3].rgba == 0 && r[3].foot == 0xFFu);
    CHECK_EQ(uikit::fillsOf("1 2 3 4 ff:aa;1 2 3 4 ff:").size(), size_t(1));  // cut short
    std::string error;
    Rml::String fills = text;
    Rml::ElementDocument* d =
        rmlhost::load(kOne, [&](Rml::DataModelConstructor& m) { m.Bind("fills", &fills); }, 0, 0, &error);
    CHECK_EQ(error, std::string());
    if (!d) return;
    rmlhost::frame();
    const std::vector<rmlhost::Quad>& q = rmlhost::quads();
    CHECK_EQ(q.size(), size_t(4));
    if (q.size() == 4) {
        CHECK(q[0].rgba == 0xA6FFACFFu && q[0].foot == 0x0F9A20FFu);
        CHECK(q[2].rgba == 0x112233FFu && q[2].foot == 0x112233FFu);
    }
    rmlhost::close(d);
}

// R-YEHSBF: each bar was two elements of a data-for - evaluated, laid out and made into geometries of their own a frame
TEST(uikit_fills_drawn_as_the_rows_were) {
    std::vector<Row> rows;
    Rml::String fills;
    Rml::DataModelHandle rowsModel, fillsModel;
    const auto say = [&](float moved) {
        const std::vector<uikit::Fill> in = bars(moved);
        rows.clear();
        for (const uikit::Fill& f : in) {
            char c[16];
            std::snprintf(c, sizeof c, "#%08x", unsigned(f.rgba));
            rows.push_back(Row{f.x, f.y, f.w, f.h, c});
        }
        fills = uikit::fillsText(in);
    };
    say(0);
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(kRows, [&](Rml::DataModelConstructor& m) {
        if (auto b = m.RegisterStruct<Row>()) {
            b.RegisterMember("x", &Row::x), b.RegisterMember("y", &Row::y);
            b.RegisterMember("w", &Row::w), b.RegisterMember("h", &Row::h), b.RegisterMember("bg", &Row::bg);
        }
        m.RegisterArray<std::vector<Row>>();
        m.Bind("rows", &rows);
        rowsModel = m.GetModelHandle();
    }, 0, 0, &error);
    CHECK_EQ(error, std::string());
    if (!d) return;
    std::vector<std::vector<rmlhost::Quad>> were;
    int made = 0;
    for (const float moved : {0.0f, 0.3f, 1.7f, 40.55f}) {
        say(moved);
        rowsModel.DirtyVariable("rows");
        made = rmlhost::frame().compiled;
        were.push_back(rmlhost::quads());
    }
    rmlhost::close(d);
    CHECK(were[0].size() == 23 && made > 5);  // twelve frames, eleven with something left
    d = rmlhost::load(kOne, [&](Rml::DataModelConstructor& m) {
        m.Bind("fills", &fills);
        fillsModel = m.GetModelHandle();
    }, 0, 0, &error);
    CHECK_EQ(error, std::string());
    if (!d) return;
    size_t i = 0;
    for (const float moved : {0.0f, 0.3f, 1.7f, 40.55f}) {
        say(moved);
        fillsModel.DirtyVariable("fills");
        const rmlhost::Work w = rmlhost::frame();
        CHECK(rmlhost::quads() == were[i++]);
        CHECK(w.compiled == 1 && w.drawn == 1 && w.measured == 0);
    }
    fillsModel.DirtyVariable("fills");  // said again the same: nothing made anew
    const rmlhost::Work same = rmlhost::frame();
    CHECK(same.compiled == 0 && same.moved == 0 && same.drawn == 1);
    fills.clear();
    fillsModel.DirtyVariable("fills");
    const rmlhost::Work none = rmlhost::frame();
    CHECK(none.drawn == 0 && rmlhost::quads().empty());
    rmlhost::close(d);
}
