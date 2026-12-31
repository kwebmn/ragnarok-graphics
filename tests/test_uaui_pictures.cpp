#include <RmlUi/Core.h>

#include <memory>
#include <string>
#include <vector>

#include "core/uaui_pictures.hpp"
#include "rml_host.hpp"
#include "test.hpp"

// 3.0.29-beta.45 (the code audit's task 6): a window nothing changed in keeps its picture - core/uaui_pictures, and
// RmlUi's side of it (Context::SetKeepStill), which must see every change
using uagfx::uaui::Batch;
using uagfx::uaui::Pictures;

namespace {

Batch piece(uintptr_t geometry, float x, uintptr_t texture = 0) {
    Batch b;
    b.geometry = geometry;
    b.dx = x;
    b.texture = texture;
    return b;
}

void draw(Pictures& p, const void* document, const std::vector<Batch>& pieces) {
    CHECK(!p.document(document, false));
    for (Batch b : pieces) p.add(std::move(b));
    p.end(false);
}

}  // namespace

TEST(uaui_pictures_a_still_window_keeps_its_picture) {
    Pictures p;
    const int a = 0, b = 0;
    p.begin();
    CHECK(!p.document(&a, true));  // never drawn yet: nothing to keep, whatever is claimed
    p.add(piece(1, 5));
    p.end(false);
    draw(p, &b, {piece(2, 7)});
    CHECK_EQ(p.batches(), size_t(2));
    CHECK_EQ(p.kept(), 0);
    for (auto* one : p.shown()) one->meshed = true;

    p.begin();
    CHECK(p.document(&a, true));
    draw(p, &b, {piece(2, 8), piece(3, 9)});
    CHECK_EQ(p.kept(), 1);
    CHECK_EQ(p.shown().size(), size_t(2));
    CHECK_EQ(p.batches(), size_t(3));
    CHECK(p.shown()[0]->meshed);   // its triangles stand
    CHECK(!p.shown()[1]->meshed);  // another picture: to be made anew

    // drawn again and come out the same: its triangles stand too
    p.shown()[1]->meshed = true;
    p.begin();
    draw(p, &b, {piece(2, 8), piece(3, 9)});
    CHECK(p.shown()[0]->meshed);
    CHECK_EQ(p.shown().size(), size_t(1));  // `a` was not shown
}

TEST(uaui_pictures_go_with_what_they_draw) {
    Pictures p;
    const int a = 0, b = 0;
    p.begin();
    draw(p, &a, {piece(1, 5, 70)});
    draw(p, &b, {piece(2, 7, 71)});
    p.geometryGone(1);
    p.begin();
    CHECK(!p.document(&a, true));  // its geometry is no more
    p.add(piece(9, 5, 70));
    p.end(false);
    CHECK(p.document(&b, true));
    p.textureGone(71);
    p.begin();
    CHECK(p.document(&a, true));
    CHECK(!p.document(&b, true));
    p.end(false);
}

TEST(uaui_pictures_tell_a_change_nobody_saw) {
    Pictures p;
    const int a = 0;
    p.begin();
    draw(p, &a, {piece(1, 5)});
    p.begin();
    CHECK(!p.document(&a, false));
    p.add(piece(1, 5));
    CHECK(!p.end(true));  // claimed still, drawn to be checked: as it was
    p.begin();
    CHECK(!p.document(&a, false));
    p.add(piece(1, 6));
    CHECK(p.end(true));
    // the cut, the outline, the transform are parts of the picture
    Batch cut = piece(1, 6), hull = cut, turned = cut;
    cut.clipped = hull.clipped = true;
    cut.clip = hull.clip = {0, 0, 10, 10, {}};
    hull.clip.hull = {1, 2, 3, 4, 5, 6};
    turned.transformed = true;
    turned.m[0] = 2;
    CHECK(!(cut == piece(1, 6)));
    CHECK(!(cut == hull));
    CHECK(!(turned == piece(1, 6)));
    CHECK(cut == cut && hull == hull && turned == turned);
}

