// 3.0.11-beta.40: the hotbar (core/hotbar_panel) - its rows in both modes, the battle mode's button (3.0.11-beta.147:
// in the pencil's place), the mouse over it, its cells' picture and words, a cell's icon lifted and let go
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "core/hotbar_panel.hpp"
#include "core/hud_tip.hpp"
#include "core/pad_glyphs.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

bool inside(const panel::Box& outer, const panel::Box& inner) {
    return inner.x >= outer.x - 1e-3f && inner.y >= outer.y - 1e-3f && inner.x + inner.w <= outer.x + outer.w + 1e-3f &&
           inner.y + inner.h <= outer.y + outer.h + 1e-3f;
}

hotbar::Texts texts() {
    hotbar::Texts t;
    t.battle = "бойовий режим";
    t.battleHint = "літери — навички й предмети \xC2\xB7 Enter — чат";
    t.battleOn = "увімкнути бойовий режим";
    t.battleOff = "вимкнути бойовий режим";
    t.use = "клік — використати";
    t.noSp = "Немає SP \xC2\xB7 потрібно {1}, у вас {2}";
    t.notHere = "Не тут \xC2\xB7 {1}";
    t.reasons.assign(size_t(hotbar::NotHere::kCount), "");
    t.reasons[size_t(hotbar::NotHere::Teleport)] = "на цій карті телепорт заборонено";
    t.unlearned = "Персонаж не має цієї навички";
    return t;
}

hotbar::Show hovering(int cell) {
    hotbar::Show s;
    s.hover = cell;
    return s;
}

}  // namespace

TEST(hotbar_battle_rows_and_keys) {
    CHECK(hotbar::gameRow(0) == 1 && hotbar::gameRow(1) == 2 && hotbar::gameRow(2) == 0);
    CHECK(std::string(hotbar::battleKey(0, 0)) == "Q" && std::string(hotbar::battleKey(0, 8)) == "O");
    CHECK(std::string(hotbar::battleKey(1, 8)) == "L" && std::string(hotbar::battleKey(2, 0)) == "Z");
    CHECK(std::string(hotbar::battleKey(2, 7)) == "," && std::string(hotbar::battleKey(2, 8)) == ".");
    CHECK(hotbar::iconSide(hotbar::Mode::Normal, 1) == 32 && hotbar::iconSide(hotbar::Mode::Normal, 2) == 64);
}

// 3.0.26-beta.25 (R-USV3X7: «в описании на хотбаре кажется не все описание влезло в темный фон»): a skill learned
// past level 1 has a third line in its tip (the wheel's level) - the tip's dark box holds every line, over the bar (it
// grows up from where a two-line one ends) and under it (it grows down from where one starts)
TEST(hotbar_tip_box_holds_all_its_lines) {
    hotbar::Texts t = texts();
    t.wheel = "колесо — рівень (1–{1})";
    std::vector<hotbar::Cell> cells(9);
    cells[2].name = "Improve Concentration";
    cells[2].level = 10;
    cells[2].levelMost = 10;
    cells[3].name = "Double Strafe";
    cells[3].level = 1;
    cells[3].levelMost = 1;  // no wheel: two lines
    for (const bool below : {false, true}) {
        hotbar::Layout L = hotbar::layout(hotbar::Mode::Normal, 960, below ? 120 : 1070, 1.25f);
        if (below) hotbar::flip(L);
        const hotbar::View two = hotbar::view(L, cells, 0, hovering(3), t);
        const hotbar::View three = hotbar::view(L, cells, 0, hovering(2), t);
        CHECK(two.tipLines.size() == 2 && three.tipLines.size() == 3);
        for (const hotbar::View* v : {&two, &three})
            for (const hotbar::Plate& p : v->tipLines) CHECK(inside(v->tip, p.box));
        if (below) CHECK(std::abs(three.tip.y - two.tip.y) < 1e-3f);  // its top where a two-line one's is
        else CHECK(std::abs(three.tip.y + three.tip.h - two.tip.y - two.tip.h) < 1e-3f);  // its bottom
        CHECK(three.tip.h > two.tip.h);
    }
}

