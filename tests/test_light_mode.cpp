#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/light_mode.hpp"
#include "core/live_config.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.11-beta.188 (R-U5A9G4 «а тут маленький фпс почему? почему милисекунд так много?», «лаги в интерфейсе входа»):
// [frames] save_power's frames - 15 behind another window; with no map (the login, the character select) 60, not
// the 30 of 0.85 (the new login screen's hover and glide stuttered at 33 ms a frame); in the world none
TEST(light_save_power_frames) {
    CHECK_EQ(light::savePowerFps(false, true), 15);
    CHECK_EQ(light::savePowerFps(false, false), 15);
    CHECK_EQ(light::savePowerFps(true, false), 60);
    CHECK_EQ(light::savePowerFps(true, true), 0);
}

TEST(light_modes_take_nothing_when_off) {
    Config c;
    CHECK(light::overridesOf(c, false) == light::Overrides{});
    CHECK(light::overridesOf(c, true) == light::Overrides{});  // the battery saver off: a laptop on its battery too
    c.batterySaver = true;
    CHECK(light::overridesOf(c, false) == light::Overrides{});  // on the mains
    CHECK_EQ(light::fpsLimit(60, light::Overrides{}), 60);
}

TEST(light_super_light_strips_down_to_the_game) {
    Config c;
    c.superLight = true;
    const light::Overrides o = light::overridesOf(c, false);
    CHECK(o.superLight && !o.battery);
    CHECK_EQ(o.effectsLevel, 0);
    CHECK(o.aiHidden && o.noSharpen && o.noAnisotropy && o.noSupersampling);
    CHECK(o.noUpscaler);  // 3.0.28-beta.32: DLSS drew on, most of what was left of the frame
    CHECK_EQ(o.worldScaleMax, 50);
    CHECK_EQ(o.renderScaleMax, 100);
    // 2.5.22: the world made larger plainly - its own sharpening was the frame's dearest pass (45 taps a pixel)
    CHECK_EQ(int(o.flags), int(light::kFlatWorld | light::kWorld16 | light::kPointMips | light::kPlainUpscale));
    CHECK_EQ(o.fpsMax, 0);  // the frames as the file has them
    EffectSettings e;
    e.preset = EffectPreset::Strong;
    const EffectSettings none = light::effectsOf(effect_groups::effective(e, 3), o);
    CHECK(!none.torch && !none.smoothLight && !none.glow && !none.nightWindows);  // the fixes too
}

// 3.0.27-beta.95 (F175, the owner 27.12: «делай»): the neighbouring maps left out of super-light's 3D view, their
// switch brings them back in a running game; the other modes keep them
TEST(light_super_light_without_the_neighbouring_maps) {
    Config c;
    const auto near_ = [&c](bool battery) {
        return light::effectsOf(effect_groups::effective(c.effects, 3), light::overridesOf(c, battery)).nearMaps;
    };
    CHECK(near_(false));
    c.batterySaver = true;
    CHECK(near_(true));
    c.superLight = true;
    CHECK(!near_(false));
    const light::Overrides without = light::overridesOf(c, false);
    c.nearMapsLight = true;
    CHECK(near_(false));
    CHECK(without != light::overridesOf(c, false));
    c.effects.nearMaps = false;
    CHECK(!near_(false));
    const Config file = parseConfig("[view3d]\nnear_maps_light = 1\n");
    CHECK(file.nearMapsLight);
    CHECK(liveUpdate(parseConfig(""), file).next.nearMapsLight);
}

// 3.0.27-beta.96 (F223): the plain land past the map's edge stays in it, its own switch off - none
TEST(light_super_light_keeps_the_land_past_the_edge) {
    Config c;
    c.superLight = true;
    const auto land = [&c] {
        return light::effectsOf(effect_groups::effective(c.effects, 3), light::overridesOf(c, false)).edgeLand;
    };
    CHECK(land());
    CHECK(!effectsOff().edgeLand);
    c.effects.edgeLand = false;
    CHECK(!land());
    CHECK(!parseConfig("[view3d]\nedge_land = 0\n").effects.edgeLand);
    CHECK(appliesNow("view3d.edge_land"));
}

