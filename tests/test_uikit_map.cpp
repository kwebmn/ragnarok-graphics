// 3.0.29-beta.45 (the code audit's task 7): <ua-map> - a map's square drawn by the card (uikit/map_square): what
// changed alone is given to the library again, and a window whose map stands still keeps its picture
#include <RmlUi/Core.h>

#include <string>

#include "core/minimap_draw.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/map_square.hpp"

using namespace uagfx;

namespace {

Rml::ElementDocument* page(const std::string& style = "") {
    return rmlhost::load("<rml><body style=\"width: 300px; height: 300px; " + style +
                             "\"><ua-map id=\"m\" style=\"position: absolute; left: 10px; top: 20px; width: 220px; "
                             "height: 220px;\"></ua-map><p id=\"p\"></p></body></rml>",
                         {});
}

minimap::Scene town() {
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.lookY = 1;
    sc.marks = {minimap::Mark{minimap::Cell{40, 60}, 0x3B8AE0, minimap::Glyph::Dot, "A"}};
    return sc;
}

}  // namespace

TEST(uikit_map_takes_what_changed_alone) {
    const minimap::Layout L = minimap::layout(1280, 720, 1.0f, false, 0);
    minimap::Scene sc = town();
    minimap::Drawn d;
    minimap::drawSquare(d, L, sc);
    Rml::ElementDocument* doc = page();
    CHECK(doc != nullptr);
    if (!doc) return;
    Rml::Element* m = doc->GetElementById("m");
    int others = rmlhost::frame().drawn;  // nothing given yet: the other tests' windows alone
    size_t theirs = rmlhost::quads().size();
    const auto shown = [&](const char* source) {
        uikit::showMap(m, source, d);
        rmlhost::Work w = rmlhost::frame();
        w.drawn -= others;
        return w;
    };
    rmlhost::Work w = shown("live:1:1");
    CHECK(w.compiled == 2 && w.drawn == 2);  // what lies still, what turns
    CHECK_EQ(rmlhost::textureLoads("live:1:1"), 1);
    CHECK(rmlhost::quads().size() > theirs);
    const rmlhost::Quad first = rmlhost::quads().at(theirs);
    CHECK(first.x0 >= 10 && first.y0 >= 20 && first.x1 <= 230 && first.y1 <= 240 && first.rgba == 0xFFFFFFFFu);
    w = shown("live:1:1");  // asked for in every frame: nothing changed - nothing made, the window keeps its picture
    CHECK(w.compiled == 0 && doc->WasStill());
    sc.lookX = 1;
    minimap::turn(d, sc);
    w = shown("live:1:1");
    CHECK(w.compiled == 1 && !doc->WasStill());  // the camera turned: the player alone
    sc.player.x += 1;
    minimap::drawSquare(d, L, sc);
    w = shown("live:1:1");
    CHECK(w.compiled == 2 && w.drawn == 2);
    CHECK_EQ(rmlhost::textureLoads("live:1:1"), 1);  // its picture stays - painted into in its place
    shown("live:1:2");  // another picture (another size)
    CHECK_EQ(rmlhost::textureLoads("live:1:2"), 1);
    CHECK(!doc->WasStill());
    CHECK(shown("live:1:2").compiled == 0 && doc->WasStill());

    uikit::showMap(doc->GetElementById("p"), "live:1:2", d);  // not a map's element, none at all: nothing
    uikit::showMap(nullptr, "live:1:2", d);
    rmlhost::close(doc);

    doc = page("opacity: 0.5;");  // a window made anew has all of it at once, though the drawing is an old one
    CHECK(doc != nullptr);
    if (!doc) return;
    m = doc->GetElementById("m");
    others = rmlhost::frame().drawn, theirs = rmlhost::quads().size();
    w = shown("live:1:2");
    CHECK(w.compiled == 2 && w.drawn == 2);
    CHECK(rmlhost::quads().size() > theirs && rmlhost::quads()[theirs].rgba == 0x80808080u);  // see-through as it is
    rmlhost::close(doc);
}
