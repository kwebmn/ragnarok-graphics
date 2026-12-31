#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "core/daylight.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(live_config_applies_what_can_change_in_a_running_game) {
    const Config running = parseConfig("[quality]\nsharpen = 50\n");
    const LiveUpdate u = liveUpdate(
        running, parseConfig("[quality]\nsharpen = 80\nrender_scale = 150\n[display]\nui_filter = smooth\n"
                             "crisp_text = 0\nhigh_resolution = 0\n[frames]\nvsync = 0\nfps_limit = 45\n"
                             "[debug]\nlog = verbose\n"));
    CHECK_EQ(u.next.sharpen, 80);
    CHECK_EQ(u.next.renderScale, 150);
    CHECK(u.next.uiFilter == UiFilter::Smooth);
    CHECK(!u.next.crispText);
    CHECK(!u.next.highResolution);
    CHECK(!u.next.vsync);
    CHECK_EQ(u.next.fpsLimit, 45);
    CHECK(u.next.logLevel == LogLevel::Debug);
    CHECK(u.waiting.empty());
    const std::vector<std::string> told = {  // in the settings' order
        "high_resolution 1 -> 0", "render_scale 100 -> 150", "sharpen 50 -> 80", "ui_filter sharp -> smooth",
        "crisp_text 1 -> 0", "vsync 1 -> 0", "fps_limit 60 -> 45", "log normal -> verbose"
    };
    CHECK(u.applied == told);
}

TEST(live_config_keeps_start_up_keys_until_the_next_start) {
    const Config running = parseConfig("");
    const LiveUpdate u = liveUpdate(
        running, parseConfig("[display]\nmode = window\nmonitor = 1\n"
                             "window_width = 1600\nwindow_height = 900\n[frames]\nallow_tearing = 1\n"));
    CHECK(u.applied.empty());
    CHECK(u.next.mode == running.mode);
    CHECK_EQ(u.next.monitor, 0);
    CHECK_EQ(u.next.windowWidth, 0);
    CHECK(!u.next.allowTearing);
    const std::vector<std::string> told = {  // the keys no page shows after the settings' own
        "frames.allow_tearing", "display.mode", "display.monitor", "display.window_width", "display.window_height"
    };
    CHECK(u.waiting == told);
}

TEST(live_config_an_unchanged_file_changes_nothing) {
    const Config c = parseConfig("[quality]\nsharpen = 70\n[display]\nmode = window\n");
    const LiveUpdate u = liveUpdate(c, c);
    CHECK(u.applied.empty());
    CHECK(u.waiting.empty());
    CHECK_EQ(u.next.sharpen, 70);
}

TEST(live_config_window_art_applies_at_once) {
    // 0.41: switched in a running game, to compare - the windows are redrawn with it.
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[display]\nwindow_art = ai\n"));
    CHECK(u.next.windowArt == WindowArt::Ai);
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(u.applied[0] == "window_art xbr -> ai");
}

TEST(live_config_names_the_keys_that_apply_now) {
    for (const char* k : {"display.high_resolution", "display.ui_filter", "display.crisp_text", "quality.render_scale",
                          "quality.sharpen", "frames.vsync", "frames.fps_limit", "debug.log", "display.window_art",
                          "utility.language"})
        CHECK(appliesNow(k));
    for (const char* k : {"renderer.backend", "display.mode", "display.monitor", "display.window_width",
                          "display.window_height", "frames.allow_tearing", "nothing"})
        CHECK(!appliesNow(k));
}

TEST(live_config_ai_waits_for_the_next_start) {
    // [ai]: the networks and their models start with the 64-bit renderer.
    const Config running = parseConfig("");
    const LiveUpdate u =
        liveUpdate(running, parseConfig("[ai]\nenabled = 1\nmonsters = 1\nmodel = anime\nscale = 2\nbudget = 4\n"));
    CHECK(u.applied.empty());
    CHECK(u.next.ai == running.ai);
    // 3.0.29-beta.48: a group with no model of its own goes with the common one - told by it, waiting with it
    const std::vector<std::string> told = {"ai.enabled", "ai.monsters", "ai.model", "ai.scale", "ai.budget"};
    CHECK(u.waiting == told);
    CHECK(waitsForStart("ai.model_ground_town", running, *u.next.written));
    CHECK(!waitsForStart("ai.model_bodies", running, *u.next.written));  // the sprites have a common one of their own
    const Config own = parseConfig("[ai]\nmodel_ground_town = anime\n");
    CHECK(liveUpdate(running, own).waiting == std::vector<std::string>{"ai.model_ground_town"});
}