TEST(light_super_light_starts_no_ai_pictures) {  // 3.0.27-beta.72: with Direct3D 12 too
    Config c;
    c.ai.enabled = c.ai.generate = true;
    c.ai.monsters = true;
    CHECK(light::aiAtStart(c).enabled);
    CHECK(light::aiAtStart(c).generate);
    CHECK(light::aiAtStart(c).monsters);
    c.superLight = true;
    CHECK(!light::aiAtStart(c).on());
    CHECK(light::aiAtStart(c).monsters);  // what it would work on: as the file has it
    CHECK(c.ai.on());
    c.superLight = false;
    c.batterySaver = true;  // the battery's mode shows them
    CHECK(light::aiAtStart(c).on());
}

TEST(light_battery_keeps_the_weak_set_and_the_frames) {
    Config c;
    c.batterySaver = true;
    c.batteryFps = 25;
    const light::Overrides o = light::overridesOf(c, true);
    CHECK(o.battery && !o.superLight && o.pacerSleeps);
    CHECK_EQ(o.effectsLevel, 1);
    CHECK_EQ(o.worldScaleMax, 75);
    CHECK_EQ(o.minimisedFps, 5);
    CHECK_EQ(int(o.flags), int(light::kPlainUpscale));  // 2.5.22: the world at 75 % made larger plainly
    CHECK_EQ(light::fpsLimit(60, o), 25);
    CHECK_EQ(light::fpsLimit(0, o), 25);   // no limit in the file: the battery's
    CHECK_EQ(light::fpsLimit(20, o), 20);  // a lower one stays
    EffectSettings e;
    e.preset = EffectPreset::Strong;
    const EffectSettings strong = effect_groups::effective(e, 3);
    CHECK(strong.torch && strong.glow && strong.nightWindows);
    const EffectSettings weak = light::effectsOf(strong, o);
    CHECK(weak.torch && weak.smoothLight);   // the weak set's stay
    CHECK(!weak.glow && !weak.nightWindows);  // the medium and strong sets' go
    CHECK(weak.tier <= 1);
    e.preset = EffectPreset::Custom;  // one the player turned off stays off
    e.torch = false;
    CHECK(!light::effectsOf(effect_groups::effective(e, 3), o).torch);
    c.batteryFps = 500;  // out of range: the most it may be
    CHECK_EQ(light::overridesOf(c, true).fpsMax, 60);
}

TEST(light_both_modes_take_the_lighter_of_each) {
    Config c;
    c.superLight = c.batterySaver = true;
    const light::Overrides o = light::overridesOf(c, true);
    CHECK(o.superLight && o.battery);
    CHECK_EQ(o.effectsLevel, 0);
    CHECK_EQ(o.worldScaleMax, 50);
    CHECK_EQ(o.fpsMax, 30);
    CHECK(o.pacerSleeps);
}

// 3.0.3-beta.3 (the user, several game windows): a game window while another one is the main - light at once;
// 3.0.3-beta.9 (the user: «нагрузку фоновых окон надо уменьшить»): 5 frames a second, minimised 2
TEST(light_another_window_draws_light) {
    Config c;
    const light::Overrides o = light::overridesOf(c, false, light::Role::Other);
    CHECK(o.other && !o.superLight && !o.battery);
    CHECK_EQ(o.effectsLevel, 0);
    CHECK(o.aiHidden && o.noUpscaler && o.noSharpen && o.noSupersampling);
    CHECK_EQ(o.renderScaleMax, 50);
    CHECK_EQ(o.worldScaleMax, 100);  // Direct3D 11's world as the file has it: the render scale does the work
    CHECK_EQ(light::fpsLimit(60, o), 5);
    CHECK_EQ(light::fpsLimit(0, o), 5);
    CHECK_EQ(o.minimisedFps, 2);
    CHECK(light::overridesOf(c, false, light::Role::Main) == light::Overrides{});  // the main: as the file has it
    c.windowOthersLight = false;  // the player's choice
    CHECK(light::overridesOf(c, false, light::Role::Other) == light::Overrides{});
}

// 3.0.3-beta.9: another game window wholly behind one of the player's - nobody sees it: 2 frames a second, enough
// for the game to keep up with the server
TEST(light_a_window_hidden_behind_another_draws_twice_a_second) {
    Config c;
    const light::Overrides o = light::overridesOf(c, false, light::Role::Hidden);
    CHECK(o.other && o.aiHidden && o.noUpscaler);
    CHECK_EQ(light::fpsLimit(60, o), 2);
    CHECK_EQ(o.minimisedFps, 2);
    CHECK(!(o == light::overridesOf(c, false, light::Role::Other)));
}

