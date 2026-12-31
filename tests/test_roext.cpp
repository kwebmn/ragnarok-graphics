// 3.0.1-beta.8: ROExt's work (the client's dinput8.dll) in the driver - core/roext: its settings as ROExt reads
// dinput8.ini, the game's window it makes, the messages it changes.
#include <string>
#include <vector>

#include "core/roext.hpp"
#include "core/settings/ini_edit.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// The uaRO client's own dinput8.ini (uaRO.zip), its comments shortened
const char* kClientIni =
    "; Configuration defaults for ROExt.\r\n[ROExt]\r\n\r\n; Release CPU when RO window is inactive.\r\n"
    "AutoFreeCPU = 4\r\nMinimizeKey = 0\r\nRemapMouseButtons = 0\r\nRemapAltF4 = 0\r\nWindowOnTop = 0\r\n"
    "WindowLock = 1\r\nWindowPosX = 0\r\nWindowPosY = 0\r\nWindowWidth = 1600\r\nWindowHeight = 863\r\n"
    "; 65001 (UTF-8) makes client work with all languages at the same time.\r\nCodePage = -1\r\n";

roext::Message msg(uint32_t message, uint32_t wParam, int32_t lParam = 0) { return {message, wParam, lParam}; }

}  // namespace

TEST(roext_reads_dinput8_ini_as_roext) {
    const roext::Settings c = roext::fromDinput8Ini(kClientIni);
    const gamewindow::Settings cw = roext::windowFromDinput8Ini(kClientIni);
    CHECK(cw.lock && !cw.onTop && !c.mouseButtons && !c.altF4 && !c.minimizeKey);
    CHECK(c.freeCpu == 4 && c.codePage == -1);
    CHECK(cw.width == 1600 && cw.height == 863 && cw.x == 0 && cw.y == 0);
    // a key not there: ROExt's own default (its mouse buttons on, 250 ms), case of no matter, the width up to 4
    const roext::Settings d = roext::fromDinput8Ini("[roext]\nwindowwidth = 1601\nWindowHeight=700 ; a note\n");
    const gamewindow::Settings dw =
        roext::windowFromDinput8Ini("[roext]\nwindowwidth = 1601\nWindowHeight=700 ; a note\n");
    CHECK(dw.lock && d.mouseButtons && d.freeCpu == 250 && d.codePage == -1);
    CHECK(dw.width == 1604 && dw.height == 700);
    CHECK(roext::fromDinput8Ini("[ROExt]\nAutoFreeCPU = 0\n").freeCpu == 0);
    CHECK(roext::fromDinput8Ini("[ROExt]\nAutoFreeCPU = 1\n").freeCpu == 250);
    CHECK(roext::fromDinput8Ini("[ROExt]\nAutoFreeCPU = -5\n").freeCpu == 250);
    CHECK(roext::fromDinput8Ini("[ROExt]\nCodePage = 65001\nRemapAltF4 = 2\n").codePage == 65001);
    CHECK(roext::fromDinput8Ini("[ROExt]\nRemapAltF4 = 2\n").altF4);  // anything but 0 is on
    CHECK(roext::windowFromDinput8Ini("[Other]\nWindowLock = 0\n").lock);  // another section's: not ROExt's
    CHECK(roext::windowFromDinput8Ini("[ROExt]\nWindowLock =\n").lock);  // an empty value: the default
    CHECK(!roext::windowFromDinput8Ini("[ROExt]\nWindowLock = 0 ; off\n").lock);
    CHECK(roext::fromDinput8Ini("").mouseButtons);  // no file: ROExt's own defaults
}

