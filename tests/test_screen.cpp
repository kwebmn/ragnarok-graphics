#include <algorithm>
#include "core/config.hpp"
#include "core/settings/screen.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::settings;

namespace {

// The user's monitor: 4K at 175 %, the task bar 72 real pixels high.
MonitorInfo fourK() {
    MonitorInfo m;
    m.primary = true;
    m.pixels = {3840, 2160};
    m.work = {3840, 2088};
    m.scale = 175;
    m.refresh = 120;
    return m;
}

MonitorInfo fullHd() {
    MonitorInfo m;
    m.pixels = {1920, 1080};
    m.work = {1920, 1040};
    m.scale = 100;
    return m;
}

ScreenChoice window(int w, int h, int ui, int monitor = 0) {
    ScreenChoice c;
    c.show = Show::Window;
    c.window = {w, h};
    c.ui = ui;
    c.monitor = monitor;
    return c;
}

ScreenChoice fullscreen(int ui, int monitor = 0) {
    ScreenChoice c;
    c.show = Show::Fullscreen;
    c.ui = ui;
    c.monitor = monitor;
    return c;
}

}  // namespace

TEST(screen_the_users_window_keeps_the_games_own_window) {
    // In a window, 3360x1890 at 175 % on a 175 % monitor: the game draws 1920x1080, ROExt or uaRO Pad keep the window.
    const ScreenPlan p = planScreen(window(3360, 1890, 175), {fourK()}, {}, {});
    CHECK(p.problem == ScreenProblem::None);
    CHECK(p.game == (Size{1920, 1080}));
    CHECK(!p.fullscreen);
    CHECK(p.writesIni);
    CHECK(p.mode == DisplayMode::Auto);
    CHECK(p.iniWindow == (Size{0, 0}));
    CHECK(!p.writesRoext);
    CHECK(std::abs(p.s - 1.75) < 0.001);
    CHECK(!integerScale(p.s));
}

TEST(screen_a_bigger_interface_in_the_same_window_is_our_window) {
    const ScreenPlan p = planScreen(window(3360, 1890, 200), {fourK()}, {}, {});
    CHECK(p.problem == ScreenProblem::None);
    CHECK(p.game == (Size{1680, 945}));
    CHECK(p.mode == DisplayMode::Window);
    CHECK(p.iniWindow == (Size{1920, 1080}));  // W / d: the window in the game's own pixels
    CHECK(integerScale(p.s));
}

TEST(screen_full_screen_divides_the_monitor_by_the_interface_size) {
    const ScreenPlan a = planScreen(fullscreen(175), {fourK()}, {}, {});
    CHECK(a.problem == ScreenProblem::None);
    CHECK(a.fullscreen);
    CHECK(a.game == (Size{2194, 1234}));
    CHECK(a.mode == DisplayMode::Auto);
    const ScreenPlan b = planScreen(fullscreen(200), {fourK()}, {}, {});
    CHECK(b.game == (Size{1920, 1080}));
    CHECK(integerScale(b.s));
    const ScreenPlan c = planScreen(fullscreen(100), {fourK()}, {}, {});
    CHECK(c.game == (Size{3840, 2160}));  // no limit on the game's size in full screen (registry.md §2)
}

TEST(screen_a_second_monitor_is_our_window_there) {
    // At 100 % on a 100 % second monitor: the game's window is made on the main one, so our window moves it.
    const ScreenPlan p = planScreen(window(1600, 900, 100, 1), {fourK(), fullHd()}, {}, {});
    CHECK(p.problem == ScreenProblem::None);
    CHECK(p.mode == DisplayMode::Window);
    CHECK_EQ(p.monitor, 1);
    CHECK(p.iniWindow == (Size{1600, 900}));
    const ScreenPlan f = planScreen(fullscreen(100, 1), {fourK(), fullHd()}, {}, {});
    CHECK(f.game == (Size{1920, 1080}));
    CHECK_EQ(f.monitor, 1);
}

TEST(screen_refuses_windows_that_do_not_fit) {
    // The window itself is taller than the work area.
    CHECK(planScreen(window(3840, 2160, 175), {fourK()}, {}, {}).problem == ScreenProblem::TooBig);
    // The window fits, but the game's own window (2240x1260 logical with its frame) is larger than the main monitor's
    // work area of 2194x1193 logical: Windows would cut it.
    CHECK(planScreen(window(2240, 1260, 100), {fourK()}, {}, {}).problem == ScreenProblem::TooBig);
    CHECK(planScreen(window(1024, 768, 300), {fourK()}, {}, {}).problem == ScreenProblem::TooSmall);
    CHECK(planScreen(window(0, 768, 175), {fourK()}, {}, {}).problem == ScreenProblem::BadNumber);
    CHECK(planScreen(fullscreen(99), {fourK()}, {}, {}).problem == ScreenProblem::BadNumber);
    CHECK(planScreen(fullscreen(401), {fourK()}, {}, {}).problem == ScreenProblem::BadNumber);
    CHECK(planScreen(fullscreen(175), {}, {}, {}).problem == ScreenProblem::BadNumber);
}

