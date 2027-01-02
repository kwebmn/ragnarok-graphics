// 3.0.11-beta.75 (the owner: «некоторые интерфейсы хотелось бы чтобы можно было бы двигать и настраивать»): the new
// interface's parts placed by the player - kept to the screen's nearest corner, edge or middle, sized 60-160 %
// (core/hud_layout)
#include <cmath>
#include <string>
#include <vector>

#include "core/hud_layout.hpp"
#include "core/hud_layout_panel.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(hud_layout_file_round_trip) {
    hudlayout::Layout l;
    l[int(hudlayout::Part::Minimap)] = hudlayout::Place{true, 2, -12.5f, 8, 1.1f};
    l[int(hudlayout::Part::Hotbar)].size = 0.8f;  // sized, not moved
    const std::string t = hudlayout::text(l);
    const hudlayout::Layout back = hudlayout::parse(t);
    const hudlayout::Place& m = back[int(hudlayout::Part::Minimap)];
    CHECK(m.moved && m.anchor == 2 && std::fabs(m.dx + 12.5f) < 0.01f && std::fabs(m.dy - 8) < 0.01f);
    CHECK(std::fabs(m.size - 1.1f) < 0.001f);
    const hudlayout::Place& bar = back[int(hudlayout::Part::Hotbar)];
    CHECK(!bar.moved && std::fabs(bar.size - 0.8f) < 0.001f);
    CHECK(!back[int(hudlayout::Part::Chat)].moved && back[int(hudlayout::Part::Chat)].size == 1.0f);
    CHECK(t.find("chat") == std::string::npos);  // the parts as they always are: not written
    // words it does not know skipped, sizes kept within, anchors within
    const hudlayout::Layout odd = hudlayout::parse("# a note\nnothing 1 2 3 4\nbuffs 1 5 5 9\ntarget 42 0 0 1\n");
    CHECK(odd[int(hudlayout::Part::Buffs)].moved && odd[int(hudlayout::Part::Buffs)].size == hudlayout::kMostSize);
    CHECK(!odd[int(hudlayout::Part::Target)].moved);
    CHECK_EQ(std::string(hudlayout::keyOf(hudlayout::Part::Character)), std::string("character"));
}

TEST(hud_layout_keeps_its_corner) {
    hudlayout::Place p;
    int x = 100, y = 50;
    hudlayout::apply(p, 2, 3840, 2160, 400, 300, x, y);  // not moved: where it stands by default
    CHECK(x == 100 && y == 50);
    // placed at the bottom right corner, 20 game pixels in from each edge (k 2: 40 of the picture's)
    const hudlayout::Box b{3840 - 400 - 40, 2160 - 300 - 40, 400, 300};
    p = hudlayout::placeOf(b, 2, 3840, 2160, 1.0f);
    CHECK(p.moved && p.anchor == 8);
    hudlayout::apply(p, 2, 3840, 2160, 400, 300, x, y);
    CHECK(std::abs(x - b.x) <= 1 && std::abs(y - b.y) <= 1);
    // another resolution and a smaller part: still 20 game pixels from the corner
    hudlayout::apply(p, 1, 1280, 720, 200, 150, x, y);
    CHECK(std::abs(x - (1280 - 200 - 20)) <= 1 && std::abs(y - (720 - 150 - 20)) <= 1);
    // the top middle keeps its middle
    const hudlayout::Box t{3840 / 2 - 200 + 60, 30, 400, 100};
    p = hudlayout::placeOf(t, 2, 3840, 2160, 1.0f);
    CHECK_EQ(p.anchor, 1);
    hudlayout::apply(p, 2, 1920, 1080, 400, 100, x, y);
    CHECK(std::abs(x - (1920 / 2 - 200 + 60)) <= 1 && std::abs(y - 30) <= 1);
    // 3.0.11-beta.261: one placed in the middle row keeps its top there - it grows down only
    const hudlayout::Box m{3000, 1000, 300, 200};
    p = hudlayout::placeOf(m, 2, 3840, 2160, 1.0f);
    CHECK_EQ(p.anchor, 11);
    hudlayout::apply(p, 2, 3840, 2160, 300, 200, x, y);
    CHECK(std::abs(x - 3000) <= 1 && std::abs(y - 1000) <= 1);
    hudlayout::apply(p, 2, 3840, 2160, 300, 600, x, y);  // taller: the same top
    CHECK(std::abs(y - 1000) <= 1);
    CHECK_EQ(hudlayout::parse("buffs 11 -10.0 5.0 1.00\n")[int(hudlayout::Part::Buffs)].anchor, 11);
    // never off the screen
    p.dx = 5000;
    hudlayout::apply(p, 2, 1920, 1080, 400, 100, x, y);
    CHECK(x == 1920 - 400 && y >= 0);
}

