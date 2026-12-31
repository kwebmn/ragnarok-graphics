#include "core/config.hpp"
#include "core/game_window.hpp"
#include "core/settings/ini_edit.hpp"
#include "test.hpp"

using namespace uagfx;

// The game's main window as uaRO.exe makes it: windowed or full screen, nothing else
TEST(gamewindow_knows_the_games_window) {
    CHECK(gamewindow::isGameWindow(0, 0x02C20000, false, false, false));  // clip children, caption, minimize box
    CHECK(gamewindow::isGameWindow(0, 0x02CA0000, false, false, false));  // and the system menu
    CHECK(gamewindow::isGameWindow(0, 0x80020000, false, false, false));  // full screen: a popup
    CHECK(!gamewindow::isGameWindow(0x8, 0x02C20000, false, false, false));
    CHECK(!gamewindow::isGameWindow(0, 0x02C20000, true, false, false));
    CHECK(!gamewindow::isGameWindow(0, 0x02C20000, false, true, false));
    CHECK(!gamewindow::isGameWindow(0, 0x02C20000, false, false, true));
    CHECK(!gamewindow::isGameWindow(0, 0x10CF0000, false, false, false));  // an overlapped window of another kind
}

TEST(gamewindow_plans_the_window) {
    const int work[4] = {0, 0, 1921, 1040};  // the work area: all but the taskbar
    gamewindow::Settings s;  // locked, no size of its own
    s.width = s.height = 0;
    CHECK_EQ(gamewindow::styleOf(s), 0x860A0000u);
    gamewindow::Plan p = gamewindow::plan(s, work, 16, 39);
    CHECK(p.style == 0x860A0000u && p.exStyle == 0 && p.place);
    CHECK(p.x == 0 && p.y == 0 && p.width == 1924 && p.height == 1040);  // the width up to 4, as ROExt
    s.width = 1600;  // the client's own dinput8.ini: both sizes set - they win over the work area
    s.height = 863;
    p = gamewindow::plan(s, work, 0, 0);  // a borderless window: no frame
    CHECK(p.place && p.x == 0 && p.y == 0 && p.width == 1600 && p.height == 863);
    s.width = s.height = 0;
    s.onTop = true;
    CHECK_EQ(gamewindow::plan(s, work, 16, 39).exStyle, 0x8u);  // WS_EX_TOPMOST
    s.lock = false;
    s.onTop = false;
    CHECK_EQ(gamewindow::styleOf(s), 0x06CA0000u);
    p = gamewindow::plan(s, work, 16, 39);  // no size of its own: the game's
    CHECK(p.style == 0x06CA0000u && !p.place);
    s.x = 100;
    s.y = 50;
    s.width = 1600;
    s.height = 863;
    p = gamewindow::plan(s, work, 16, 39);  // the client area 1600 x 863, the frame around it
    CHECK(p.place && p.x == 100 && p.y == 50 && p.width == 1616 && p.height == 902);
    s.height = 0;
    CHECK(!gamewindow::plan(s, work, 16, 39).place);  // one size alone: ignored
}

// 3.0.29-beta.33: [roext]'s window keys are [display]'s - a file of before is read as it was, and moved once
TEST(gamewindow_keys_from_roext_into_display) {
    const std::string old = "[display]\r\nmode = auto\r\nwindow_width = 0\r\n[roext]\r\nwindow_lock = 0\r\n"
                            "window_on_top = 1\r\nwindow_x = 10\r\nwindow_y = 20\r\nwindow_width = 1097\r\n"
                            "window_height = 617\r\nfree_cpu = 7\r\n";
    auto same = [](const Config& c) {
        const gamewindow::Settings& w = c.gameWindow;
        return !w.lock && w.onTop && w.x == 10 && w.y == 20 && w.width == 1097 && w.height == 617 &&
               c.roext.freeCpu == 7 && c.windowWidth == 0;
    };
    CHECK(same(parseConfig(old)));
    const std::string now = gamewindow::keysMoved(old);
    CHECK(same(parseConfig(now)));
    auto keys = settings::readIni(now);
    CHECK(keys["display.game_width"] == "1097" && keys["display.window_width"] == "0" && keys["roext.free_cpu"] == "7");
    CHECK(!keys.count("roext.window_width") && !keys.count("roext.window_lock"));
    CHECK(gamewindow::keysMoved(now) == now);
    const std::string back = gamewindow::keysBack(now);  // an older version put back
    keys = settings::readIni(back);
    CHECK(keys["roext.window_width"] == "1097" && keys["roext.window_lock"] == "0");
    CHECK(!keys.count("display.game_width"));
    CHECK(same(parseConfig(back)));
    CHECK(gamewindow::keysMoved("[ai]\nx = 1\n") == "[ai]\nx = 1\n");
}

TEST(gamewindow_display_wins_over_what_roext_had) {
    for (const char* ini : {"[display]\ngame_width = 1280\n[roext]\nwindow_width = 1600\n",
                            "[roext]\nwindow_width = 1600\n[display]\ngame_width = 1280\n"}) {
        CHECK_EQ(parseConfig(ini).gameWindow.width, 1280);
        CHECK_EQ(parseConfig(gamewindow::keysMoved(ini)).gameWindow.width, 1280);
    }
}
