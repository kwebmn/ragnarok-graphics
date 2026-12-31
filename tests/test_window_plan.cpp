#include "core/config.hpp"
#include "core/window_plan.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
Config withMode(DisplayMode m) {
    Config c;
    c.mode = m;
    return c;
}
}  // namespace

// The shipped client runs windowed, sized by ROExt (1600x863): with mode = auto its window is left alone and the
// picture is shown 1:1, as with dgVoodoo.
TEST(winplan_auto_keeps_a_windowed_games_window) {
    CHECK(windowAction(Config{}, false) == WindowAction::Leave);
}

TEST(winplan_auto_turns_full_screen_into_borderless) {
    CHECK(windowAction(Config{}, true) == WindowAction::Borderless);
}

TEST(winplan_auto_with_a_window_size_makes_a_window) {
    Config c;
    c.windowWidth = 1280;
    CHECK(windowAction(c, false) == WindowAction::Window);
}

TEST(winplan_explicit_modes_override_the_game) {
    CHECK(windowAction(withMode(DisplayMode::Window), true) == WindowAction::Window);
    CHECK(windowAction(withMode(DisplayMode::Borderless), false) == WindowAction::Borderless);
}

TEST(fit_same_size_is_one_to_one) {
    CHECK(fitPicture(1600, 863, 1600, 863) == (Rect{0, 0, 1600, 863}));
}

TEST(fit_offsets_are_whole_pixels) {
    // A half-pixel offset would make every output row sample between two source rows: the whole picture blurs.
    CHECK(fitPicture(1600, 863, 1600, 900) == (Rect{0, 18, 1600, 881}));
}

TEST(fit_scales_keeping_the_shape) {
    CHECK(fitPicture(1600, 863, 1920, 1080) == (Rect{0, 22, 1920, 1058}));
    CHECK(fitPicture(1024, 768, 1920, 1080) == (Rect{240, 0, 1680, 1080}));
    CHECK(fitPicture(800, 600, 1600, 1200) == (Rect{0, 0, 1600, 1200}));
}

TEST(fit_nothing_for_empty_sizes) {
    CHECK(fitPicture(0, 600, 1920, 1080).empty());
    CHECK(fitPicture(800, 600, 0, 0).empty());
}

TEST(winplan_monitors_are_counted_from_the_main_one) {
    const std::vector<bool> primary = {false, true, false};  // Windows lists the main monitor second
    CHECK_EQ(monitorIndex(primary, 0), 1);
    CHECK_EQ(monitorIndex(primary, 1), 0);
    CHECK_EQ(monitorIndex(primary, 2), 2);
    CHECK_EQ(monitorIndex(primary, 3), -1);
    CHECK_EQ(monitorIndex({true}, 1), -1);  // one monitor: there is no second
}

// 3.0.29-beta.31: a check runs the game in a window though full screen is chosen
TEST(winplan_window_client_fits_a_full_screen_game) {
    const ClientSize whole = windowClient(0, 0, 1920, 1080, 2194, 1234);  // 200 % over 4K at 175 %
    CHECK_EQ(whole.width, 1920);  // room enough: the game's own
    const ClientSize over = windowClient(0, 0, 2194, 1234, 2194, 1234);
    CHECK(over.width == 1462 && over.height == 822);
    const ClientSize asked = windowClient(1024, 768, 2194, 1234, 2194, 1234);
    CHECK(asked.width == 1024 && asked.height == 768);
    const ClientSize small = windowClient(0, 0, 1024, 768, 1920, 1080);
    CHECK(small.width == 1024 && small.height == 768);
}