TEST(hud_layout_snaps_to_edges_and_the_others) {
    const std::vector<hudlayout::Box> others = {{1000, 200, 300, 100}};
    // near the screen's left edge and its top
    hudlayout::Snapped s = hudlayout::snap({6, 5, 200, 100}, others, 1920, 1080, 10);
    CHECK(s.x == 0 && s.y == 0 && s.guideX == 0 && s.guideY == 0);
    // its left edge near another's right edge, its top near that one's top
    s = hudlayout::snap({1306, 207, 200, 100}, others, 1920, 1080, 10);
    CHECK(s.x == 1300 && s.y == 200 && s.guideX == 1300 && s.guideY == 200);
    // its middle near the screen's middle
    s = hudlayout::snap({1920 / 2 - 100 + 4, 600, 200, 100}, {}, 1920, 1080, 10);
    CHECK(s.x == 1920 / 2 - 100 && s.guideX == 1920 / 2 && s.guideY == -1 && s.y == 600);
    // too far: as it was
    s = hudlayout::snap({500, 500, 200, 100}, others, 1920, 1080, 10);
    CHECK(s.x == 500 && s.y == 500 && s.guideX == -1 && s.guideY == -1);
}

// 3.0.29-beta.58 (a window of 1920 x 1080 over 1097 x 617 of the game's pixels: a bar dragged to the top stayed two
// pixels under it, its place kept from the game's mouse being whole pixels of the game's): dragged to an edge of the
// screen a part is at that very edge, whatever place it is dragged from; one whose solid part begins further in - a
// picture with a shadow round it - keeps that
TEST(hud_layout_a_part_reaches_the_very_edge) {
    struct Screen {
        int w, h, gameW, gameH;
    };
    for (const Screen& c : {Screen{1920, 1080, 1097, 617}, Screen{3840, 2160, 2194, 1234},
                            Screen{2560, 1440, 1024, 576}, Screen{1920, 1080, 1920, 1080}}) {
        const float k = float(c.w) / float(c.gameW);
        const auto there = [](int at, int of, int to) { return int(int64_t(at) * to / of); };
        const auto blocked = [&](const hudlayout::Box& b) {  // as the parts say it: a game pixel more right and down
            const int x0 = there(there(b.x, c.w, c.gameW), c.gameW, c.w);
            const int y0 = there(there(b.y, c.h, c.gameH), c.gameH, c.h);
            const int x1 = there(there(b.x + b.w, c.w, c.gameW) + 1, c.gameW, c.w);
            const int y1 = there(there(b.y + b.h, c.h, c.gameH) + 1, c.gameH, c.h);
            return hudlayout::Box{x0, y0, x1 - x0, y1 - y0};
        };
        int off = 0;
        for (int at = 0; at < 64; ++at) {
            const hudlayout::Box picture{300 + at, 40 + at, 701, 83};
            const hudlayout::Box solid = hudlayout::solidIn(blocked(picture), picture, k);
            off += solid.x != picture.x || solid.y != picture.y || solid.w != picture.w || solid.h != picture.h;
            const hudlayout::Box glass{picture.x + 20, picture.y + 12, 640, 60};
            const hudlayout::Box its = hudlayout::solidIn(blocked(glass), picture, k);
            CHECK(std::abs(its.x - glass.x) <= 3 && std::abs(its.y - glass.y) <= 3);
            CHECK(std::abs(its.x + its.w - glass.x - glass.w) <= 3 && std::abs(its.y + its.h - glass.y - glass.h) <= 3);
        }
        CHECK_EQ(off, 0);
    }
}