TEST(live_config_effects_apply_now) {
    // 0.18: [effects] apply in a running game, the driver's log naming each change.
    const Config running = parseConfig("");
    const LiveUpdate u =
        liveUpdate(running, parseConfig("[effects]\nglow = 1\nglow_strength = 140\nglow_size = 30\n"));
    CHECK(u.waiting.empty());
    CHECK(u.next.effects.glow);
    CHECK_EQ(u.next.effects.glowStrength, 140);
    CHECK_EQ(u.next.effects.glowSize, 30);
    CHECK_EQ(u.applied.size(), size_t(3));
    CHECK(u.applied[0] == "glow 0 -> 1");
    CHECK(u.applied[1] == "glow_strength 100 -> 140");
    CHECK(u.applied[2] == "glow_size 50 -> 30");
    for (const char* k : {"effects.glow", "effects.glow_strength", "effects.glow_size"}) CHECK(appliesNow(k));
}

TEST(live_config_water_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nwater = 1\nwater_clarity = 80\n"));
    CHECK(u.waiting.empty());
    CHECK(u.next.effects.water);
    CHECK_EQ(u.next.effects.waterClarity, 80);
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "water 0 -> 1");
    CHECK(u.applied[1] == "water_clarity 50 -> 80");
    for (const char* k : {"effects.water", "effects.water_waves", "effects.water_reflections", "effects.water_clarity"})
        CHECK(appliesNow(k));
}

TEST(live_config_shadows_apply_now) {
    const LiveUpdate u =
        liveUpdate(parseConfig(""), parseConfig("[effects]\nao = 1\nao_size = 70\nglow_light = 20\n"));
    CHECK(u.waiting.empty());
    CHECK(u.next.effects.ao);
    CHECK_EQ(u.applied.size(), size_t(3));
    CHECK(u.applied[0] == "ao 0 -> 1");  // in the settings' order (1.9.6)
    CHECK(u.applied[1] == "ao_size 50 -> 70");
    CHECK(u.applied[2] == "glow_light 50 -> 20");
    for (const char* k : {"effects.ao", "effects.ao_strength", "effects.ao_size", "effects.glow_light"})
        CHECK(appliesNow(k));
}

TEST(live_config_a_newer_effect_alone_applies_now) {  // 1.9.6: the console switched grass, nothing happened
    const LiveUpdate u = liveUpdate(parseConfig("[effects]\ngrass = 1\n"), parseConfig("[effects]\ngrass = 0\n"));
    CHECK(!u.next.effects.grass);
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(u.applied[0] == "grass 1 -> 0");
}

TEST(live_config_colour_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\ngrade = 1\ngrade_warmth = 70\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "grade 0 -> 1");
    CHECK(u.applied[1] == "grade_warmth 50 -> 70");
    CHECK(appliesNow("effects.grade_vignette"));
}

TEST(live_config_torches_apply_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\ntorch = 0\ntorch_light = 150\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "torch 1 -> 0");
    CHECK(u.applied[1] == "torch_light 100 -> 150");
    CHECK(appliesNow("effects.torch_glow"));
    const LiveUpdate v =
        liveUpdate(parseConfig(""), parseConfig("[effects]\ntorch_flame = 0\ntorch_brightness = 70\n"));
    CHECK_EQ(v.applied.size(), size_t(2));
    CHECK(v.applied[0] == "torch_flame 1 -> 0");
    CHECK(v.applied[1] == "torch_brightness 100 -> 70");
}

