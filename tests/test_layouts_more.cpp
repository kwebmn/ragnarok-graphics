// 3.0.27-beta.14 (RO Classic+ idea 11: «Раскладки интерфейса. Сетка и прилипание в «Interface layout»; заглушки для
// частей, которых сейчас нет; сохранить и передать раскладку файлом; своя раскладка для геймпада, включается сама; с
// геймпадом всё на четверть крупнее»)
#include <string>

#include "core/config.hpp"
#include "core/hud_layout.hpp"
#include "core/live_config.hpp"
#include "core/pad_layout.hpp"
#include "core/settings/schema.hpp"
#include "core/shared_files.hpp"
#include "core/theme_colours.hpp"
#include "test.hpp"

using namespace uagfx;
namespace hl = uagfx::hudlayout;

// The grid: a part let go stands on its lines - where it snapped to an edge (the screen's, another part's), that edge
TEST(layouts_grid_takes_the_place_where_nothing_snapped) {
    const hl::Snapped g = hl::onGrid(hl::Snapped{101, 47, -1, 300}, 32.0f);
    CHECK_EQ(g.x, 96);  // the nearest line of 32
    CHECK_EQ(g.y, 47);  // the edge it snapped to kept
    CHECK_EQ(g.guideX, 96);
    CHECK_EQ(g.guideY, 300);
    const hl::Snapped h = hl::onGrid(hl::Snapped{17, 15, -1, -1}, 32.0f);
    CHECK_EQ(h.x, 32);
    CHECK_EQ(h.y, 0);
    CHECK_EQ(hl::onGrid(hl::Snapped{17, 15, -1, -1}, 0.0f).x, 17);  // no grid: as it was
    CHECK_EQ(hl::onGrid(hl::Snapped{-20, 15, -1, -1}, 32.0f).x, -32);
}

// A part never on the screen yet (no party, no target, no MVP): its frame at its usual place and size to be put
TEST(layouts_placeholders_for_the_parts_not_seen) {
    for (int i = 0; i < hl::kParts; ++i) {
        const hl::Box b = hl::placeholderOf(hl::Part(i), 1.0f, 1920, 1080);
        CHECK(b.w > 40 && b.h > 20);
        CHECK(b.x >= 0 && b.y >= 0 && b.x + b.w <= 1920 && b.y + b.h <= 1080);
    }
    const hl::Box one = hl::placeholderOf(hl::Part::Party, 1.0f, 1920, 1080);
    const hl::Box two = hl::placeholderOf(hl::Part::Party, 2.0f, 3840, 2160);
    CHECK_EQ(two.w, one.w * 2);
    CHECK_EQ(two.x, one.x * 2);
    const hl::Box target = hl::placeholderOf(hl::Part::Target, 1.0f, 1920, 1080);
    CHECK(target.x + target.w / 2 > 860 && target.x + target.w / 2 < 1060);  // the target's card: the top middle
    CHECK(target.y < 200);
}

// A layout in a file of its own, to be given to a friend: what it is said in its first line, read back whole
TEST(layouts_in_a_file_of_their_own) {
    hl::Layout l{};
    l[size_t(hl::Part::Minimap)] = hl::Place{true, 2, -12.5f, 8.0f, 1.1f};
    l[size_t(hl::Part::Chat)].size = 1.3f;
    const std::string text = hl::fileText(l);
    CHECK(text.rfind("# uaRO", 0) == 0);
    const hl::Layout back = hl::parse(text);
    CHECK(back[size_t(hl::Part::Minimap)].moved);
    CHECK_EQ(back[size_t(hl::Part::Minimap)].anchor, 2);
    CHECK(back[size_t(hl::Part::Minimap)].dx < -12.4f && back[size_t(hl::Part::Minimap)].dx > -12.6f);
    CHECK(back[size_t(hl::Part::Chat)].size > 1.29f && !back[size_t(hl::Part::Chat)].moved);
    CHECK(!hl::fileText(hl::Layout{}).empty());  // the parts in their own places: a file too
    CHECK_EQ(sharedfiles::datedName("layout", 2026, 12, 7, 1, 5), std::string("layout 2026-12-07 01-05.txt"));
    CHECK(sharedfiles::ownTxt("layout 2026-12-07 01-05.txt"));
    CHECK(sharedfiles::ownTxt("Моя.TXT"));
    CHECK(!sharedfiles::ownTxt("a\\b.txt"));
    CHECK(!sharedfiles::ownTxt("c:x.txt"));
    CHECK(!sharedfiles::ownTxt(".txt"));
    CHECK_EQ(themecolours::fileName(2026, 12, 7, 1, 5), std::string("theme 2026-12-07 01-05.txt"));
}