TEST(hud_layout_size_steps) {
    CHECK(std::fabs(hudlayout::stepped(1.0f, 1) - 1.05f) < 1e-4f);
    CHECK(std::fabs(hudlayout::stepped(1.0f, -2) - 0.9f) < 1e-4f);
    CHECK(hudlayout::stepped(1.58f, 3) == hudlayout::kMostSize);
    CHECK(hudlayout::stepped(0.62f, -3) == hudlayout::kLeastSize);
}

// 3.0.11-beta.75: the editor's bar at the top middle and a part's frame with its name and size
TEST(hud_layout_bar_and_frames) {
    const hudlayout::Bar b = hudlayout::barLayout(1920, 1.0f);
    CHECK(b.w > 400 && b.h > 30 && std::abs(b.x + b.w / 2 - 960) <= 1 && b.y > 0);
    CHECK(hudlayout::barHit(b, b.done.x + 2, b.done.y + 2) == hudlayout::BarPart::Done);
    CHECK(hudlayout::barHit(b, b.reset.x + 2, b.reset.y + 2) == hudlayout::BarPart::Reset);
    CHECK(hudlayout::barHit(b, 4, b.h / 2) == hudlayout::BarPart::Body);
    CHECK(hudlayout::barHit(b, -3, 3) == hudlayout::BarPart::None);
    const hudlayout::Bar big = hudlayout::barLayout(3840, 2.0f);
    CHECK(big.w >= 2 * b.w - 2 && big.done.w > b.done.w);
    const std::vector<hudlayout::Words> bw = hudlayout::barWords(b, {"Розміщення", "тягніть", "Скинути", "Готово"});
    CHECK(bw.size() == 4u && bw[0].text == "Розміщення" && bw[3].text == "Готово");
    const std::vector<hudlayout::Words> fw = hudlayout::frameWords(300, 200, 1.0f, "Мінікарта", 110);
    CHECK(!fw.empty() && fw[0].text == "Мінікарта · 110 %");
    CHECK(hudlayout::frameWords(300, 200, 1.0f, "Чат", 100)[0].text == "Чат");
}

// 3.0.11-beta.77 (the owner: «некоторые окна налазят одно на другое и мешают»): a part let go over another one moves
// the least way out of it (and of the rest), kept on the screen
TEST(hud_layout_keeps_clear_of_the_others) {
    const std::vector<hudlayout::Box> others = {{1000, 200, 300, 100}};
    // its left edge 20 inside the other's right edge: out to the right (the shortest way)
    hudlayout::Box b = hudlayout::clearOf({1280, 230, 200, 80}, others, 1920, 1080, 4);
    CHECK(b.x == 1304 && b.y == 230);
    // mostly under it: down
    b = hudlayout::clearOf({1050, 280, 200, 80}, others, 1920, 1080, 4);
    CHECK(b.x == 1050 && b.y == 304);
    // clear already: as it is
    b = hudlayout::clearOf({100, 100, 200, 80}, others, 1920, 1080, 4);
    CHECK(b.x == 100 && b.y == 100);
    // out of one into another: out of both
    const std::vector<hudlayout::Box> two = {{1000, 200, 300, 100}, {1300, 180, 200, 140}};
    b = hudlayout::clearOf({1280, 230, 200, 80}, two, 1920, 1080, 4);
    for (const hudlayout::Box& o : two)
        CHECK(b.x + b.w <= o.x || b.x >= o.x + o.w || b.y + b.h <= o.y || b.y >= o.y + o.h);
    CHECK(b.x >= 0 && b.y >= 0 && b.x + b.w <= 1920 && b.y + b.h <= 1080);
    // no way out on the screen: as it is
    b = hudlayout::clearOf({10, 10, 100, 100}, {{0, 0, 1920, 1080}}, 1920, 1080, 4);
    CHECK(b.x == 10 && b.y == 10);
}