TEST(light_another_window_on_the_battery_keeps_the_stricter) {
    Config c;
    c.batterySaver = true;
    c.batteryFps = 30;
    const light::Overrides o = light::overridesOf(c, true, light::Role::Other);
    CHECK(o.other && o.battery && o.pacerSleeps);
    CHECK_EQ(o.effectsLevel, 0);
    CHECK_EQ(o.worldScaleMax, 75);
    CHECK_EQ(o.minimisedFps, 2);
    CHECK_EQ(light::fpsLimit(60, o), 5);
    c.superLight = true;  // super-light's world and render scales stay its own
    const light::Overrides s = light::overridesOf(c, false, light::Role::Other);
    CHECK_EQ(s.worldScaleMax, 50);
    CHECK_EQ(s.renderScaleMax, 50);
    CHECK(s.other && s.superLight && s.noAnisotropy);
}

// 3.0.26-beta.21 (the owner 14.12 «делаем»: minimised on the mains the game drew some 36 frames a second - 15 ms apart
// - nobody seeing them, where save_power's hint said 15): minimised, 10 frames a second with [frames] save_power on;
// save_power off or the game driven over the MCP - 0, the loop's own 15 ms nap as before
TEST(light_minimised_game_draws_ten_frames_on_the_mains) {
    Config c;
    const light::Overrides plain = light::overridesOf(c, false);
    CHECK_EQ(light::minimisedFps(true, false, plain), 10);
    CHECK_EQ(light::minimisedFps(false, false, plain), 0);  // save_power off: as before
    CHECK_EQ(light::minimisedFps(true, true, plain), 0);    // driven over the MCP: as before
}

// the battery's 5 and another game window's 2 stay theirs - save_power or not, driven or not (as before)
TEST(light_minimised_game_keeps_the_battery_and_other_windows_frames) {
    Config c;
    c.batterySaver = true;
    const light::Overrides battery = light::overridesOf(c, true);
    CHECK_EQ(light::minimisedFps(true, false, battery), 5);
    CHECK_EQ(light::minimisedFps(false, true, battery), 5);
    const light::Overrides other = light::overridesOf(c, false, light::Role::Other);
    CHECK_EQ(light::minimisedFps(true, false, other), 2);
    CHECK_EQ(light::minimisedFps(false, true, other), 2);
}

// 3.0.27-beta.69: a map's start shows some 101 pictures, one after another - at 10 a second a minimised game took ten
// seconds over a map it reads in 0.3 s, on the battery twenty, behind another game window fifty
TEST(light_minimised_game_does_not_wait_while_a_map_loads) {
    CHECK_EQ(light::minimisedWaitMs(10, false), 100);
    CHECK_EQ(light::minimisedWaitMs(5, false), 200);
    CHECK_EQ(light::minimisedWaitMs(2, false), 500);
    CHECK_EQ(light::minimisedWaitMs(0, false), 15);  // none asked: the loop's own nap
    for (const int fps : {0, 2, 5, 10}) CHECK_EQ(light::minimisedWaitMs(fps, true), 0);
}

// 3.0.24-beta.42 (the owner: «в случае с мсп надо бы такое ограничение снимать»): a game driven over the MCP (a call
// within kDrivenMs) draws behind another window as in front - no 15 frames a second; the login's 60 as before
TEST(light_save_power_off_while_driven_over_mcp) {
    CHECK_EQ(light::savePowerFps(false, true, true), 0);
    CHECK_EQ(light::savePowerFps(false, false, true), 60);
    CHECK_EQ(light::savePowerFps(false, true, false), 15);
    CHECK(light::drivenOverMcp(true, 100000, 100000 + light::kDrivenMs - 1));
    CHECK(!light::drivenOverMcp(true, 100000, 100000 + light::kDrivenMs));
    CHECK(!light::drivenOverMcp(false, 100000, 100001));  // [mcp] off
    CHECK(!light::drivenOverMcp(true, 0, 5000));          // never called
}