TEST(hotbar_layout) {
    const hotbar::Layout N = hotbar::layout(hotbar::Mode::Normal, 960, 1070, 1.0f);
    CHECK(N.cells.size() == 9 && N.rowLabels.empty() && N.header.w == 0);
    CHECK(std::abs(N.y + int(N.glass.y + N.glass.h) - 1070) <= 1);              // its bottom where asked
    CHECK(std::abs(N.x + int(N.glass.x + N.glass.w / 2) - 960) <= 1);          // its middle too
    CHECK(N.tipRoom.h > 0 && N.tipRoom.y + N.tipRoom.h <= N.glass.y + 1e-3f);  // the tips over it
    CHECK(N.row.x + N.row.w <= N.cells[0].x && N.toggle.x >= N.cells[8].x + N.cells[8].w);
    for (size_t i = 0; i < N.cells.size(); ++i) {
        CHECK(inside(N.glass, N.cells[i]) && N.cells[i].w == 48 && N.cells[i].h == 48);
        if (i) CHECK(N.cells[i].x > N.cells[i - 1].x + N.cells[i - 1].w && N.cells[i].y == N.cells[0].y);
    }
    const hotbar::Layout B = hotbar::layout(hotbar::Mode::Battle, 960, 1070, 1.0f);
    CHECK(B.cells.size() == 27 && B.rowLabels.size() == 3 && B.header.w > 0 && B.header.y < B.cells[0].y);
    for (int r = 0; r < 3; ++r)
        for (int c = 1; c < 9; ++c) {
            const panel::Box& a = B.cells[size_t(r * 9 + c - 1)];
            const panel::Box& b = B.cells[size_t(r * 9 + c)];
            CHECK(b.x > a.x && b.y == a.y && inside(B.glass, b));
        }
    CHECK(B.cells[9].y > B.cells[0].y && B.cells[18].y > B.cells[9].y);
    const hotbar::Layout N2 = hotbar::layout(hotbar::Mode::Normal, 1920, 2140, 2.0f);
    CHECK(N2.cells[0].w == 96 && std::fabs(N2.glass.w - 2 * N.glass.w) < 1.0f);
}

TEST(hotbar_mouse) {
    const hotbar::Layout N = hotbar::layout(hotbar::Mode::Normal, 960, 1070, 1.0f);
    for (int i = 0; i < 9; ++i) {
        const hotbar::Hit h = hotbar::hitTest(N, N.cells[size_t(i)].x + 24, N.cells[size_t(i)].y + 24);
        CHECK(h.part == hotbar::Part::Cell && h.cell == i);
    }
    CHECK(hotbar::hitTest(N, N.toggle.x + 4, N.toggle.y + 4).part == hotbar::Part::Toggle);
    CHECK(hotbar::hitTest(N, N.row.x + 4, N.row.y + 4).part == hotbar::Part::Body);
    CHECK(hotbar::hitTest(N, N.tipRoom.x + 4, N.tipRoom.y + 4).part == hotbar::Part::None);
    const hotbar::Layout B = hotbar::layout(hotbar::Mode::Battle, 960, 1070, 1.0f);
    const hotbar::Hit h = hotbar::hitTest(B, B.cells[20].x + 3, B.cells[20].y + 3);
    CHECK(h.part == hotbar::Part::Cell && h.cell == 20);
}

// The game's tables and the session's slots (win/hotbar reads them out of the client)
TEST(hotbar_tables_and_slots) {
    const std::map<std::string, std::string> t =
        hotbar::nameTable("//file start\r\n501#Red_Potion#\r\nAC_DOUBLE#Double_Strafe#\n\n#bad#\n601#Fly_Wing#");
    CHECK(t.size() == 3 && t.at("501") == "Red_Potion" && t.at("AC_DOUBLE") == "Double_Strafe");
    CHECK(t.at("601") == "Fly_Wing");
    CHECK(hotbar::spaced("Owl's_Eye") == "Owl's Eye" && hotbar::spaced("") == "");
    CHECK(hotbar::lowered("AC_DOUBLE") == "ac_double");
    const hotbar::Slot skill = hotbar::slotOf("##AC_DOUBLE");
    CHECK(skill.kind == hotbar::Slot::Kind::Skill && skill.id == "AC_DOUBLE");
    const hotbar::Slot item = hotbar::slotOf("501");
    CHECK(item.kind == hotbar::Slot::Kind::Item && item.id == "501");
    CHECK(hotbar::slotOf("").kind == hotbar::Slot::Kind::None);
    CHECK(hotbar::slotOf("nothing").kind == hotbar::Slot::Kind::None);
    CHECK(hotbar::slotOf("##").kind == hotbar::Slot::Kind::None);
}