// 3.0.11-beta.147 (the owner: «иногда панель сама двигается»; R-VYV3AG 10:01:13 - a click on the hotbar whose pointer
// slipped 6 game pixels in 148 ms dragged the whole bar away): a press on a part drags it only held 0.3 s and moved 6
// game pixels; a quicker one stays the part's click
TEST(hud_layout_a_quick_click_drags_nothing) {
    CHECK(!hudlayout::dragStarts(12.0f, 1.75f, 148));  // R-VYV3AG: 12 target pixels at k 1.75 in 148 ms
    CHECK(hudlayout::dragStarts(12.0f, 1.75f, 300));
    CHECK(!hudlayout::dragStarts(10.0f, 1.75f, 2000));  // under 6 game pixels: held still
    CHECK(hudlayout::dragStarts(10.5f, 1.75f, 2000));
}

// 3.0.29-beta.78: the experience's strip stands along the bottom edge - the parts over it: one moved down there is kept
// off it, one dragged snaps to its top as it did to the screen's edge; the other edges and the middle as they were
TEST(hud_layout_over_the_strip_at_the_foot) {
    hudlayout::Place p = hudlayout::placeOf({500, 980, 400, 100}, 1, 1920, 1080, 1);  // at the very bottom
    int x = 0, y = 0;
    hudlayout::apply(p, 1, 1920, 1080, 400, 100, x, y);
    CHECK(x == 500 && y == 980);
    hudlayout::apply(p, 1, 1920, 1080, 400, 100, x, y, 40);
    CHECK(x == 500 && y == 940);
    hudlayout::apply(hudlayout::Place{}, 1, 1920, 1080, 400, 100, x = 10, y = 980, 40);  // not moved: its own matter
    CHECK(x == 10 && y == 980);
    p = hudlayout::placeOf({500, 300, 400, 100}, 1, 1920, 1080, 1);
    hudlayout::apply(p, 1, 1920, 1080, 400, 100, x, y, 40);
    CHECK(x == 500 && y == 300);

    hudlayout::Snapped s = hudlayout::snap({500, 933, 200, 100}, {}, 1920, 1080, 10, 40);
    CHECK(s.y == 940 && s.guideY == 1040);
    s = hudlayout::snap({500, 985, 200, 100}, {}, 1920, 1080, 10, 40);
    CHECK(s.y == 985);
    s = hudlayout::snap({500, 494, 200, 100}, {}, 1920, 1080, 10, 40);
    CHECK(s.y == 490);  // the screen's middle
}

