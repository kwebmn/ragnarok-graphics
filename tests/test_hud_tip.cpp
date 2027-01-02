// 3.0.29-beta.86 (seen live 2.01.2027: the folded character block's words lay under the mercenary's block): what a
// panel says of the thing pointed at (core/hud_tip) - a box round its words, under the panel or over it, on the screen
#include <cmath>
#include <string>
#include <vector>

#include "core/hud_tip.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
const std::vector<std::string> kWords = {"Base 47 \xC2\xB7 Job 33", "Weight 849 / 2 630 \xC2\xB7 32 %", "Alt+V"};
}

TEST(hud_tip_a_box_round_its_words) {
    for (const float s : {1.0f, 1.14f, 1.75f})
        for (const bool bold : {false, true}) {
            const hudtip::Tip t = hudtip::of(kWords, s, bold);
            CHECK(t.scale == s && t.lines.size() == 3 && t.box.x == 0 && t.box.y == 0);
            float from = 3 * s;
            for (const hudtip::Line& l : t.lines) {
                CHECK(l.box.x >= 8 * s && l.box.x + l.box.w <= t.box.w - 8 * s);
                CHECK(l.box.y >= from && l.box.y + l.box.h <= t.box.h - 3 * s);
                CHECK(l.box.w >= panel::wordsWidth(l.text, l.px, l.bold) && l.px == 13 * s && l.box.h >= l.px * 1.2f);
                from = l.box.y + l.box.h - 0.01f;
            }
            CHECK(t.lines[0].bold && t.lines[1].bold == bold && t.lines[2].bold == bold);
            CHECK(t.lines[0].rgb == hudtip::kName && t.lines[1].rgb == hudtip::kMore);
            CHECK(t.box.w == std::ceil(t.box.w) && t.box.h == std::ceil(t.box.h));
        }
    CHECK(hudtip::of({}, 1).lines.empty() && hudtip::of({}, 1).box.w == 0);
}

TEST(hud_tip_under_its_panel_over_it_at_the_screens_foot) {
    hudtip::Tip t = hudtip::of(kWords, 1);
    const float h = t.box.h;
    hudtip::under(t, {10, 10, 300, 74}, 48, 1920, 1080);
    CHECK(t.box.x == 48 && t.box.y == 90 && t.box.h == h);
    hudtip::under(t, {10, 1006, 300, 74}, 48, 1920, 1080);  // the screen's foot: over the panel, as far from it
    CHECK(t.box.y + h == 1000 && t.box.x == 48);
    const float last = 1080 - 6 - h;  // the lowest foot of a panel with room for it under
    hudtip::under(t, {10, last - 74, 300, 74}, 48, 1920, 1080);
    CHECK(t.box.y == last + 6);
    hudtip::under(t, {10, last - 73, 300, 74}, 48, 1920, 1080);
    CHECK(t.box.y + h == last - 73 - 6);
    hudtip::Tip large = hudtip::of(kWords, 1.75f);
    hudtip::under(large, {10, 10, 300, 74}, 48, 1920, 1080);
    CHECK(large.box.y == 84 + 6 * 1.75f);
    hudtip::under(large, {10, 1006, 300, 74}, 48, 1920, 1080);
    CHECK(large.box.y + large.box.h == 1006 - 6 * 1.75f);
}

TEST(hud_tip_on_the_other_side_where_there_is_no_room) {
    const panel::Box column{1850, 300, 42, 400};
    hudtip::Tip t = hudtip::of(kWords, 1);
    const float w = t.box.w, h = t.box.h;
    const auto at = [&](const panel::Box& by, float x, float y) {
        t.box.x = x, t.box.y = y;
        hudtip::keep(t, by, 1920, 1080);
        return t.box;
    };
    panel::Box b = at(column, 1850 - 6 - w, 320);  // the buffs' column at the right edge: left of it
    CHECK(b.x == 1850 - 6 - w && b.y == 320);
    b = at({10, 300, 42, 400}, 10 - 6 - w, 320);  // put at the left edge: right of it
    CHECK(b.x == 10 + 42 + 6 && b.y == 320 && b.w == w && b.h == h);
    b = at({1500, 1030, 380, 42}, 1600, 1030 + 42 + 8);  // a row at the foot: over it
    CHECK(b.x == 1600 && b.y == 1030 - 8 - h);
    b = at(column, 1800, 320);  // one over its panel, past the edge: moved in, not to another side
    CHECK(b.x == 1920 - w && b.y == 320);
}

TEST(hud_tip_whole_on_the_screen) {
    hudtip::Tip t = hudtip::of(kWords, 1);
    hudtip::under(t, {1800, 10, 110, 74}, 1800, 1920, 1080);
    CHECK(t.box.x + t.box.w == 1920 && t.box.y == 90);
    hudtip::under(t, {-20, 10, 110, 74}, -20, 1920, 1080);
    CHECK(t.box.x == 0);
    hudtip::under(t, {0, 0, 300, 1080}, 0, 1920, 1080);  // a panel as tall as the screen
    CHECK(t.box.y >= 0 && t.box.y + t.box.h <= 1080);
    hudtip::under(t, {0, 0, 300, 40}, 0, 60, 20);  // a screen smaller than it
    CHECK(t.box.x == 0 && t.box.y == 0);
}