// The server's rules over the map's flags (uAthena pc_isUseitem, skill_not_ok, db/skill_nocast_db.txt)
TEST(hotbar_not_here_rules) {
    using hotbar::NotHere;
    const auto item = [](const char* n) { return hotbar::slotOf(n); };
    const auto skill = [](const std::string& n) { return hotbar::slotOf("##" + n); };
    const std::vector<std::string> plain, noTp{"noteleport", "nomemo"}, war{"gvg"}, pvp{"pvp"};
    const std::vector<std::string> noReturn{"noreturn"}, noBranch{"nobranch"}, noSkill{"noskill", "nowarp"};
    CHECK(hotbar::notHere(item("601"), plain) == NotHere::No);
    CHECK(hotbar::notHere(item("601"), noTp) == NotHere::Teleport);
    CHECK(hotbar::notHere(item("601"), war) == NotHere::GuildWar);
    CHECK(hotbar::notHere(item("602"), noTp) == NotHere::No);
    CHECK(hotbar::notHere(item("602"), noReturn) == NotHere::Return);
    CHECK(hotbar::notHere(item("604"), noBranch) == NotHere::Branch);
    CHECK(hotbar::notHere(item("12103"), war) == NotHere::GuildWar);
    CHECK(hotbar::notHere(item("605"), war) == NotHere::GuildWar);
    CHECK(hotbar::notHere(item("501"), noSkill) == NotHere::No);
    CHECK(hotbar::notHere(skill("AL_TELEPORT"), noTp) == NotHere::Teleport);
    CHECK(hotbar::notHere(skill("AL_TELEPORT"), war) == NotHere::GuildWar);
    CHECK(hotbar::notHere(skill("AL_TELEPORT"), noSkill) == NotHere::No);  // the server lets it through noskill
    CHECK(hotbar::notHere(skill("AL_WARP"), noSkill) == NotHere::Warp);
    CHECK(hotbar::notHere(skill("WE_CALLPARTNER"), noTp) == NotHere::Call);
    CHECK(hotbar::notHere(skill("MC_VENDING"), noSkill) == NotHere::No);
    CHECK(hotbar::notHere(skill("AC_DOUBLE"), noSkill) == NotHere::Skills);
    CHECK(hotbar::notHere(skill("AC_DOUBLE"), war) == NotHere::No);
    CHECK(hotbar::notHere(skill("CG_HERMODE"), plain) == NotHere::OnlyGuildWar);
    CHECK(hotbar::notHere(skill("CG_HERMODE"), pvp) == NotHere::OnlyGuildWar);
    CHECK(hotbar::notHere(skill("CG_HERMODE"), war) == NotHere::No);
    CHECK(hotbar::notHere(skill("CG_HERMODE"), {"gvg_castle"}) == NotHere::No);  // a castle: its war unknown
    CHECK(hotbar::notHere(hotbar::slotOf(""), noSkill) == NotHere::No);
}

// 3.0.11-beta.117 (R-8YW96B: «при хотьбі по світу, час від часу панель скілів від Ф1 до Ф9 буквально на секунду
// зміщується в право і повертається назад»): a window over the bar's place moves it only once it has stood there 1.5 s
TEST(hotbar_moves_aside_only_for_a_window_that_stays) {
    hotbar::Settle settle;
    CHECK(!settle.settled(true, 10000, 1500));  // a window just came over its place
    CHECK(!settle.settled(true, 11000, 1500));
    CHECK(settle.settled(true, 11500, 1500));   // it stayed: the bar moves aside
    CHECK(!settle.settled(false, 11600, 1500));  // gone: back at once
    CHECK(!settle.settled(true, 11700, 1500));   // again: counted anew
    CHECK(settle.settled(true, 13200, 1500));
}

