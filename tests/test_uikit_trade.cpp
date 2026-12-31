#include <cmath>
#include <cstdio>

#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/hits.hpp"
#include "uikit/trade_live.hpp"

using namespace uagfx;
namespace tw = uagfx::tradewin;
namespace tl = uagfx::uikit::trade;

namespace {

tw::Texts texts() {
    tw::Texts t;
    t.title = "Обмін";
    t.partner = "Partner";
    t.you = "Ви";
    t.zeny = "Зені";
    t.ready = "Готово";
    t.trade = "Обмін";
    t.cancel = "Скасувати";
    t.late = "Змінено після вашого «Готово»";
    t.hint = "Перетягніть речі з «Речі» або двічі клацніть";
    t.info = "ПКМ — картка";
    return t;
}

panel::Box mid(const panel::Box& b) { return panel::Box{b.x + b.w / 2, b.y + b.h / 2, 0, 0}; }

}  // namespace

// 3.0.18-beta.95: «Обмін» laid out by RmlUi; the core hit test on its boxes finds both sides' cells, the zeny field,
// the buttons, × and the title; the window keeps its height with or without the warning
TEST(uikit_trade_refit_finds_cells_field_and_buttons) {
    tw::Side me, them;
    me.slots[0] = tw::Thing{501, 3, 0, true, "Red Potion", nullptr};
    them.slots[6] = tw::Thing{1201, 1, 7, true, "Knife", nullptr};
    me.zeny = 1500;
    tw::Show sh;
    static tl::Model m;
    tl::fill(m, me, them, sh, texts(), 1, [](const panel::Picture*) { return std::string(); });
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(tl::rml(), [&](Rml::DataModelConstructor& c) { tl::bind(c, m); }, 300, 200, &error);
    if (!error.empty()) std::printf("RmlUi: %s", error.c_str());
    CHECK_EQ(error, std::string());
    tw::Layout L = tw::layout(0, 0, 1);
    CHECK(tl::refit(d, L));
    CHECK(std::abs(float(L.w) - 520) < 2.5f);
    CHECK(std::abs(L.cells[1].x - L.cells[0].x - 48) < 0.5f);  // five a row
    CHECK(std::abs(L.cells[5].y - L.cells[0].y - 48) < 0.5f);
    CHECK(std::abs(L.cells[5].x - L.cells[0].x) < 0.5f);
    CHECK(L.cells[10].x > L.cells[4].x + L.cells[4].w);  // the partner's side on the right
    CHECK(std::abs(L.cells[10].y - L.cells[0].y) < 0.5f);
    // 3.0.29-beta.54: the line between the sides 7 or more off your fifth cell, field and «Готово» pill and off the
    // partner's first cell
    const std::vector<uikit::Placed> line = uikit::placesOf(d, "line");
    CHECK_EQ(line.size(), size_t(1));
    if (!line.empty()) {
        const panel::Box& l = line.front().box;
        CHECK(l.x - (L.cells[4].x + L.cells[4].w) >= 7 && l.x - (L.zenyField.x + L.zenyField.w) >= 7);
        CHECK(l.x - (L.mineHead.x + L.mineHead.w) >= 7);
        CHECK(L.cells[10].x - (l.x + l.w) >= 7 && L.theirHead.x - (l.x + l.w) >= 7);
        CHECK(L.cells[14].x + L.cells[14].w < L.w - 17 && L.theirZeny.x + L.theirZeny.w < L.w - 17);
        // 3.0.29-beta.55: as tall as the sides, from the heads down to the zeny (it was drawn nowhere, 0 high)
        CHECK(l.y <= L.mineHead.y + 1 && l.y + l.h >= L.zenyField.y + L.zenyField.h - 1);
    }
    for (int i : {0, 4, 9, 10, 16, 19}) {
        const panel::Box p = mid(L.cells[i]);
        const tw::Hit h = tw::hitTest(L, p.x, p.y);
        CHECK(h.part == tw::Part::Cell);
        CHECK_EQ(h.index, i);
    }
    panel::Box p = mid(L.zenyField);
    CHECK(tw::hitTest(L, p.x, p.y).part == tw::Part::Zeny);
    for (int i = 0; i < 3; ++i) {
        p = mid(L.buttons[i]);
        const tw::Hit h = tw::hitTest(L, p.x, p.y);
        CHECK(h.part == tw::Part::Button);
        CHECK_EQ(h.index, i);
    }
    p = mid(L.close);
    CHECK(tw::hitTest(L, p.x, p.y).part == tw::Part::Close);
    CHECK(tw::hitTest(L, 40, 20).part == tw::Part::Title);
    const int height = L.h;
    sh.late.zeny = true;  // the warning shown: the same height (its row kept, unseen before)
    tl::fill(m, me, them, sh, texts(), 1, [](const panel::Picture*) { return std::string(); });
    rmlhost::update();
    CHECK(tl::refit(d, L));
    CHECK_EQ(L.h, height);
    CHECK_EQ(m.warn, std::string("Змінено після вашого «Готово»"));
    // 3.0.29-beta.54: a sum the server did not take - its words at the same place, the partner's changes before them
    tw::Texts said = texts();
    said.refused = "Партнер не може взяти стільки зені";
    tl::fill(m, me, them, sh, said, 1, [](const panel::Picture*) { return std::string(); });
    CHECK_EQ(m.warn, std::string("Змінено після вашого «Готово»"));
    sh.late.zeny = false;
    tl::fill(m, me, them, sh, said, 1, [](const panel::Picture*) { return std::string(); });
    CHECK_EQ(m.warn, said.refused);
    rmlhost::close(d);
}
