#include <cmath>
#include <cstdio>
#include <string>

#include "rml_host.hpp"
#include "test.hpp"

namespace {
// The elements of a class in the document, their boxes' corners
Rml::Vector2f at(Rml::ElementDocument* d, const char* cls, int i) {
    Rml::ElementList l;
    d->GetElementsByClassName(l, cls);
    return i < int(l.size()) ? l[size_t(i)]->GetAbsoluteOffset(Rml::BoxArea::Border) : Rml::Vector2f(-1, -1);
}
float widthOf(Rml::ElementDocument* d, const char* cls, int i) {
    Rml::ElementList l;
    d->GetElementsByClassName(l, cls);
    return i < int(l.size()) ? l[size_t(i)]->GetBox().GetSize(Rml::BoxArea::Border).x : -1;
}
}  // namespace

// 3.0.18-beta.140 (R-JA8NME, a dialog clumsy): the NPC's answers and the cards' button grids two a
// row as meant - their padding and border were over 100 % with the widths: one a row, half the window empty
TEST(uikit_npc_answers_and_button_grids_two_a_row) {
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw npw"><div class="opts"><div class="opt"><span class="num">1</span><span class="otext">Yes</span></div>
<div class="opt"><span class="num">2</span><span class="otext">No</span></div>
<div class="opt"><span class="num">3</span><span class="otext">Maybe</span></div></div></body></rml>)RML",
                                            [](Rml::DataModelConstructor&) {}, 100, 100, &error);
    CHECK_EQ(error, std::string());
    CHECK(std::abs(at(d, "opt", 0).y - at(d, "opt", 1).y) < 0.5f);  // 1 and 2 side by side
    CHECK(at(d, "opt", 1).x > at(d, "opt", 0).x + widthOf(d, "opt", 0) - 0.5f);
    CHECK(at(d, "opt", 2).y > at(d, "opt", 0).y + 1);                // 3 on the next row, on the left
    CHECK(std::abs(at(d, "opt", 2).x - at(d, "opt", 0).x) < 0.5f);
    rmlhost::close(d);
    Rml::ElementDocument* g = rmlhost::load(R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw socw"><div class="btns grid4"><div class="btn">Whisper</div><div class="btn">Expel</div>
<div class="btn">Leave the party</div><div class="btn">Settings</div></div></body></rml>)RML",
                                            [](Rml::DataModelConstructor&) {}, 100, 100, &error);
    CHECK_EQ(error, std::string());
    CHECK(std::abs(at(g, "btn", 0).y - at(g, "btn", 1).y) < 0.5f);
    CHECK(std::abs(at(g, "btn", 2).y - at(g, "btn", 3).y) < 0.5f);
    CHECK(at(g, "btn", 2).y > at(g, "btn", 0).y + 1);
    CHECK(at(g, "btn", 0).x < 100 + 40);  // the first at the left (the body at 100), not pushed right
    // 3.0.29-beta.52 (seen live in .51, the pet's window): the four stood 10 px right of the bars over them and touched
    // each other - .btns' flex-end, written later with the same weight, won over the grid's space-between
    const float left = at(g, "grid4", 0).x, right = left + widthOf(g, "grid4", 0);
    for (int row = 0; row < 4; row += 2) {
        const float first = at(g, "btn", row).x, second = at(g, "btn", row + 1).x;
        CHECK(std::abs(first - left) < 0.5f);
        CHECK(std::abs(second + widthOf(g, "btn", row + 1) - right) < 0.5f);
        CHECK(second - (first + widthOf(g, "btn", row)) > 1);
    }
    rmlhost::close(g);
}