// 3.0.11-beta.125: when the pill's warning shows - a fall under 50 or to 10 or fewer its words 5 s, none left as long as
// it lasts; more again (a new stack) quiet at once; none worn nothing
TEST(hotbar_ammo_warns_as_it_falls) {
    CHECK(hotbar::ammoLevel(-1) == 0 && hotbar::ammoLevel(50) == 0 && hotbar::ammoLevel(49) == 1);
    CHECK(hotbar::ammoLevel(11) == 1 && hotbar::ammoLevel(10) == 2 && hotbar::ammoLevel(1) == 2);
    CHECK(hotbar::ammoLevel(0) == 3);
    hotbar::AmmoWarn w;
    CHECK(w.now(437, 1000) == 0);
    CHECK(w.now(49, 2000) == 1);   // under 50: told
    CHECK(w.now(45, 6900) == 1);   // its 5 s
    CHECK(w.now(44, 7000) == 0);   // then the count alone
    CHECK(w.now(10, 8000) == 2);   // 10 or fewer: told again
    CHECK(w.now(3, 13100) == 0);
    CHECK(w.now(0, 14000) == 3);   // none left
    CHECK(w.now(0, 40000) == 3);   // as long as it lasts
    CHECK(w.now(500, 41000) == 0); // a new stack: quiet
    CHECK(w.now(-1, 42000) == 0);
    hotbar::AmmoWarn login;
    CHECK(login.now(30, 1000) == 1);  // a few at the start: told too
    CHECK(login.now(400, 2000) == 0);  // more again: quiet at once
}

// 3.0.11-beta.129 (the owner «делай»: a sound when 10 arrows are left and when none are): a new warning's level once
// (`fresh`) - the sound's moment; the count not known a while (a map loading) changes nothing - the same stack low
// again is not told again
TEST(hotbar_ammo_warns_once_across_a_maps_loading) {
    hotbar::AmmoWarn w;
    CHECK(w.now(12, 1000) == 1 && w.fresh == 1);
    CHECK(w.now(11, 2000) == 1 && w.fresh == 0);
    CHECK(w.now(10, 3000) == 2 && w.fresh == 2);
    CHECK(w.now(-1, 4000) == 0 && w.fresh == 0);  // a map loading: not known
    CHECK(w.now(10, 5000) == 2 && w.fresh == 0);   // the same low: its words go on, not told again
    CHECK(w.now(0, 9000) == 3 && w.fresh == 3);
    CHECK(w.now(0, 9500) == 3 && w.fresh == 0);
    CHECK(w.now(300, 10000) == 0 && w.fresh == 0);  // a new stack
}

// 3.0.11-beta.147: the game's slot each shown cell keeps - the normal mode's of the row shown, the battle mode's rows
// Q, A, Z the game's 1, 2, 0 (whatever row the normal mode shows)
TEST(hotbar_cells_slots) {
    CHECK(hotbar::gameSlot(hotbar::Mode::Normal, 0, 0) == 0 && hotbar::gameSlot(hotbar::Mode::Normal, 2, 8) == 26);
    CHECK(hotbar::gameSlot(hotbar::Mode::Normal, 1, 3) == 12);
    CHECK(hotbar::gameSlot(hotbar::Mode::Battle, 2, 0) == 9);   // Q: the game's row 1
    CHECK(hotbar::gameSlot(hotbar::Mode::Battle, 0, 9) == 18);  // A: its row 2
    CHECK(hotbar::gameSlot(hotbar::Mode::Battle, 0, 26) == 8);  // «.»: its row 0
    CHECK(hotbar::gameSlot(hotbar::Mode::Normal, 0, 9) == -1 && hotbar::gameSlot(hotbar::Mode::Battle, 0, 27) == -1);
    CHECK(hotbar::gameSlot(hotbar::Mode::Normal, 0, -1) == -1);
}