TEST(live_config_fire_light_applies_now) {
    const LiveUpdate u =
        liveUpdate(parseConfig(""), parseConfig("[effects]\nfire_light = 0\nfire_light_strength = 150\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "fire_light 1 -> 0");
    CHECK(u.applied[1] == "fire_light_strength 100 -> 150");
}

TEST(live_config_aura_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\naura = 0\naura_brightness = 20\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "aura 1 -> 0");
    CHECK(u.applied[1] == "aura_brightness 50 -> 20");
}

TEST(live_config_fireflies_apply_now) {
    const LiveUpdate u =
        liveUpdate(parseConfig(""), parseConfig("[effects]\nfireflies = 0\nfireflies_brightness = 60\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "fireflies 1 -> 0");
    CHECK(u.applied[1] == "fireflies_brightness 100 -> 60");
}

TEST(live_config_map_glows_apply_now) {
    const LiveUpdate u =
        liveUpdate(parseConfig(""), parseConfig("[effects]\nmap_glows = 0\nmap_glows_brightness = 150\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "map_glows 1 -> 0");
    CHECK(u.applied[1] == "map_glows_brightness 100 -> 150");
}

TEST(live_config_rays_apply_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nrays = 0\nrays_brightness = 50\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "rays 1 -> 0");
    CHECK(u.applied[1] == "rays_brightness 100 -> 50");
}

TEST(live_config_lava_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nlava = 0\nlava_brightness = 120\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "lava 1 -> 0");
    CHECK(u.applied[1] == "lava_brightness 100 -> 120");
}

TEST(live_config_actor_shadows_apply_now) {
    const LiveUpdate u =
        liveUpdate(parseConfig(""), parseConfig("[effects]\nactor_shadows = 0\nactor_shadows_strength = 30\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "actor_shadows 1 -> 0");
    CHECK(u.applied[1] == "actor_shadows_strength 55 -> 30");
}

TEST(live_config_heat_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nheat = 0\nheat_strength = 40\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "heat 1 -> 0");
    CHECK(u.applied[1] == "heat_strength 100 -> 40");
}

TEST(live_config_skill_colours_apply_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nskill_colours = 0\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(u.applied[0] == "skill_colours 1 -> 0");
}

TEST(live_config_skills_soft_apply_now) {
    const LiveUpdate u =
        liveUpdate(parseConfig(""), parseConfig("[effects]\nskills_soft = 0\nskill_brightness = 60\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "skills_soft 1 -> 0");
    CHECK(u.applied[1] == "skill_brightness 80 -> 60");
}

TEST(live_config_portals_apply_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nportals = 0\nportals_strength = 70\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "portals 1 -> 0");
    CHECK(u.applied[1] == "portals_strength 100 -> 70");
}

TEST(live_config_weather_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nweather = 0\nweather_amount = 150\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "weather 1 -> 0");
    CHECK(u.applied[1] == "weather_amount 100 -> 150");
}

TEST(live_config_lamps_apply_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nlamps = 0\nlamps_light = 100\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "lamps 1 -> 0");
    CHECK(u.applied[1] == "lamps_light 60 -> 100");
}

TEST(live_config_chimney_smoke_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nsmoke = 0\nsmoke_density = 150\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(2));
    CHECK(u.applied[0] == "smoke 1 -> 0");
    CHECK(u.applied[1] == "smoke_density 100 -> 150");
}

TEST(live_config_smooth_map_light_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nsmooth_light = 0\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(u.applied[0] == "smooth_light 1 -> 0");
}


TEST(live_config_ai_sprite_kinds_hide_each_on_its_own) {
    // 2.2.2: monsters, players, NPCs or items turned off in a running game are hidden at once, each by the cells of
    // the sprite cache that hold it (2.2.1 waited for the next start unless all four were off: one copy holds them)
    const char* started = "[ai]\nenabled = 1\nmonsters = 1\nplayers = 1\nnpcs = 1\nitems = 1\n";
    const Config running = parseConfig(started);
    const char* noMonsters = "[ai]\nenabled = 1\nmonsters = 0\nplayers = 1\nnpcs = 1\nitems = 1\n";
    LiveUpdate u = liveUpdate(running, parseConfig(noMonsters));
    CHECK(u.waiting.empty());
    CHECK(u.applied.size() == 1 && u.applied[0] == "ai.monsters 1 -> 0");
    CHECK(!u.next.aiNow.monsters && u.next.ai.monsters);  // hidden now, its pictures kept
    u = liveUpdate(u.next, parseConfig(started));
    CHECK(u.waiting.empty() && u.applied.size() == 1 && u.applied[0] == "ai.monsters 0 -> 1");
    // started without the players' pictures: on waits for the next start, as any kind's
    const Config without = parseConfig("[ai]\nenabled = 1\nmonsters = 1\nplayers = 0\n");
    u = liveUpdate(without, parseConfig("[ai]\nenabled = 1\nmonsters = 1\nplayers = 1\n"));
    CHECK(u.applied.empty() && u.waiting.size() == 1 && u.waiting[0] == "ai.players");
}

TEST(live_config_ai_sprite_cells_follow_their_kinds) {
    // 2.2.2: a cell of the sprite cache is drawn from its AI copy while its own kind is shown - monsters, players,
    // NPCs and items by theirs (aiSpritesShown, bits by sprite_exe::Source), an effect's frame by the effects', the
    // cursor by the icons' (aiKindsShown), a frame of no known file while any sprite kind is
    AiSettings a;
    a.enabled = true;
    a.monsters = a.npcs = true;
    CHECK_EQ(int(aiSpritesShown(a)), (1 << 1) | (1 << 3));
    a.enabled = false;
    CHECK_EQ(int(aiSpritesShown(a)), 0);
    const uint8_t kinds = 1 | 2 | 4 | 16;  // ground, objects, sprites, icons - not the effects
    const uint8_t npcs = 1 << 3;
    CHECK(!aiCellShown(1, kinds, npcs));  // a monster's frame: the game's own
    CHECK(aiCellShown(3, kinds, npcs));   // an NPC's: the AI's
    CHECK(!aiCellShown(5, kinds, npcs));  // an effect's frame
    CHECK(aiCellShown(6, kinds, npcs));   // the cursor
    CHECK(aiCellShown(0, kinds, npcs));   // no known file
    CHECK(!aiCellShown(0, kinds & ~4, 0));
}

TEST(live_config_takes_the_xray_at_once) {
    // 2.3: uaRO Studio's X-ray from the console or the settings app shows at once
    Config running, file;
    file.xray = true;
    const LiveUpdate u = liveUpdate(running, file);
    CHECK(u.next.xray);
}

TEST(live_config_the_chosen_clock_applies_now) {
    // 2.6.11: the time of day picked in the console or the settings app shows at once
    CHECK(appliesNow("effects.clock"));
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[effects]\nclock = night\n"));
    CHECK(u.waiting.empty());
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(u.applied.size() == 1 && u.applied[0] == "clock auto -> night");
    CHECK_EQ(u.next.effects.clock, int(daylight::kClockNight));
}

TEST(live_config_takes_the_developer_mode_at_once) {
    // 2.15: the settings app's Developer mode switched while the game runs: uaRO Studio's keys follow at once
    Config running, file;
    file.developer = true;
    CHECK(liveUpdate(running, file).next.developer);
    CHECK(!liveUpdate(file, running).next.developer);
}

// 3.0.11-beta.174 (the login concept): [utility] language - the driver's words in another language at once (the login
// screen's УКР / РУС / ENG and the settings app write it)
TEST(live_config_language_change_is_told) {
    const LiveUpdate u =
        liveUpdate(parseConfig("[utility]\nlanguage = uk\n"), parseConfig("[utility]\nlanguage = en\n"));
    CHECK(u.next.language == "en");
    CHECK(std::any_of(u.applied.begin(), u.applied.end(),
                      [](const std::string& a) { return a.find("language") != std::string::npos; }));
    CHECK(appliesNow("utility.language"));
    CHECK(parseConfig("").language.empty());
}

// 3.0.20-beta.77 (the owner 17.11: «когда нажимаю включить в консоли через пробел оно не включается почему» - his
// log: «settings: view3d.crown_volume = 1» ten times in four seconds, «view3d.dense_crowns = 0» ten times, none of
// them followed by «uaro-graphics.ini changed»; a change of [effects] grass was): the 3D view's switches are kept
// among the effects, and the list of the applied looked at the [effects] section's keys alone - with nothing in it
// the running settings stayed as they were (1.9.6's fault again, a section further)
TEST(live_config_a_3d_views_switch_alone_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig("[view3d]\ncrown_volume = 0\ndense_crowns = 1\n"),
                                    parseConfig("[view3d]\ncrown_volume = 1\ndense_crowns = 1\n"));
    CHECK(u.next.effects.crownVolume);
    CHECK_EQ(u.applied.size(), size_t(1));
    if (!u.applied.empty()) CHECK_EQ(u.applied[0], std::string("view3d.crown_volume 0 -> 1"));
    const LiveUpdate d = liveUpdate(parseConfig("[view3d]\ndense_crowns = 1\n"),
                                    parseConfig("[view3d]\ndense_crowns = 0\n"));
    CHECK(!d.next.effects.denseCrowns);
    CHECK_EQ(d.applied.size(), size_t(1));
    // an [effects] key told as before, by its word alone
    const LiveUpdate g = liveUpdate(parseConfig("[effects]\ngrass = 1\n"), parseConfig("[effects]\ngrass = 0\n"));
    CHECK_EQ(g.applied.size(), size_t(1));
    if (!g.applied.empty()) CHECK_EQ(g.applied[0], std::string("grass 1 -> 0"));
}

// every switch and number the settings keep among the effects, whatever its section: changed alone, it is applied
TEST(live_config_every_setting_kept_among_the_effects_applies_alone) {
    std::string lost;
    int looked = 0;
    for (const settings::IniSetting& k : settings::iniSettings()) {
        if (!k.field.ofEffects()) continue;
        ++looked;
        const Config running = parseConfig("");
        Config file = running;
        const int now = k.field.value(running);
        k.field.set(file, now == 0 ? 1 : 0);
        const LiveUpdate u = liveUpdate(running, file);
        const bool taken = k.field.value(u.next) == k.field.value(file) && k.field.value(file) != now;
        if (u.applied.empty() || !taken) lost += settings::sectionKey(k) + " ";
    }
    CHECK(looked > 100);
    if (!lost.empty()) std::printf("  not applied when changed alone: %s\n", lost.c_str());
    CHECK_EQ(lost, std::string());
}

// 3.0.24-beta.58: [view3d] far_landmarks taken at once (the bake's key holds it: baked anew from the cache's miss)
TEST(live_config_far_landmarks_applies_now) {
    const LiveUpdate u = liveUpdate(parseConfig("[view3d]\nfar_landmarks = 4\n"),
                                    parseConfig("[view3d]\nfar_landmarks = 2\n"));
    CHECK_EQ(u.next.effects.farLandmarks, 2);
    CHECK_EQ(u.applied.size(), size_t(1));
    if (!u.applied.empty()) CHECK_EQ(u.applied[0], std::string("view3d.far_landmarks 4 -> 2"));
}

// 3.0.24-beta.64 (the full check over the MCP, 29.11 - its level A on the laptop: view3d.free_speed, free_smooth and
// windows.start_count «not taken»): every setting Alt+O says applies at once (appliesNow) reaches the running settings
// when the file changes - liveUpdate copied each one by hand then, and those three were left out
TEST(live_every_setting_said_at_once_is_taken) {
    const Config running = parseConfig("");
    std::vector<std::string> missed;
    for (const settings::IniSetting& s : settings::iniSettings()) {
        const std::string key = settings::sectionKey(s);
        if (!appliesNow(key)) continue;
        const std::string now = settings::tokenOf(s, running);
        std::string other;  // a value it takes other than the running one
        if (s.control == settings::Control::Check || s.control == settings::Control::Choice) {
            for (const char* t : s.tokens)
                if (now != t) {
                    other = t;
                    break;
                }
        } else if (s.control == settings::Control::Slider || s.control == settings::Control::Number) {
            for (const int v : {s.min, s.max, s.min + s.step})
                if (std::to_string(v) != now) {
                    other = std::to_string(v);
                    break;
                }
        }
        if (other.empty()) continue;
        const Config file = parseConfig("[" + std::string(s.section) + "]\n" + s.key + " = " + other + "\n");
        if (settings::tokenOf(s, file) != other) continue;  // the file's parse alone does not take it: not ours here
        const LiveUpdate u = liveUpdate(running, file);
        if (settings::tokenOf(s, u.next) != other) missed.push_back(key + " (" + now + " -> " + other + ")");
    }
    for (const std::string& m : missed) std::printf("  not taken at once: %s\n", m.c_str());
    CHECK_EQ(missed.size(), size_t(0));
}