// 3.0.18-beta.152 (the owner: every window sized by its corner): a live window's document scaled from its top left
// (win/uaui Doc::zoom - RCSS transform) - RmlUi finds its button where it is drawn, not where it was laid out
TEST(uikit_zoomed_window_hit_where_drawn) {
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw" style="width: 400px; height: 300px;"><div id="b" style="position: absolute; left: 200px; top: 200px;
width: 100px; height: 50px; background-color: #fff;"></div></body></rml>)RML",
                                            [](Rml::DataModelConstructor&) {}, 100, 100, &error);
    CHECK_EQ(error, std::string());
    d->SetProperty("transform-origin", "left top");
    d->SetProperty("transform", "scale(0.5)");
    rmlhost::update();
    rmlhost::context()->Render();  // RmlUi makes the transforms' state as it draws (the game draws every frame)
    Rml::Context* c = rmlhost::context();
    Rml::Element* at = c->GetElementAtPoint(Rml::Vector2f(100 + 125, 100 + 110));  // 200*0.5+25, 200*0.5+10
    CHECK(at && at->GetId() == "b");
    Rml::Element* old = c->GetElementAtPoint(Rml::Vector2f(100 + 250, 100 + 225));  // where it was laid out
    CHECK(!old || old->GetId() != "b");
    rmlhost::close(d);
}

// 3.0.29-beta.51 (seen live in .50): the command list stood in one column, taller than the screen, its right half empty
// - two rows and their margins came to the list's width exactly, and at some of the interface's sizes the second did
// not fit by a rounding. At every size two in a row, inside the window's glass
TEST(uikit_the_command_list_two_a_row_at_every_size) {
    std::string error, rows;
    for (int i = 0; i < 6; ++i) rows += "<div class=\"row ctl\"><span class=\"name\">A command</span></div>";
    Rml::ElementDocument* d = rmlhost::load("<rml><head><link type=\"text/rcss\" href=\"uaui:theme.rcss\"/></head>"
                                            "<body class=\"lw cw\"><div class=\"grid\">" + rows + "</div></body></rml>",
                                            [](Rml::DataModelConstructor&) {}, 100, 100, &error);
    CHECK_EQ(error, std::string());
    int bad = 0;
    float first = 0;
    for (int i = 0; i <= 500; ++i) {
        const float scale = 0.5f + 0.005f * float(i);
        d->SetDpScale(scale);
        rmlhost::update();
        const Rml::Vector2f a = at(d, "row", 0), b = at(d, "row", 1), c = at(d, "row", 2);
        const float right = d->GetAbsoluteOffset(Rml::BoxArea::Border).x + d->GetBox().GetSize(Rml::BoxArea::Border).x;
        const bool two = std::abs(a.y - b.y) < 0.5f && b.x > a.x + widthOf(d, "row", 0) - 0.5f && c.y > a.y + 1 &&
                         b.x + widthOf(d, "row", 1) < right;
        if (!two && !bad++) first = scale;
    }
    if (bad) std::printf("the command list: %d of 501 sizes with one a row, the first %.3f\n", bad, double(first));
    CHECK_EQ(bad, 0);
    rmlhost::close(d);
}

// ... and the reference's tiles, five in a row: a fifth of its width each, margin and all
TEST(uikit_the_references_tiles_five_a_row_at_every_size) {
    std::string error, tiles;
    for (int i = 0; i < 10; ++i) tiles += "<div class=\"rtile\"><div class=\"rtn\">Tile</div></div>";
    Rml::ElementDocument* d = rmlhost::load("<rml><head><link type=\"text/rcss\" href=\"uaui:theme.rcss\"/></head>"
                                            "<body class=\"lw rfw\" style=\"width: 1000px; height: 600px;\">"
                                            "<div id=\"in\"><div class=\"rtiles\">" + tiles +
                                                "</div></div></body></rml>",
                                            [](Rml::DataModelConstructor&) {}, 0, 0, &error);
    CHECK_EQ(error, std::string());
    int bad = 0, first = 0;
    for (int w = 500; w <= 1500; ++w) {
        d->GetElementById("in")->SetProperty("width", std::to_string(w) + "px");
        rmlhost::update();
        const Rml::Vector2f a = at(d, "rtile", 0), e = at(d, "rtile", 4), f = at(d, "rtile", 5);
        if ((std::abs(a.y - e.y) > 0.5f || f.y < a.y + 1 || std::abs(f.x - a.x) > 0.5f) && !bad++) first = w;
    }
    if (bad) std::printf("the reference's tiles: %d of 1001 widths with fewer a row, the first %d\n", bad, first);
    CHECK_EQ(bad, 0);
    rmlhost::close(d);
}