// 3.0.11-beta.147 (the owner: «иногда панель сама двигается» - a click whose pointer slipped dragged the whole bar): a
// press on a cell's icon lifts it only held 0.25 s and moved 10 pixels x the scale - a quicker one, wherever it is let
// go, stays the pressed cell's click
TEST(hotbar_lift_click_or_drag) {
    hotbar::Lift l;
    hotbar::press(l, 3, 100, 50, 1000);
    CHECK(!hotbar::moved(l, 130, 50, 1148, 1.0f));  // R-VYV3AG: slipped in 148 ms - still a click
    CHECK(hotbar::moved(l, 130, 50, 1250, 1.0f));   // held on: lifted
    CHECK(hotbar::moved(l, 102, 50, 1300, 1.0f));   // and stays lifted back near
    hotbar::press(l, 4, 100, 50, 2000);
    CHECK(l.cell == 4 && !l.dragging);
    CHECK(!hotbar::moved(l, 109, 50, 2600, 1.0f));  // held still
    CHECK(!hotbar::moved(l, 118, 50, 2600, 2.0f));  // 18 px at scale 2: still
    CHECK(hotbar::moved(l, 121, 50, 2600, 2.0f));
    hotbar::Lift none;
    CHECK(!hotbar::moved(none, 500, 500, 99999, 1.0f));  // nothing pressed
}

// 3.0.11-beta.147: a lifted icon let go well off the bar (24 px x the scale past its glass) is taken off it
TEST(hotbar_away_from_the_bar) {
    const hotbar::Layout L = hotbar::layout(hotbar::Mode::Normal, 400, 200, 1.0f);
    CHECK(hotbar::away(L, -500, -400) && hotbar::away(L, L.glass.x + 100, L.glass.y - 30));
    CHECK(!hotbar::away(L, L.glass.x + 100, L.glass.y - 10));  // just over its edge
    CHECK(!hotbar::away(L, L.cells[2].x + 1, L.cells[2].y + 1));
}

// 3.0.11-beta.147: a lifted icon at the cursor - on a dark plate, a little faded; well off the bar a red badge with a
// minus at its top right (let go there - taken off the bar)
TEST(hotbar_lifted_icon_picture) {
    panel::Picture icon;
    icon.width = icon.height = 32;
    icon.px.assign(32 * 32, 0xFF3060C0u);
    const int side = hotbar::liftedSide(hotbar::Mode::Normal, 1.0f);
    CHECK(side >= 40 && side <= 56);
    const auto paint = [&](bool away) {
        panel::Picture p;
        p.width = p.height = side;
        p.px.assign(size_t(side) * size_t(side), 0u);
        hotbar::paintLifted(p, &icon, away, 1.0f);
        return p;
    };
    const auto red = [](const panel::Picture& q) {
        int n = 0;
        for (const uint32_t px : q.px) n += ((px >> 16) & 0xFF) > 0xA0 && ((px >> 8) & 0xFF) < 0x70;
        return n;
    };
    const panel::Picture near = paint(false), far = paint(true);
    const uint32_t c = near.px[size_t(side / 2) * size_t(side) + size_t(side / 2)];
    CHECK((c >> 24) > 0x80 && (c & 0xFF) > 0x60 && (c & 0xFF) < 0xC0);  // the icon there, a little faded
    CHECK(red(near) == 0 && red(far) > 20);
    CHECK(hotbar::liftedSide(hotbar::Mode::Normal, 2.0f) == 2 * side);
}


