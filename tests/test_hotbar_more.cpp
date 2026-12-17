// 3.0.27-beta.15 (RO Classic+ idea 12: «Несколько панелей умений: до 4, всего 40 ячеек, у каждой форма и место;
// кнопка комплекта экипировки на панели. Ячейки сверх тех, что хранит сервер, — в файле у игрока»)
#include <cmath>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/hotbar_bars.hpp"
#include "core/hotbar_panel.hpp"
#include "core/hud_layout.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
namespace hb = uagfx::hotbar;

namespace {

bool inside(const panel::Box& outer, const panel::Box& inner) {
    return inner.x >= outer.x - 1e-3f && inner.y >= outer.y - 1e-3f && inner.x + inner.w <= outer.x + outer.w + 1e-3f &&
           inner.y + inner.h <= outer.y + outer.h + 1e-3f;
}

std::vector<int> range(int from, int to) {
    std::vector<int> v;
    for (int i = from; i < to; ++i) v.push_back(i);
    return v;
}

size_t columnsOf(const hb::Layout& L) {
    std::set<float> xs;
    for (const panel::Box& c : L.cells) xs.insert(c.x);
    return xs.size();
}

size_t rowsOf(const hb::Layout& L) {
    std::set<float> ys;
    for (const panel::Box& c : L.cells) ys.insert(c.y);
    return ys.size();
}

}  // namespace

// The more bars' slots: the rows F12 would bring after the one in use, then the own cells (27-39); the battle mode's
// bar has the three rows - their bars none then
TEST(hotbar_more_slots_by_the_row_in_use) {
    CHECK(hb::moreSlots(hb::More::Next, 0, hb::Mode::Normal) == range(9, 18));
    CHECK(hb::moreSlots(hb::More::Third, 0, hb::Mode::Normal) == range(18, 27));
    CHECK(hb::moreSlots(hb::More::Next, 2, hb::Mode::Normal) == range(0, 9));
    CHECK(hb::moreSlots(hb::More::Third, 1, hb::Mode::Normal) == range(0, 9));
    CHECK(hb::moreSlots(hb::More::Own, 1, hb::Mode::Normal) == range(27, 40));
    CHECK(hb::moreSlots(hb::More::Next, 0, hb::Mode::Battle).empty());
    CHECK(hb::moreSlots(hb::More::Third, 0, hb::Mode::Battle).empty());
    CHECK(hb::moreSlots(hb::More::Own, 0, hb::Mode::Battle) == range(27, 40));
    CHECK_EQ(hb::kAllSlots, 40);
    CHECK_EQ(hb::kGameSlots + hb::kOwnCells, hb::kAllSlots);
}

// Each its shape: a row, a column, a block (3 wide for 9 cells, 5 for 13); the picture its glass alone
TEST(hotbar_more_layout_by_shape) {
    const hb::Layout row = hb::moreLayout(hb::Shape::Row, 9, 1.0f);
    CHECK(row.cells.size() == 9 && rowsOf(row) == 1 && columnsOf(row) == 9 && row.outside);
    const hb::Layout col = hb::moreLayout(hb::Shape::Column, 9, 1.0f);
    CHECK(rowsOf(col) == 9 && columnsOf(col) == 1);
    const hb::Layout block = hb::moreLayout(hb::Shape::Block, 9, 1.0f);
    CHECK(rowsOf(block) == 3 && columnsOf(block) == 3);
    const hb::Layout own = hb::moreLayout(hb::Shape::Block, 13, 1.0f);
    CHECK(own.cells.size() == 13 && rowsOf(own) == 3 && columnsOf(own) == 5);
    for (const hb::Layout* L : {&row, &col, &block, &own}) {
        CHECK(L->glass.x == 0 && L->glass.y == 0);
        CHECK(L->w == int(std::ceil(L->glass.w)) && L->h == int(std::ceil(L->glass.h)));
        for (const panel::Box& c : L->cells) CHECK(inside(L->glass, c) && c.w == 48 && c.h == 48);
        CHECK(L->toggle.w == 0 && L->row.w == 0 && L->header.w == 0 && L->sets.empty());
        // its cells' order: left to right, then down
        for (size_t i = 1; i < L->cells.size(); ++i)
            CHECK(L->cells[i].y > L->cells[i - 1].y || (L->cells[i].y == L->cells[i - 1].y && L->cells[i].x >
                                                                                                  L->cells[i - 1].x));
    }
    CHECK(std::fabs(hb::moreLayout(hb::Shape::Row, 9, 2.0f).glass.w - 2 * row.glass.w) < 1.0f);
    CHECK(hb::shapeOf("column") == hb::Shape::Column && hb::shapeOf("block") == hb::Shape::Block);
    CHECK(hb::shapeOf("row") == hb::Shape::Row && hb::shapeOf("wavy") == hb::Shape::Row);
    CHECK_EQ(std::string(hb::wordOf(hb::Shape::Block)), std::string("block"));
    CHECK_EQ(std::string(hb::wordOf(hb::Shape::Column)), std::string("column"));
}