// 3.0.29-beta.78 (seen live: «Hunt» over the minimap's list): a part at its usual place beside what lies there; it
// does not jump to and fro as the list grows and shrinks
TEST(hud_layout_a_part_keeps_clear_of_the_others) {
    const hudlayout::Box usual{1100, 390, 280, 130};
    const auto map = [](int high) { return std::vector<hudlayout::Box>{{1170, 10, 220, high}, {10, 10, 300, 350}}; };
    hudlayout::Aside a;
    const auto at = [&](int high, uint64_t ms) { return a.at(usual, map(high), 1400, 755, 5, ms); };
    CHECK(at(300, 0).y == 390 && at(300, 10).x == 1100);  // nothing there
    hudlayout::Box b = at(450, 1000);
    CHECK(b.x == 1100 && b.y == 465);  // the nearest: under the list
    CHECK(at(440, 1100).y == 465 && at(300, 2000).y == 465);  // the list shorter: it stays
    CHECK(at(450, 9000).y == 465);
    CHECK(at(300, 10000).y == 465 && at(300, 18999).y == 465);
    CHECK(at(300, 19000).y == 390);  // ten seconds clear: back
    b = at(480, 20000);
    CHECK(b.y == 495);
    CHECK(at(520, 20100).y == 535);  // longer yet: on
    b = at(650, 20200);              // no room under it: beside
    CHECK(b.x == 1170 - 5 - 280 && b.y == 390);
    hudlayout::Aside full;  // no clear place anywhere: where it always stood, looked for anew twice a second
    b = full.at(usual, {{0, 0, 1400, 755}}, 1400, 755, 5, 1000);
    CHECK(b.x == usual.x && b.y == usual.y);
    CHECK(full.at(usual, map(450), 1400, 755, 5, 1499).y == 390);
    CHECK(full.at(usual, map(450), 1400, 755, 5, 1500).y == 465);
    hudlayout::Aside grown;  // one grown since where it stands: out of the screen's edge
    CHECK(grown.at(usual, map(560), 1400, 755, 5, 0).y == 575);
    b = grown.at({1100, 390, 280, 200}, map(560), 1400, 755, 5, 100);
    CHECK(b.y + b.h <= 755 && (b.x + b.w <= 1170 || b.y >= 570));
}

// 3.0.29-beta.87 (seen live: the character block's corner mark in the middle of «Skills», opened over that corner)
TEST(hud_layout_the_mark_at_a_parts_corner) {
    const std::vector<hudlayout::Corner> parts{{7, {10, 532, 520, 192}, {525, 719, 16, 16}},     // the chat
                                               {3, {500, 560, 200, 100}, {695, 655, 16, 16}},    // one under it
                                               {0, {10, 10, 372, 346}, {377, 351, 16, 16}}};     // the block
    const auto clear = [](int, int) { return false; };
    CHECK_EQ(hudlayout::markShown(parts, 200, 200, clear), 0);
    CHECK_EQ(hudlayout::markShown(parts, 390, 365, clear), 0);  // the mark alone, past the block's edge
    CHECK_EQ(hudlayout::markShown(parts, 510, 600, clear), 7);  // over both: the one on top
    CHECK_EQ(hudlayout::markShown(parts, 600, 600, clear), 3);
    CHECK_EQ(hudlayout::markShown(parts, 900, 20, clear), -1);
    const auto skills = [](int x, int y) { return x >= 294 && x < 714 && y >= 46 && y < 548; };
    CHECK_EQ(hudlayout::markShown(parts, 200, 200, skills), -1);  // the pointer on the block, its corner under it
    CHECK_EQ(hudlayout::markShown(parts, 200, 600, skills), 7);   // the chat's own corner is clear
    const auto over = [](int x, int y) { return x >= 520 && x < 560 && y >= 700; };
    CHECK_EQ(hudlayout::markShown(parts, 510, 600, over), -1);  // not the mark of the part under it instead
    const auto edge = [](int x, int) { return x < 383; };  // the mercenary's block under it: the mark a little over it
    CHECK_EQ(hudlayout::markShown(parts, 200, 200, edge), 0);
    const auto half = [](int x, int) { return x < 388; };  // over more than half of it
    CHECK_EQ(hudlayout::markShown(parts, 200, 200, half), -1);
}