TEST(screen_roext_gets_the_same_size_in_a_window) {
    RoextWindow roext;
    roext.active = true;
    roext.lock = true;
    CHECK(planScreen(window(3360, 1890, 175), {fourK()}, roext, {}).writesRoext);
    CHECK(!planScreen(fullscreen(175), {fourK()}, roext, {}).writesRoext);
    roext.lock = false;
    CHECK(!planScreen(window(3360, 1890, 175), {fourK()}, roext, {}).writesRoext);
    roext.size = {1600, 863};
    CHECK(planScreen(window(3360, 1890, 175), {fourK()}, roext, {}).writesRoext);
    roext.active = false;  // a renamed ROExt (dinput.dll.bak) reads nothing
    CHECK(!planScreen(window(3360, 1890, 175), {fourK()}, roext, {}).writesRoext);
}

TEST(screen_offers_window_sizes_that_fit) {
    const std::vector<Size> sizes = windowSizes(fourK(), {});
    CHECK(!sizes.empty());
    CHECK(sizes[0] == (Size{3591, 2020}));  // the largest 16:9 window under the task bar
    bool users = false;
    for (Size s : sizes) {
        users = users || s == Size{3360, 1890};
        CHECK(s.width + 28 <= 3840 && s.height + 68 <= 2088);
    }
    CHECK(users);
    for (const Size s : {Size{2560, 1440}, Size{1920, 1080}, Size{1366, 768}, Size{1280, 720}}) {
        CHECK(std::find(sizes.begin(), sizes.end(), s) != sizes.end());
        // kept in Windows' points and read back as picked
        ScreenChoice c;
        c.window = s, c.ui = 125;
        const ScreenPlan p = planScreen(c, {fourK()}, {}, {});
        CHECK(pixelsOf(p.iniWindow, 175) == s);
    }
    const std::vector<Size> small = windowSizes(fullHd(), {});
    CHECK(small[0] == (Size{1780, 1001}));  // 1040 - 39 high, 16:9
    for (Size s : small) CHECK(s != (Size{1920, 1080}));
}

// 3.0.29-beta.29 (the owner 31.12: the window's size «непонятно выбирать»): how much of the screen a window takes, and
// only the interface sizes the window has the room for
TEST(screen_window_share_and_interface_sizes) {
    CHECK_EQ(widthShare({2240, 1260}, fourK()), 58);
    CHECK_EQ(widthShare({3840, 2160}, fourK()), 100);
    CHECK_EQ(widthShare({0, 0}, fourK()), 0);
    const auto ui = [](Size w, const MonitorInfo& m) {
        ScreenChoice c;
        c.window = w;
        return uiChoices(c, {m}, {}, {});
    };
    // 100 %: a game of 2240x1260 in Windows' own 2194x1193 - it did not start; 300 %: 747x420 under the least
    CHECK(ui({2240, 1260}, fourK()) == (std::vector<int>{125, 150, 175, 200, 250}));
    CHECK(ui({640, 480}, fullHd()) == std::vector<int>{100});
}

// 3.0.29-beta.29: whatever is picked or typed, the game starts with what comes of it
TEST(screen_settled_always_starts) {
    const std::vector<std::vector<MonitorInfo>> all{{fourK()}, {fullHd()}, {fourK(), fullHd()}, {fullHd(), fourK()}};
    for (const std::vector<MonitorInfo>& monitors : all)
        for (const Show show : {Show::Window, Show::Fullscreen})
            for (const int w : {0, 1, 640, 1000, 1920, 2560, 3840, 90000})
                for (const int h : {0, 5, 480, 1080, 2160, 90000})
                    for (const int u : {0, 100, 130, 175, 300, 400, 9999})
                        for (int at = -1; at < 3; ++at) {
                            ScreenChoice c;
                            c.show = show, c.monitor = at, c.ui = u, c.window = {w, h};
                            const ScreenChoice s = settled(c, monitors, {}, {});
                            CHECK(planScreen(s, monitors, {}, {}).problem == ScreenProblem::None);
                            CHECK(settled(s, monitors, {}, {}) == s);
                        }
    ScreenChoice good;
    good.window = {2240, 1260}, good.ui = 175;
    CHECK(settled(good, {fourK()}, {}, {}) == good);  // what works stays
    good.ui = 100;
    const ScreenChoice s = settled(good, {fourK()}, {}, {});
    CHECK(s.window == good.window && s.ui == 125);
    MonitorInfo tiny = fullHd();
    good.window = {1000, 90000};  // a strip no interface suits: a window all the same
    CHECK(settled(good, {fourK()}, {}, {}).show == Show::Window);
    tiny.work = {600, 400};  // no window has room
    CHECK(settled(good, {tiny}, {}, {}).show == Show::Fullscreen);
}