TEST(roext_settings_go_into_uaro_graphics_ini) {
    roext::Settings s;
    gamewindow::Settings w;
    CHECK(w.width == 1600 && w.height == 863);  // the client's own dinput8.ini
    w.lock = false;
    s.mouseButtons = true;
    s.freeCpu = 10;
    s.codePage = 1251;
    w.width = 1280;
    std::vector<settings::IniEdit> edits;
    for (const auto& kv : gamewindow::iniValues(w)) edits.push_back({"display", kv.first, kv.second});
    for (const auto& kv : roext::iniValues(s)) edits.push_back({"roext", kv.first, kv.second});
    const std::string ini = settings::applyIniEdits("", edits);
    const auto keys = settings::readIni(ini);
    CHECK_EQ(keys.at("display.window_lock"), std::string("0"));
    CHECK_EQ(keys.at("roext.mouse_buttons"), std::string("1"));
    CHECK_EQ(keys.at("roext.free_cpu"), std::string("10"));
    CHECK_EQ(keys.at("roext.code_page"), std::string("1251"));
    CHECK_EQ(keys.at("display.game_width"), std::string("1280"));
    CHECK(keys.count("roext.alt_f4") && keys.count("roext.minimize_key") && keys.count("display.window_on_top"));
    CHECK(keys.count("display.window_x") && keys.count("display.window_y") && keys.count("display.game_height"));
}

TEST(roext_waits_behind_another_window_but_not_while_a_map_loads) {
    CHECK_EQ(roext::freeCpuMs(4, false, false), 4);
    CHECK_EQ(roext::freeCpuMs(4, true, false), 0);   // in front
    CHECK_EQ(roext::freeCpuMs(0, false, false), 0);  // switched off
    CHECK_EQ(roext::freeCpuMs(4, false, true), 0);   // 3.0.27-beta.69: a map's start, some 101 pictures long
}

TEST(roext_changes_the_messages) {
    roext::Settings s;  // the client's: nothing remapped
    roext::Message m = msg(0x207, 0x10);  // the middle button down
    CHECK(roext::transform(m, s, false) && m.message == 0x207u);
    m = msg(0x100, 0x91);  // Scroll Lock: dropped, always
    CHECK(!roext::transform(m, s, false));
    m = msg(0x101, 0x91);
    CHECK(!roext::transform(m, s, false));
    m = msg(0x100, 'W');
    CHECK(roext::transform(m, s, true) && m.message == 0x100u);  // Ctrl+W: as it is
    m = msg(0x104, 0x73, 0x20000000);
    CHECK(roext::transform(m, s, false) && m.message == 0x104u);  // Alt+F4: as it is
    s.mouseButtons = s.altF4 = s.minimizeKey = true;
    m = msg(0x207, 0x10, 0x00500040);  // middle down -> F24 down, the place kept
    CHECK(roext::transform(m, s, false) && m.message == 0x100u && m.wParam == 0x87u && m.lParam == 0x00500040);
    m = msg(0x208, 0);
    CHECK(roext::transform(m, s, false) && m.message == 0x101u && m.wParam == 0x87u);
    m = msg(0x20B, 0x00010020);  // X1 down -> F23
    CHECK(roext::transform(m, s, false) && m.message == 0x100u && m.wParam == 0x86u);
    m = msg(0x20C, 0x00010000);  // X1 up (its MK_XBUTTON1 gone) -> F23 up as well
    CHECK(roext::transform(m, s, false) && m.message == 0x101u && m.wParam == 0x86u);
    m = msg(0x20B, 0x00020040);  // X2 -> F22
    CHECK(roext::transform(m, s, false) && m.message == 0x100u && m.wParam == 0x85u);
    m = msg(0x209, 0x10);  // a double click: as it is
    CHECK(roext::transform(m, s, false) && m.message == 0x209u);
    m = msg(0x100, 'W');  // Ctrl+W: minimized
    CHECK(roext::transform(m, s, true) && m.message == 0x112u && m.wParam == 0xF020u && m.lParam == -1);
    m = msg(0x100, 'W');  // W alone: a W
    CHECK(roext::transform(m, s, false) && m.message == 0x100u && m.wParam == uint32_t('W'));
    m = msg(0x104, 0x73, 0x20000000);  // Alt+F4 -> F4
    CHECK(roext::transform(m, s, false) && m.message == 0x100u && m.wParam == 0x73u);
    m = msg(0x105, 0x73, 0x20000000);
    CHECK(roext::transform(m, s, false) && m.message == 0x101u);
    m = msg(0x105, 0x2C, 0x20000000);  // Alt+Print Screen -> Alt+F4: closes
    CHECK(roext::transform(m, s, false) && m.message == 0x104u && m.wParam == 0x73u);
    m = msg(0x104, 0x12, 0x20000000);  // Alt itself: as it is
    CHECK(roext::transform(m, s, false) && m.message == 0x104u && m.wParam == 0x12u);
}