// 3.0.29-beta.89 (seen live: the block made larger by its left corner, that corner over the skill bar - the mark was
// seen, yet a pull of it dragged the bar away): a mark that is seen is taken, whatever part lies under it
TEST(hud_layout_a_mark_over_another_part_is_taken) {
    const std::vector<hudlayout::Corner> parts{{1, {538, 618, 550, 108}, {1083, 721, 16, 16}},   // the skill bar
                                               {0, {980, 588, 420, 93}, {969, 676, 16, 16}}};    // the block over it
    const auto clear = [](int, int) { return false; };
    CHECK_EQ(hudlayout::markShown(parts, 1200, 600, clear), 0);     // on the block: its mark is seen
    CHECK_EQ(hudlayout::markShown(parts, 975, 680, clear, 0), 0);   // onto the mark: still
    CHECK_EQ(hudlayout::markShown(parts, 975, 680, clear), 1);      // straight from the bar: its own is seen
    CHECK_EQ(hudlayout::markShown(parts, 975, 680, clear, 1), 1);
    CHECK_EQ(hudlayout::markShown(parts, 900, 680, clear, 0), 1);   // off the mark: the bar's
    CHECK_EQ(hudlayout::markShown(parts, 1000, 660, clear, 0), 1);  // on the block where the bar lies over it
    CHECK_EQ(hudlayout::markShown(parts, 975, 680, [](int, int) { return true; }, 0), -1);  // a window over it
    CHECK_EQ(hudlayout::markShown({parts[0]}, 975, 680, clear, 0), 1);  // the block gone meanwhile
}

// 3.0.29-beta.88 (seen live: the character block against the screen's right edge): most of the mark stands off the
// part's corner - there past the screen's own edge, where no pointer can take it nor pull it further out
TEST(hud_layout_the_mark_stays_on_the_screen) {
    const int w = 1400, h = 755, side = 16;
    const auto at = [&](const hudlayout::Box& b) { return hudlayout::cornerOf(5, b, side, w, h); };
    const auto is = [](const hudlayout::Box& b, int x, int y) {
        return b.x == x && b.y == y && b.w == 16 && b.h == 16;
    };
    hudlayout::Corner c = at({10, 10, 372, 346});
    CHECK(c.part == 5 && c.box.x == 10 && c.box.w == 372 && !c.left && is(c.mark, 377, 351));
    c = at({1064, 587, 336, 74});  // against the right edge: at its left corner
    CHECK(c.part == 5 && c.left && is(c.mark, 1053, 656));
    CHECK(!at({1053, 587, 336, 74}).left);  // just room enough for it
    CHECK(at({1054, 587, 336, 74}).left);
    c = at({10, 563, 520, 192});  // at the screen's foot, no strip there: up into the picture
    CHECK(!c.left && is(c.mark, 525, h - side));
    c = at({1064, 681, 336, 74});  // both
    CHECK(c.left && is(c.mark, 1053, h - side));
    c = at({0, 10, w, 50});  // as wide as the screen: no room at either side - over its own right corner
    CHECK(!c.left && is(c.mark, w - side, 55));
    c = at({6, 10, w - 6, 50});
    CHECK(!c.left && is(c.mark, w - side, 55));
    c = hudlayout::cornerOf(5, {1064, 587, 336, 74}, side, w, h, false);  // pulled out as far as the edge: it stays
    CHECK(!c.left && is(c.mark, w - side, 656));                         // the corner under the pointer
    CHECK(hudlayout::cornerOf(5, {900, 587, 336, 74}, side, w, h, true).left);
}