// Their tips outside them: over a bar low on the screen, under one high; a column's beside it, to the screen's
// middle; kept on the screen
TEST(hotbar_more_tips_outside_the_bar) {
    hb::Texts t;
    t.use = "клік — використати";
    std::vector<hb::Cell> cells(9);
    for (hb::Cell& c : cells) c.name = "Fire Bolt";
    hb::Show show;
    show.hover = 0;
    hb::Layout low = hb::moreLayout(hb::Shape::Row, 9, 1.0f);
    low.x = 10, low.y = 900;
    hb::tipsBy(low, hb::Shape::Row, 1920, 1080);
    const hb::View a = hb::view(low, cells, 0, show, t);
    CHECK(a.tip.w > 0 && a.tip.y + a.tip.h <= low.glass.y);  // over it
    CHECK(float(low.x) + a.tip.x >= 0);                        // on the screen
    hb::Layout high = low;
    high.y = 20;
    hb::tipsBy(high, hb::Shape::Row, 1920, 1080);
    const hb::View b = hb::view(high, cells, 0, show, t);
    CHECK(b.tip.w > 0 && b.tip.y >= high.glass.y + high.glass.h);  // under it
    hb::Layout left = hb::moreLayout(hb::Shape::Column, 9, 1.0f);
    left.x = 8, left.y = 300;
    hb::tipsBy(left, hb::Shape::Column, 1920, 1080);
    const hb::View c = hb::view(left, cells, 0, show, t);
    CHECK(c.tip.w > 0 && c.tip.x >= left.glass.x + left.glass.w);  // right of it
    hb::Layout right = left;
    right.x = 1920 - right.w - 8;
    hb::tipsBy(right, hb::Shape::Column, 1920, 1080);
    const hb::View d = hb::view(right, cells, 0, show, t);
    CHECK(d.tip.w > 0 && d.tip.x + d.tip.w <= right.glass.x);  // left of it
    CHECK(float(right.x) + d.tip.x >= 0);
    for (const hb::View* v : {&a, &b, &c, &d})
        for (const hb::Plate& p : v->tipLines) CHECK(inside(v->tip, p.box));
    // the main bar's own tips as before: in its picture
    const hb::Layout main = hb::layout(hb::Mode::Normal, 960, 1070, 1.0f);
    const hb::View m = hb::view(main, cells, 0, show, t);
    CHECK(!main.outside && inside(panel::Box{0, 0, float(main.w), float(main.h)}, m.tip));
}

// The default place, not moved by the player: a row over the bar before it, middles level; a column or a block right
// of it, bottoms level (no room there - over it)
TEST(hotbar_more_stands_by_the_bar_before) {
    const panel::Box before{700, 1000, 520, 60};
    int x = 0, y = 0;
    const hb::Layout row = hb::moreLayout(hb::Shape::Row, 9, 1.0f);
    hb::besideOf(row, hb::Shape::Row, before, 1920, 1080, x, y);
    CHECK(y + row.h <= 1000 && y + row.h >= 1000 - 12);
    CHECK(std::abs(x + row.w / 2 - 960) <= 1);
    const hb::Layout col = hb::moreLayout(hb::Shape::Column, 9, 1.0f);
    hb::besideOf(col, hb::Shape::Column, before, 1920, 1080, x, y);
    CHECK(x >= 1220 && x <= 1220 + 12 && y + col.h == 1060);
    const panel::Box edge{1400, 1000, 500, 60};
    hb::besideOf(col, hb::Shape::Column, edge, 1920, 1080, x, y);
    CHECK(y + col.h <= 1000 && x >= 0 && x + col.w <= 1920);  // over it
}

// The own cells kept a character's profile a line, as the bars are (uaro-graphics\hotbar-own.txt): read back as
// written, a bad line skipped
TEST(hotbar_own_cells_in_their_file) {
    hb::Owns owns;
    hb::Own a;
    a.slots[0] = "##AL_HEAL";
    a.levels[0] = 10;
    a.slots[12] = "501";
    owns["\xD2\xE0\xED\xEE\xF1"] = a;  // the game's code page
    owns["\xD2\xE0\xED\xEE\xF1#2"] = hb::Own{};
    const std::string text = hb::ownsText(owns);
    const hb::Owns back = hb::parseOwns(text + "zz\tbad\n41\t-,0\n");
    CHECK(back.size() == 2);
    CHECK(back.at("\xD2\xE0\xED\xEE\xF1") == a);
    CHECK(back.at("\xD2\xE0\xED\xEE\xF1#2") == hb::Own{});
    CHECK(hb::parseBars(text).empty());  // not the bars' lines (27 cells)
}