// The controller's side: its layout and size once played with it 3 s, back after 3 s of the keys and the mouse
TEST(layouts_the_controller_s_side_settles) {
    padlayout::Side s;
    CHECK(!s.pad(false, 1000));
    CHECK(!s.pad(true, 2000));  // the controller just taken: not yet
    CHECK(!s.pad(true, 4900));
    CHECK(s.pad(true, 5000));   // 3 s on it
    CHECK(s.pad(false, 6000));  // a key or the mouse: not at once
    CHECK(s.pad(true, 7000));   // on the controller again: the time begins anew
    CHECK(s.pad(false, 8000));
    CHECK(s.pad(false, 10900));
    CHECK(!s.pad(false, 11000));
    CHECK_EQ(padlayout::padPath("C:\\g\\uaro-graphics\\hud-layout.txt"),
             std::string("C:\\g\\uaro-graphics\\hud-layout-pad.txt"));
    CHECK_EQ(padlayout::padPath("x\\layouts\\6162.txt"), std::string("x\\layouts\\6162-pad.txt"));
    CHECK(padlayout::bigger(1.0f, true) > 1.249f && padlayout::bigger(1.0f, true) < 1.251f);
    CHECK_EQ(padlayout::bigger(0.8f, false), 0.8f);
}

// Each its own switch, off by default; the rows in «Головне»; at once, the game running
TEST(layouts_off_by_default_and_their_rows) {
    const Config c = parseConfig("");
    CHECK(!c.layoutGrid && !c.layoutPlaceholders && !c.padLayout && !c.padBigger);
    CHECK_EQ(c.layoutGridStep, 32);
    CHECK(c.layoutFile.empty());
    const Config on = parseConfig(
        "[interface]\nlayout_grid = 1\nlayout_grid_step = 16\nlayout_placeholders = 1\npad_layout = 1\n"
        "pad_bigger = 1\nlayout_file = Моя.txt\n");
    CHECK(on.layoutGrid && on.layoutPlaceholders && on.padLayout && on.padBigger);
    CHECK_EQ(on.layoutGridStep, 16);
    CHECK_EQ(on.layoutFile, std::string("Моя.txt"));
    CHECK_EQ(parseConfig("[interface]\nlayout_grid_step = 500\n").layoutGridStep, 32);  // out of its range: as shipped
    const LiveUpdate u = liveUpdate(c, on);
    CHECK(u.next.layoutGrid && u.next.layoutPlaceholders && u.next.padLayout && u.next.padBigger);
    CHECK_EQ(u.next.layoutGridStep, 16);
    CHECK_EQ(u.next.layoutFile, std::string("Моя.txt"));
    CHECK(u.waiting.empty());
    for (const char* key : {"interface.layout_grid", "interface.layout_grid_step", "interface.layout_placeholders",
                            "interface.layout_file", "interface.pad_layout", "interface.pad_bigger"}) {
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface);
        CHECK(appliesNow(key));
    }
    const Config classic = classicLook(on);
    CHECK(!classic.padBigger && !classic.padLayout && !classic.layoutGrid && !classic.layoutPlaceholders);
}