// The mark pulled: the size by the pointer's way from the part's top corner across it, that corner kept
TEST(hud_layout_a_part_sized_by_its_mark) {
    const int w = 1400, h = 755;
    const float k = 1.25f;
    hudlayout::Pull p = hudlayout::pullOf({100, 100, 300, 400}, false, 1.0f, 400, 500);
    hudlayout::Place at = hudlayout::pulled(p, 430, 540, k, w, h);
    CHECK(at.moved && std::fabs(at.size - 1.1f) < 1e-4f);
    int x = 0, y = 0;
    hudlayout::apply(at, k, w, h, 330, 440, x, y);
    CHECK(std::abs(x - 100) <= 1 && std::abs(y - 100) <= 1);
    CHECK(std::fabs(hudlayout::pulled(p, 400, 500, k, w, h).size - 1.0f) < 1e-4f);  // where it was pressed
    p = hudlayout::pullOf({1100, 100, 300, 400}, true, 1.0f, 1100, 500);  // against the right edge, by its left corner
    at = hudlayout::pulled(p, 1070, 540, k, w, h);
    CHECK(std::fabs(at.size - 1.1f) < 1e-4f);  // pulled out to the left it grows
    hudlayout::apply(at, k, w, h, 330, 440, x, y);
    CHECK(std::abs(x - 1070) <= 1 && std::abs(y - 100) <= 1);  // its right edge kept
    CHECK(std::fabs(hudlayout::pulled(p, 1000, 500, k, w, h).size - 1.15f) < 1e-4f);  // and straight to the left
    CHECK(std::fabs(hudlayout::pulled(p, 1200, 500, k, w, h).size - 0.9f) < 1e-4f);   // or back
    at = hudlayout::pulled(p, 1130, 460, k, w, h);
    CHECK(std::fabs(at.size - 0.9f) < 1e-4f);
    hudlayout::apply(at, k, w, h, 270, 360, x, y);
    CHECK(std::abs(x - 1130) <= 1 && std::abs(y - 100) <= 1);
    p = hudlayout::pullOf({1100, 100, 300, 400}, true, 1.3f, 1100, 500);  // from the size it has
    CHECK(std::fabs(hudlayout::pulled(p, 1070, 540, k, w, h).size - 1.45f) < 1e-4f);
    CHECK(std::fabs(hudlayout::pulled(p, 0, 755, k, w, h).size - hudlayout::kMostSize) < 1e-4f);
    p = hudlayout::pullOf({550, 100, 300, 400}, false, 1.3f, 850, 500);  // 300 x 400 are its 130 %: in the middle
    at = hudlayout::pulled(p, 895, 560, k, w, h);
    CHECK(std::fabs(at.size - 1.5f) < 1e-4f);
    hudlayout::apply(at, k, w, h, 346, 462, x, y);
    CHECK(std::abs(x - 550) <= 1 && std::abs(y - 100) <= 1);
    p = hudlayout::pullOf({100, 100, 300, 400}, false, 1.0f, 100, 100);  // pressed in the corner it is counted from
    CHECK(hudlayout::pulled(p, 100, 100, k, w, h).size == hudlayout::kLeastSize);
}

// 3.0.29-beta.86: what stands by default under another panel - the party's under the character block, the buffs under
// the minimap - went out of the picture once that panel was put at the screen's foot
TEST(hud_layout_the_room_by_a_panel) {
    const int edge = 10, floor = 1040, gap = 8;
    hudlayout::Room r = hudlayout::roomBy(10, 74, 200, gap, edge, floor);  // the panel at the top: under it
    CHECK(!r.over && r.top == 92 && r.bottom == floor && r.at(200) == 92 && r.at(20) == 92);
    r = hudlayout::roomBy(966, 74, 200, gap, edge, floor);  // at the foot: over it, its foot at the panel
    CHECK(r.over && r.top == edge && r.bottom == 958 && r.at(200) == 758 && r.at(20) == 938);
    CHECK(r.at(5000) == edge);  // taller than that: from the picture's top down
    r = hudlayout::roomBy(700, 74, 258, gap, edge, floor);  // just room enough under it
    CHECK(!r.over && r.at(258) == 782);
    r = hudlayout::roomBy(701, 74, 258, gap, edge, floor);
    CHECK(r.over && r.at(258) == 701 - gap - 258);
    r = hudlayout::roomBy(300, 400, 900, gap, edge, floor);  // neither has it: the larger of the two
    CHECK(!r.over && r.top == 708);
    r = hudlayout::roomBy(500, 400, 900, gap, edge, floor);
    CHECK(r.over && r.bottom == 492);
}
