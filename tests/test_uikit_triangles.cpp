// 3.0.29-beta.76: <ua-mesh> - triangles a part makes anew each frame (uikit/triangles), colours alone or from a picture
#include <RmlUi/Core.h>

#include <string>

#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/triangles.hpp"

using namespace uagfx;

namespace {

uaui::Triangles square(float x, float y, float side, uint32_t argb) {
    uaui::Triangles t;
    for (const int i : {0, 1, 2, 3})
        t.points.push_back({x + (i & 1 ? side : 0), y + (i & 2 ? side : 0), argb, float(i & 1), float(i >> 1)});
    t.indices = {0, 1, 2, 1, 3, 2};
    return t;
}

}  // namespace

TEST(uikit_triangles_from_the_element_s_corner) {
    Rml::ElementDocument* doc = rmlhost::load(
        "<rml><body style=\"width: 300px; height: 300px;\"><ua-mesh id=\"m\" style=\"position: absolute; left: 10px; "
        "top: 20px;\"></ua-mesh><p id=\"p\"></p></body></rml>",
        {});
    CHECK(doc != nullptr);
    if (!doc) return;
    Rml::Element* m = doc->GetElementById("m");
    const int others = rmlhost::frame().drawn;  // the other tests' windows
    const size_t theirs = rmlhost::quads().size();
    const auto shown = [&](const std::string& source, uaui::Triangles t) {
        uikit::showTriangles(m, source, t);
        rmlhost::Work w = rmlhost::frame();
        w.drawn -= others;
        return w;
    };
    rmlhost::Work w = shown("", square(5, 6, 40, 0xFF204060));
    CHECK(w.compiled == 1 && w.drawn == 1 && rmlhost::quads().size() == theirs + 1);
    if (rmlhost::quads().size() == theirs + 1) {
        const rmlhost::Quad q = rmlhost::quads().back();
        CHECK(q.x0 == 15 && q.y0 == 26 && q.x1 == 55 && q.y1 == 66);  // its box of no size bounds nothing
        CHECK_EQ(q.rgba, 0x204060FFu);
    }
    w = shown("", square(5, 6, 40, 0xFF204060));  // said again: nothing made, the window keeps its picture
    CHECK(w.compiled == 0 && w.drawn == 1 && doc->WasStill());
    w = shown("", square(6, 6, 40, 0xFF204060));
    CHECK(w.compiled == 1 && !doc->WasStill());
    w = shown("live:9:1", square(6, 6, 40, 0xFFFFFFFF));  // from a picture: asked for once
    CHECK(w.compiled == 1 && !doc->WasStill());
    shown("live:9:1", square(7, 6, 40, 0xFFFFFFFF));
    CHECK_EQ(rmlhost::textureLoads("live:9:1"), 1);
    shown("live:9:2", square(7, 6, 40, 0xFFFFFFFF));  // another one, the same triangles
    CHECK(rmlhost::textureLoads("live:9:2") == 1 && !doc->WasStill());
    w = shown("live:9:2", {});  // none left
    CHECK(w.drawn == 0 && !doc->WasStill());
    uaui::Triangles t = square(0, 0, 9, 0xFFFFFFFF);
    uikit::showTriangles(doc->GetElementById("p"), "", t);  // not such an element, none at all: left as they are
    uikit::showTriangles(nullptr, "", t);
    CHECK_EQ(t.points.size(), size_t(4));
    rmlhost::close(doc);
}

TEST(uikit_triangles_see_through_as_their_window) {
    Rml::ElementDocument* doc = rmlhost::load(
        "<rml><body style=\"width: 300px; height: 300px; opacity: 0.5;\"><ua-mesh id=\"m\"></ua-mesh></body></rml>",
        {});
    CHECK(doc != nullptr);
    if (!doc) return;
    const size_t theirs = (rmlhost::frame(), rmlhost::quads().size());
    uaui::Triangles t = square(0, 0, 9, 0xFF804020);
    uikit::showTriangles(doc->GetElementById("m"), "", t);
    rmlhost::frame();
    CHECK(rmlhost::quads().size() == theirs + 1 && rmlhost::quads().back().rgba == 0x40201080u);
    rmlhost::close(doc);
}