TEST(uaui_pictures_draws_outside_any_window) {
    Pictures p;
    const int a = 0;
    p.begin();
    draw(p, &a, {piece(1, 5)});
    p.add(piece(8, 1));
    p.add(piece(9, 1));
    CHECK_EQ(p.shown().size(), size_t(2));
    CHECK_EQ(p.batches(), size_t(3));
    p.begin();
    CHECK(p.document(&a, true));
    p.add(piece(8, 1));
    CHECK_EQ(p.batches(), size_t(2));
}

namespace {

const char* const kPage = R"(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/><style>
body { position: absolute; width: 300px; height: 200px; }
#list { height: 60px; overflow: hidden auto; } #list p { display: block; height: 40px; }
.red { background-color: #f00; } #turned { transform: rotate(10deg); } .wide { width: 90px; }
#box:hover { background-color: #0f0; }
</style></head><body><div id="box" class="wide">word</div><div id="list"><p>1</p><p>2</p><p>3</p></div>
<div id="field">{{title}}</div></body></rml>)";

struct KeepStill {  // as the game: only what changed is visited
    KeepStill() { rmlhost::context()->SetKeepStill(true, 0); }
    ~KeepStill() { rmlhost::context()->SetKeepStill(true, -1); }
};

void settle() {
    for (int i = 0; i < 4; ++i) rmlhost::frame();
}

}  // namespace

TEST(uaui_pictures_only_the_changed_window_is_visited) {
    rmlhost::context(800, 600);
    const KeepStill game;
    static std::string title = "one";
    Rml::ElementDocument* a = rmlhost::load(kPage, [](Rml::DataModelConstructor& m) { m.Bind("title", &title); });
    Rml::ElementDocument* b =
        rmlhost::load(kPage, [](Rml::DataModelConstructor& m) { m.Bind("title", &title); }, 400, 0);
    CHECK(a && b);
    if (!a || !b) return;
    settle();
    CHECK_EQ(rmlhost::context()->GetVisitedDocuments(), 0);
    CHECK_EQ(rmlhost::frame().drawn, 0);

    // each kind of change is seen by its window and by no other; after it the window rests again
    const auto seen = [&](const char* what, const std::function<void()>& change, int visits = 1, bool moved = true) {
        change();
        const int drawn = rmlhost::frame().drawn;
        const int visited = rmlhost::context()->GetVisitedDocuments();
        if (visited != visits || moved != (drawn > 0))
            std::printf("  %s: %d visited, %d drawn\n", what, visited, drawn);
        CHECK_EQ(visited, visits);
        CHECK_EQ(moved, drawn > 0);
        settle();
        if (rmlhost::context()->GetVisitedDocuments() != 0) std::printf("  %s: never at rest again\n", what);
        CHECK_EQ(rmlhost::context()->GetVisitedDocuments(), 0);
        CHECK_EQ(rmlhost::frame().drawn, 0);
    };
    Rml::Element* box = a->GetElementById("box");
    Rml::Element* list = b->GetElementById("list");
    seen("a class", [&] { box->SetClass("red", true); });
    seen("a property", [&] { box->SetProperty("width", "70px"); });
    seen("a property gone", [&] { box->RemoveProperty("width"); });
    seen("a colour", [&] { box->SetProperty("color", "#123456"); });
    seen("its words", [&] { box->SetInnerRML("another"); });
    seen("an element more", [&] { box->AppendChild(a->CreateElement("div")); });
    seen("an attribute", [&] { box->SetAttribute("title", "x"); });
    seen("a pseudo class", [&] { box->SetPseudoClass("hover", true); });
    seen("a transform", [&] { box->SetId("turned"); });
    seen("scrolled", [&] { list->SetScrollTop(25); });
    seen("moved", [&] { b->SetProperty(Rml::PropertyId::Left, Rml::Property(420.f, Rml::Unit::PX)); });
    seen("its scale", [&] { b->SetDpScale(1.5f); });
    // these two update the window by themselves, before the frame
    seen("hidden", [&] { b->Hide(); }, 0, false);
    seen("shown", [&] { b->Show(Rml::ModalFlag::None, Rml::FocusFlag::None); }, 0);
    a->PullToFront();
    rmlhost::frame();  // the order alone changed: the pictures stand
    CHECK_EQ(rmlhost::frame().drawn, 0);
    rmlhost::close(b);
    rmlhost::close(a);
}