// The gear sets' chips beside the battle mode's button: three, in the glass, a click's part; the bar wider by them,
// still in the middle; none when off
TEST(hotbar_sets_chips_on_the_bar) {
    for (const hb::Mode mode : {hb::Mode::Normal, hb::Mode::Battle}) {
        const hb::Layout off = hb::layout(mode, 960, 1070, 1.0f);
        const hb::Layout on = hb::layout(mode, 960, 1070, 1.0f, true);
        CHECK(off.sets.empty() && on.sets.size() == size_t(hb::kSetChips) && on.glass.w > off.glass.w);
        for (int i = 0; i < hb::kSetChips; ++i) {
            const panel::Box& b = on.sets[size_t(i)];
            CHECK(inside(on.glass, b) && b.x >= on.toggle.x + on.toggle.w);
            const hb::Hit h = hb::hitTest(on, b.x + b.w / 2, b.y + b.h / 2);
            CHECK(h.part == hb::Part::Set && h.cell == i);
        }
        CHECK(std::abs(on.x + int(on.glass.x + on.glass.w / 2) - 960) <= 1);
        hb::Layout flipped = on;
        hb::flip(flipped);
        CHECK(inside(flipped.glass, flipped.sets[0]) && inside(flipped.glass, flipped.sets[2]));
    }
    hb::Show show;
    show.sets = {hb::SetLook::Empty, hb::SetLook::Kept, hb::SetLook::Worn};
    show.hoverSet = 1;
    show.setTip = "Комплект 2: надягти";
    const hb::Layout L = hb::layout(hb::Mode::Normal, 960, 1070, 1.0f, true);
    const hb::View v = hb::view(L, std::vector<hb::Cell>(9), 0, show, hb::Texts{});
    CHECK(v.sets.size() == 3 && v.sets[0].text == "1" && v.sets[2].text == "3");
    CHECK(v.sets[0].look == hb::SetLook::Empty && v.sets[2].look == hb::SetLook::Worn);
    CHECK(v.sets[1].hot && !v.sets[0].hot);
    CHECK(v.toggleTip.text == show.setTip && v.toggleTip.box.w > 0);
    const hb::View none = hb::view(hb::layout(hb::Mode::Normal, 960, 1070, 1.0f), std::vector<hb::Cell>(9), 0, show,
                                   hb::Texts{});
    CHECK(none.sets.empty() && none.toggleTip.box.w == 0);
}

// Each its own switch, off by default; the shapes by their words; at once, the game running
TEST(hotbar_more_off_by_default_and_their_rows) {
    const Config c = parseConfig("");
    CHECK(!c.hotbarNext && !c.hotbarThird && !c.hotbarOwn && !c.hotbarSets);
    CHECK(c.hotbarNextShape == "row" && c.hotbarThirdShape == "row" && c.hotbarOwnShape == "row");
    const Config on = parseConfig(
        "[interface]\nhotbar_next = 1\nhotbar_third = 1\nhotbar_own = 1\nhotbar_sets = 1\n"
        "hotbar_next_shape = Column\nhotbar_own_shape = block\nhotbar_third_shape = wavy\n");
    CHECK(on.hotbarNext && on.hotbarThird && on.hotbarOwn && on.hotbarSets);
    CHECK_EQ(on.hotbarNextShape, std::string("column"));
    CHECK_EQ(on.hotbarOwnShape, std::string("block"));
    CHECK_EQ(on.hotbarThirdShape, std::string("row"));  // a word not known: as shipped
    const LiveUpdate u = liveUpdate(c, on);
    CHECK(u.next.hotbarNext && u.next.hotbarThird && u.next.hotbarOwn && u.next.hotbarSets);
    CHECK(u.next.hotbarNextShape == "column" && u.next.hotbarOwnShape == "block");
    CHECK(u.waiting.empty());
    for (const char* key : {"interface.hotbar_next", "interface.hotbar_next_shape", "interface.hotbar_third",
                            "interface.hotbar_third_shape", "interface.hotbar_own", "interface.hotbar_own_shape",
                            "interface.hotbar_sets"}) {
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface);
        CHECK(appliesNow(key));
    }
    const Config classic = classicLook(on);
    CHECK(!classic.hotbarNext && !classic.hotbarThird && !classic.hotbarOwn && !classic.hotbarSets);
    // their places: parts of «Розміщення інтерфейсу» of their own
    CHECK_EQ(std::string(hudlayout::keyOf(hudlayout::Part::Hotbar2)), std::string("hotbar2"));
    CHECK_EQ(std::string(hudlayout::keyOf(hudlayout::Part::Hotbar3)), std::string("hotbar3"));
    CHECK_EQ(std::string(hudlayout::keyOf(hudlayout::Part::HotbarOwn)), std::string("hotbar_own"));
    const hudlayout::Layout read = hudlayout::parse("hotbar_own 8 -10 -20 1.2\n");
    CHECK(read[size_t(hudlayout::Part::HotbarOwn)].moved && read[size_t(hudlayout::Part::HotbarOwn)].anchor == 8);
}