TEST(screen_first_run_takes_the_largest_standard_window) {
    CHECK(defaultWindow(fourK(), {}) == (Size{3360, 1890}));  // 1920x1080 at 175 %
    CHECK(defaultWindow(fullHd(), {}) == (Size{1600, 900}));  // 1920x1080 does not fit above the task bar
    MonitorInfo tiny = fullHd();
    tiny.work = {800, 560};
    CHECK(defaultWindow(tiny, {}) == (Size{0, 0}));
}

TEST(screen_now_reads_what_the_game_will_get) {
    const Config defaults;
    // The user's PC: a window of 1920x1080, mode = auto, uaRO Pad instead of ROExt.
    const ScreenNow a = currentScreen(false, {1920, 1080}, defaults, {}, {fourK()});
    CHECK(a.choice.show == Show::Window);
    CHECK(a.choice.window == (Size{3360, 1890}));
    CHECK_EQ(a.choice.ui, 175);
    CHECK(a.game == (Size{1920, 1080}));
    CHECK(!a.roextOverride);
    // An active ROExt with its own size is stronger than the registry.
    RoextWindow roext;
    roext.active = true;
    roext.size = {1600, 863};
    const ScreenNow b = currentScreen(false, {1920, 1080}, defaults, roext, {fourK()});
    CHECK(b.roextOverride);
    CHECK(b.game == (Size{1600, 863}));
    CHECK(b.choice.window == (Size{2800, 1510}));
    // WindowLock without a size covers the work area.
    roext.size = {};
    roext.lock = true;
    CHECK(currentScreen(false, {1920, 1080}, defaults, roext, {fourK()}).game == (Size{2194, 1193}));
    // Full screen.
    const ScreenNow f = currentScreen(true, {2194, 1234}, defaults, {}, {fourK()});
    CHECK(f.choice.show == Show::Fullscreen);
    CHECK_EQ(f.choice.ui, 175);
    // Our window of 1920x1080 logical around a 1680x945 game.
    Config ours;
    ours.mode = DisplayMode::Window;
    ours.windowWidth = 1920;
    ours.windowHeight = 1080;
    const ScreenNow w = currentScreen(false, {1680, 945}, ours, {}, {fourK()});
    CHECK(w.choice.window == (Size{3360, 1890}));
    CHECK_EQ(w.choice.ui, 200);
    // planScreen of what the page starts from writes the same again.
    const ScreenPlan again = planScreen(a.choice, {fourK()}, {}, {});
    CHECK(again.game == (Size{1920, 1080}));
    CHECK(again.mode == DisplayMode::Auto);
}

TEST(screen_game_size_in_a_window_is_rounded_as_the_plan) {
    CHECK(gameSize({3360, 1890}, 175) == (Size{1920, 1080}));
    CHECK(gameSize({2560, 1440}, 175) == (Size{1463, 823}));  // 1462.9 x 822.9: rounded, not cut
    ScreenChoice c;
    c.window = {2560, 1440};
    c.ui = 175;
    CHECK(planScreen(c, {fourK()}, RoextWindow{}, Frame{}).game == gameSize(c.window, c.ui));
}

// 3.0.13-beta.6 (the owner's pick 19 of «50 идей»): windows down to 640x480 offered for several games side by side,
// never the first run's own
TEST(screen_offers_small_windows_for_several_games) {
    const std::vector<Size> sizes = windowSizes(fullHd(), {});
    const auto has = [&](Size w) { return std::find(sizes.begin(), sizes.end(), w) != sizes.end(); };
    CHECK(has(Size{960, 540}) && has(Size{800, 600}) && has(Size{640, 480}));
    CHECK(sizes.back() == (Size{640, 480}));  // the smallest last
    CHECK(defaultWindow(fullHd(), {}) == (Size{1600, 900}));
}

// 3.0.22-beta.35 (the owner 20.11, «У вікні» at his 175 %: «нету такой штуки как полоски сверху чтобы можно было
// перетаскивать его»): a window chosen here keeps its frame - ROExt's WindowLock goes off with its size (the sizes
// offered fit with the frame); full screen, an unlocked ROExt and a ROExt nobody reads are left as they are
TEST(screen_a_window_turns_roext_s_lock_off) {
    RoextWindow roext;
    roext.active = true;
    roext.lock = true;
    const ScreenPlan p = planScreen(window(3570, 2008, 175), {fourK()}, roext, {});
    CHECK(p.problem == ScreenProblem::None && p.writesRoext && p.unlocks);
    CHECK(planScreen(window(3360, 1890, 200), {fourK()}, roext, {}).unlocks);  // our window: its frame too
    CHECK(!planScreen(fullscreen(175), {fourK()}, roext, {}).unlocks);
    roext.lock = false;
    roext.size = {1600, 863};
    CHECK(!planScreen(window(3360, 1890, 175), {fourK()}, roext, {}).unlocks);  // off already
    roext.active = false;
    roext.lock = true;
    CHECK(!planScreen(window(3360, 1890, 175), {fourK()}, roext, {}).unlocks);  // nobody reads it
}