TEST(uaui_pictures_the_models_change_reaches_its_windows) {
    rmlhost::context(800, 600);
    const KeepStill game;
    static std::string title = "one";
    title = "one";
    Rml::DataModelHandle handle;
    Rml::ElementDocument* a = rmlhost::load(kPage, [&](Rml::DataModelConstructor& m) {
        m.Bind("title", &title);
        handle = m.GetModelHandle();
    });
    CHECK(a);
    if (!a) return;
    settle();
    CHECK_EQ(rmlhost::context()->GetVisitedDocuments(), 0);
    handle.DirtyVariable("title");  // told, the value the same
    rmlhost::frame();
    CHECK_EQ(rmlhost::context()->GetVisitedDocuments(), 0);
    title = "two";
    handle.DirtyVariable("title");
    CHECK(rmlhost::frame().drawn > 0);
    CHECK_EQ(a->GetElementById("field")->GetInnerRML(), std::string("two"));
    settle();
    CHECK_EQ(rmlhost::context()->GetVisitedDocuments(), 0);
    rmlhost::close(a);
}

namespace {

int g_slyAt = 0;
class Sly final : public Rml::Element {  // draws another thing by itself and tells nobody
public:
    explicit Sly(const Rml::String& tag) : Rml::Element(tag) {}

protected:
    void OnRender() override {
        Rml::RenderManager* rm = GetRenderManager();
        if (!geometry_) {
            Rml::Mesh mesh;
            Rml::MeshUtilities::GenerateQuad(mesh, {0, 0}, {10, 10}, Rml::ColourbPremultiplied(255, 255, 255, 255));
            geometry_ = rm->MakeGeometry(std::move(mesh));
        }
        geometry_.Render(Rml::Vector2f(float(g_slyAt), 0));
    }
    Rml::Geometry geometry_;
};

}  // namespace

TEST(uaui_pictures_the_tests_notice_an_unseen_change) {
    rmlhost::context(800, 600);
    static Rml::ElementInstancerGeneric<Sly> instancer;
    Rml::Factory::RegisterElementInstancer("ua-sly", &instancer);
    Rml::ElementDocument* a = rmlhost::load(
        "<rml><head></head><body><ua-sly style=\"display: block; width: 10px; height: 10px;\"/></body></rml>",
        [](Rml::DataModelConstructor&) {});
    CHECK(a);
    if (!a) return;
    settle();
    rmlhost::unseenChanges(true);
    const int before = rmlhost::stillPictures();
    rmlhost::frame();
    CHECK(rmlhost::stillPictures() > before);
    CHECK_EQ(rmlhost::unseenChanges(true), 0);
    g_slyAt = 3;
    rmlhost::frame();
    CHECK_EQ(rmlhost::unseenChanges(true), 1);
    // the turns: visited one at a time all the same, such a change is seen within some frames
    rmlhost::context()->SetKeepStill(true, 4);
    settle();
    g_slyAt = 5;
    int drawn = 0;  // one shown document in each four frames, and the other tests may have left theirs
    for (int i = 4 * (rmlhost::context()->GetNumDocuments() + 1); i > 0; --i) drawn += rmlhost::frame().drawn;
    CHECK(drawn > 0);
    CHECK(rmlhost::unseenChanges(true) > 0);
    rmlhost::context()->SetKeepStill(true, -1);
    rmlhost::unseenChanges(false);
    rmlhost::close(a);
}