// 3.0.18-beta.217 (the owner on R-RASZHM: «а картинка у нас есть той шмотки?»): uaRO HD names the pictures of its
// own items 15001-15003 (Familiar Power ...) in data\english\idnum2itemresnametable.txt only - the language folder's
// table fills what data\'s lacks, an entry data\ has is never changed
TEST(hotbar_table_filled_from_the_language_folder) {
    auto table = hotbar::nameTable("501#Red_Potion#\n601#Fly_Wing#");
    const auto english = hotbar::nameTable("501#Other_Potion#\n15001#Familiar_Power#\n15002#Lycan_Fury#");
    CHECK_EQ(int(hotbar::fillMissing(table, english)), 2);
    CHECK(table.at("501") == "Red_Potion");  // data\'s own stays
    CHECK(table.at("15001") == "Familiar_Power");
    CHECK(table.at("15002") == "Lycan_Fury");
    CHECK_EQ(int(table.size()), 4);
    CHECK_EQ(int(hotbar::fillMissing(table, english)), 0);  // again: nothing new
}

// 3.0.18-beta.220 (R-BJZH75 «якщо навестись на що небудь ... то її змістить»): the bar moves aside for a window of
// the game's over its place, not for the name balloon under the cursor (class 0x696100, a line of words high)
TEST(hotbar_aside_for_windows_not_for_names) {
    CHECK(!hotbar::asideFor(0x696100, 40, 20, 1600, 900));   // the balloon «Stylist» under the cursor
    CHECK(!hotbar::asideFor(0x699000, 180, 22, 1600, 900));  // any one line high
    CHECK(hotbar::asideFor(0x699000, 280, 200, 1600, 900));  // a window
    CHECK(!hotbar::asideFor(0x699000, 1500, 200, 1600, 900));  // a screen's own (wider than 0.9 of it)
    CHECK(!hotbar::asideFor(0x699000, 300, 600, 1600, 900));   // or taller than 0.6
}

// 3.0.29-beta.86: the tip over everything (core/hud_tip), where the bar has laid it out
TEST(hotbar_its_tip_in_the_picture) {
    hotbar::Texts t = texts();
    t.wheel = "колесо — рівень (1–{1})";
    std::vector<hotbar::Cell> cells(9);
    cells[2].name = "Improve Concentration";
    cells[2].level = cells[2].levelMost = 10;
    hotbar::Layout L = hotbar::layout(hotbar::Mode::Normal, 960, 1070, 1.25f);
    hotbar::View v = hotbar::view(L, cells, 0, hovering(2), t);
    hudtip::Tip tip = hotbar::tipOf(L, v, 1920, 1080);
    CHECK(tip.lines.size() == 3 && tip.scale == 1.25f);
    CHECK(tip.box.x == float(L.x) + v.tip.x && tip.box.y == float(L.y) + v.tip.y && tip.box.w == v.tip.w);
    for (size_t i = 0; i < tip.lines.size(); ++i) {
        const hudtip::Line& l = tip.lines[i];
        CHECK(inside(panel::Box{0, 0, tip.box.w, tip.box.h}, l.box) && l.text == v.tipLines[i].text);
        CHECK(l.rgb == v.tipLines[i].rgb && l.bold == (i == 0) && l.px == (i ? 11.5f : 13.0f) * 1.25f);
        CHECK(l.box.w >= panel::wordsWidth(l.text, l.px, l.bold) - 1e-3f);
    }
    hotbar::Show button;
    button.hoverToggle = true;
    v = hotbar::view(L, cells, 0, button, t);
    tip = hotbar::tipOf(L, v, 1920, 1080);
    CHECK(tip.lines.size() == 1 && tip.lines[0].text == t.battleOn && !tip.lines[0].bold);
    CHECK(tip.box.y == float(L.y) + v.toggleTip.box.y);
    CHECK(inside(panel::Box{0, 0, tip.box.w, tip.box.h}, tip.lines[0].box));
    CHECK(hotbar::tipOf(L, hotbar::view(L, cells, 0, hotbar::Show{}, t), 1920, 1080).lines.empty());
    cells[8].name = "A potion of a very long name, longer than the whole bar with its glass and with what is beside it";
    L = hotbar::layout(hotbar::Mode::Normal, 1920 - L.w / 2, 1070, 1.25f);  // put at the screen's right edge
    tip = hotbar::tipOf(L, hotbar::view(L, cells, 0, hovering(8), t), 1920, 1080);
    CHECK(tip.box.w > float(L.w) && tip.box.x + tip.box.w <= 1920 && tip.box.x >= 0);
}
