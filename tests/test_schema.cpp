#include <cstring>
#include <fstream>
#include <sstream>

#include "core/live_config.hpp"
#include "core/settings/field_of.hpp"
#include "core/settings/schema.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::settings;

TEST(schema_every_word_reads_back_through_the_driver) {
    // Each word a page can write is what parseConfig reads, and tokenOf gives the same word back.
    for (const IniSetting& s : iniSettings()) {
        std::vector<std::string> words;
        if (s.control == Control::Slider || s.control == Control::Number)
            words = {std::to_string(s.min), std::to_string(s.max), std::to_string((s.min + s.max) / 2)};
        else if (s.control == Control::Line)  // 0.50.2: [renderer] gpu - a card's name
            words = {"auto", "NVIDIA GeForce RTX 5060 Ti"};
        else
            for (const char* t : s.tokens) words.push_back(t);
        for (const std::string& w : words) {
            CHECK(validToken(s, w));
            const Config c = parseConfig(std::string("[") + s.section + "]\n" + s.key + " = " + w + "\n");
            CHECK(tokenOf(s, c) == w);
        }
        CHECK(s.control == Control::Line || !validToken(s, "nonsense"));
        CHECK(findSetting(sectionKey(s)) == &s);
    }
    CHECK(!validToken(*findSetting("quality.render_scale"), "49"));  // 0.58: from 50
    CHECK(!validToken(*findSetting("frames.fps_limit"), "1001"));
    const IniSetting& gpu = *findSetting("renderer.gpu");  // one line of the ini, nothing else in it
    CHECK(!validToken(gpu, "") && !validToken(gpu, "a\nb") && !validToken(gpu, "[x]") && !validToken(gpu, "a ; b"));
}

TEST(schema_compare_key_turns_every_effect_off) {
    // 0.39.4: Pause shows the game's own picture - every switch of the Effects page off, the ones added last too
    // (0.28-0.39 stayed on: haze, the characters' shadows, weather...).
    Config c;
    c.effects = effectsOff();
    int switches = 0;
    for (const IniSetting& s : iniSettings()) {
        if (std::string(s.section) != "effects" || s.control != Control::Check) continue;
        if (std::string(s.key).compare(0, 6, "group_") == 0) continue;  // 2.2: a group holds switches, is none
        ++switches;
        if (tokenOf(s, c) != s.tokens[0]) std::printf("  still on with Pause: effects.%s\n", s.key);
        CHECK(tokenOf(s, c) == s.tokens[0]);
    }
    CHECK(switches >= 20);  // the page's switches were found
}

TEST(schema_defaults_match_the_driver) {
    const Config defaults;
    CHECK(tokenOf(*findSetting("quality.sharpen"), defaults) == "50");
    CHECK(!findSetting("renderer.backend"));  // 2.2: dgVoodoo is gone
    // 0.46: the graphics API on the Render page - Direct3D 12 by default; 11 and auto for older graphics cards.
    const IniSetting* api = findSetting("renderer.api");
    CHECK(api && api->page == Page::Render && api->control == Control::Choice);
    CHECK(api && api->tokens.size() == 4 && std::string(api->tokens[0]) == "d3d12" &&
          std::string(api->tokens[1]) == "d3d11" && std::string(api->tokens[2]) == "auto" &&
          std::string(api->tokens[3]) == "system");  // 2.12: uaRO Graphics switched off
    CHECK(api && tokenOf(*api, defaults) == "d3d12");
    Config eleven;
    eleven.api = Api::D3d11;
    CHECK(api && tokenOf(*api, eleven) == "d3d11");
    CHECK(tokenOf(*findSetting("debug.log"), defaults) == "normal");
}

TEST(schema_covers_every_key_of_the_shipped_ini) {
    // A new driver key must reach a page: every key of dist/uaro-graphics.ini is here or written by the Screen page.
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/dist/uaro-graphics.ini", std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    const auto keys = readIni(ss.str());
    CHECK(keys.size() >= 14);
    for (const auto& kv : keys) {
        const bool screen = kv.first == "display.mode" || kv.first == "display.monitor" ||
                            kv.first == "display.window_width" || kv.first == "display.window_height" ||
                            kv.first == "display.game_width" || kv.first == "display.game_height";
        CHECK(screen || findSetting(kv.first) != nullptr);
    }
}

TEST(schema_live_keys_are_the_specs) {
    // Spec §2.2: the renderer and allow_tearing wait for a restart, the rest of the pages' keys apply at once (the
    // 64-bit renderer's features too: DLSS, frame generation, AI textures); [effects] at once (0.18).
    for (const IniSetting& s : iniSettings()) {
        const std::string k = sectionKey(s);
        CHECK(appliesNow(k) == (k != "renderer.bridge" && k != "renderer.remix" &&
                                k != "renderer.api" && k != "renderer.gpu" && k != "report.auto" &&
                                k != "pad.enabled" &&  // 2.9: the pad is mounted at the game's start
                                k != "launcher.direct_start" &&  // 2.11: read as the game starts
                                k.compare(0, 7, "client.") != 0 &&  // 3.0.1-beta.5: the libraries, the game closed
                                k.compare(0, 6, "roext.") != 0 &&   // 3.0.1-beta.8: read as the game starts
                                k != "renderer.safe_mode" &&     // 2.12: the start's renderer
                                k != "display.ui_native" &&
                                // 3.0.29-beta.33: the game's window as it is made
                                k != "display.window_lock" && k != "display.window_on_top" &&
                                k != "display.window_x" && k != "display.window_y" &&
                                k != "display.dpi_aware" &&  // 3.0.22-beta.6: the window made so at its creation
                                k != "display.hdr" &&
                                k.compare(0, 12, "quality.dlss") != 0 &&  // 2.4.2: its own size and model too
                                k != "frames.allow_tearing" && k != "frames.frame_generation" &&
                                k != "frames.reflex" &&  // 2.5.26: chosen when the 64-bit renderer starts
                                // 2.6: the developer's switches, read as the game or the 64-bit renderer starts
                                k != "renderer.bridge_present" && k != "renderer.bridge_dpi_scale" &&
                                k != "debug.state_cache" && k != "debug.fast_pick" && k != "debug.fast_ftol" &&
                                k != "debug.fast_textures" && k != "debug.merge_draws" &&
                                k != "debug.shader_variants" && k != "debug.record_scene" &&
                                k != "debug.weak_card" &&  // 3.0.4-beta.35: the card's level is the start's
                                k.compare(0, 3, "ai.") != 0 &&
                                // [sound] at the game's start; 3.0.4-beta.1: the output device at once,
                                // 3.0.4-beta.7: the world's sounds too
                                (k.compare(0, 6, "sound.") != 0 || k == "sound.output" || k == "sound.ambience" ||
                                 k == "sound.ambience_volume")));
    }
}

TEST(schema_pages_follow_the_spec) {
    // Stage 2 spec §6.1 with 0.6.2: Sound, Game, and Chat and login after Frames - the last holds the whisper, login
    // and chat macro rows the Game page has no room for.
    CHECK_EQ(kPageCount, 18);  // 2.11: Launcher, the rows of «Гра»; 3.0.11-beta.3: Interface, the new interface's
    CHECK(pageName(Page::Interface) == Text::InterfaceHeading);
    CHECK(pageName(Page::Sound) == Text::PageSound);
    CHECK(pageName(Page::Game) == Text::PageGame);
    CHECK(pageName(Page::Chat) == Text::PageChat);
    CHECK(pageName(Page::Smoothing) == Text::PageSmoothing);  // stage 4, after Quality
    CHECK_EQ(int(Page::Smoothing), 3);
    // 0.18: Effects after Smoothing; 0.12: the AI textures' settings and what upscaled.grf holds after them.
    CHECK(pageName(Page::Effects) == Text::PageEffects);
    CHECK_EQ(int(Page::Effects), 4);
    CHECK(pageName(Page::Ai) == Text::PageAi);
    CHECK(pageName(Page::AiCache) == Text::PageAiCache);
    CHECK_EQ(int(Page::Ai), 5);
    CHECK_EQ(int(Page::AiCache), 6);
    // 0.43: the texture pack after them.
    CHECK(pageName(Page::Pack) == Text::PagePack);
    CHECK_EQ(int(Page::Pack), 7);
    // 1.4: the Gamepad page after Sound.
    CHECK(pageName(Page::Pad) == Text::PagePad);
    CHECK_EQ(int(Page::Pad), 10);
    CHECK_EQ(int(Page::Diagnostics), 13);
    CHECK_EQ(int(Page::Service), 14);
    // 2.6: the developer's switches on a page of their own, last
    CHECK_EQ(int(Page::Debug), 15);
    CHECK(pageName(Page::Debug) == Text::PageDebug);
}

TEST(schema_effects_keys_read_and_write_within_their_ranges) {
    // 2.2.2 (before the schema became the parser of [effects]): every key of the section reads back what was written,
    // a slider's number kept to the schema's range - what the pages offer is what the driver takes
    for (const IniSetting& s : iniSettings()) {
        if (std::string(s.section) != "effects") continue;
        const std::string head = std::string("[effects]\n") + s.key + " = ";
        if (s.control == Control::Check) {
            for (const char* word : s.tokens) CHECK(tokenOf(s, parseConfig(head + word + "\n")) == word);
        } else if (s.control == Control::Slider) {  // its ends taken, a number past them leaves the default
            const std::string fallback = tokenOf(s, parseConfig(""));
            const auto read = [&](int v) { return tokenOf(s, parseConfig(head + std::to_string(v) + "\n")); };
            const bool range = read(s.min) == std::to_string(s.min) && read(s.max) == std::to_string(s.max) &&
                               read(s.min - 1) == fallback && read(s.max + 1) == fallback;
            if (!range) std::printf("  range of effects.%s\n", s.key);
            CHECK(range);
        } else if (s.control == Control::Choice) {
            for (const char* word : s.tokens) CHECK(tokenOf(s, parseConfig(head + word + "\n")) == word);
        }
    }
}

// 3.0.24-beta.58 (the owner 28.11: «K = 4, с подьемом»): [view3d] far_landmarks - the real horizon's far towns and
// castles raised by distance (off, x2, x3, x4) on «Гра» right after the panorama's switch, x4 at first; read back as
// written, a word past its range leaves the default
TEST(schema_far_landmarks) {
    const IniSetting* s = findSetting("view3d.far_landmarks");
    CHECK(s && s->page == Page::Game && s->control == Control::Choice);
    CHECK(s && s->tokens.size() == 4 && s->choices.size() == 4);
    CHECK(s && std::string(s->tokens[0]) == "0" && std::string(s->tokens[1]) == "2" &&
          std::string(s->tokens[2]) == "3" && std::string(s->tokens[3]) == "4");
    CHECK(s && s->field == Field(&EffectSettings::farLandmarks));
    CHECK(s && tokenOf(*s, parseConfig("")) == "4");
    for (const char* word : {"0", "2", "3", "4"})
        CHECK(s && tokenOf(*s, parseConfig(std::string("[view3d]\nfar_landmarks = ") + word + "\n")) == word);
    CHECK(s && tokenOf(*s, parseConfig("[view3d]\nfar_landmarks = 9\n")) == "4");
    const std::vector<IniSetting>& all = iniSettings();
    size_t panorama = all.size(), landmarks = all.size();
    for (size_t i = 0; i < all.size(); ++i) {
        if (sectionKey(all[i]) == "view3d.panorama") panorama = i;
        if (sectionKey(all[i]) == "view3d.far_landmarks") landmarks = i;
    }
    CHECK(panorama < all.size() && landmarks == panorama + 1);
}

// 3.0.24-beta.62 (the owner 29.11: «всем»): [view3d] near_maps - the neighbouring maps in 3D past the map's edge, on
// at first, right after the landmarks' raise
TEST(schema_near_maps) {
    const IniSetting* s = findSetting("view3d.near_maps");
    CHECK(s && s->page == Page::Game && s->control == Control::Check && s->field == Field(&EffectSettings::nearMaps));
    CHECK(s && tokenOf(*s, parseConfig("")) == "1");
    CHECK(s && tokenOf(*s, parseConfig("[view3d]\nnear_maps = 0\n")) == "0");
    const std::vector<IniSetting>& all = iniSettings();
    size_t landmarks = all.size(), near = all.size();
    for (size_t i = 0; i < all.size(); ++i) {
        if (sectionKey(all[i]) == "view3d.far_landmarks") landmarks = i;
        if (sectionKey(all[i]) == "view3d.near_maps") near = i;
    }
    CHECK(landmarks < all.size() && near == landmarks + 1);
}

// 3.0.27-beta.88 (F217, seen live in «Changed»): «Auto: {1}» - the place for the card's own set left as it stands in
// the table
TEST(schema_every_choice_s_words_are_whole) {
    int choices = 0;
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru})
        for (const IniSetting& s : iniSettings())
            for (int level = 0; level < 4; ++level)
                for (size_t i = 0; i < s.tokens.size() && s.control == Control::Choice; ++i, ++choices) {
                    const std::string word = choiceWord(l, s, i, level);
                    if (word.empty() || word.find('{') != std::string::npos)
                        std::printf("%s: «%s»\n", sectionKey(s).c_str(), word.c_str());
                    CHECK(!word.empty() && word.find('{') == std::string::npos);
                }
    CHECK(choices > 100);
    const IniSetting* preset = findSetting("effects.preset");
    CHECK(preset != nullptr);
    if (!preset) return;
    CHECK_EQ(choiceWord(Lang::En, *preset, 0, 2), std::string("Auto: Medium"));
    CHECK_EQ(choiceWord(Lang::En, *preset, 0, 0), std::string("Auto: Low"));
    CHECK_EQ(choiceWord(Lang::Ru, *preset, 0, 3), std::string("Авто: Высокие"));
}

// 3.0.29-beta.48 (the code audit's task 14): one row a setting - where it lives, its words, whether it waits for the
// next start; the file's reading, the settings' windows, a change in a running game and the renderer go by it
TEST(settings_every_key_has_a_place_of_its_own) {
    const std::vector<const settings::IniSetting*>& all = settings::everyKey();
    CHECK(all.size() > 750);
    std::string none, shared, twice;
    for (size_t i = 0; i < all.size(); ++i) {
        const std::string key = settings::sectionKey(*all[i]);
        if (all[i]->field.kind() == settings::Field::Kind::None) none += key + " ";
        if (settings::indexOf(key) != int(i)) twice += key + " ";
        for (size_t k = 0; k < i; ++k)
            if (all[i]->field == all[k]->field) shared += settings::sectionKey(*all[k]) + "=" + key + " ";
    }
    CHECK_EQ(none, std::string());
    CHECK_EQ(shared, std::string());
    CHECK_EQ(twice, std::string());
}

// a word the setting does not have changes nothing (before: some went to their least or their first)
TEST(settings_a_wrong_word_changes_nothing) {
    std::string moved;
    for (const settings::IniSetting* s : settings::everyKey()) {
        if (s->control == settings::Control::Line || s->field.kind() == settings::Field::Kind::Own) continue;
        const Config was = parseConfig("");
        const Config c = parseConfig(std::string("[") + s->section + "]\n" + s->key + " = what?\n");
        if (!s->field.same(was, c)) moved += settings::sectionKey(*s) + " ";
    }
    CHECK_EQ(moved, std::string());
}

// 3.0.29-beta.48: a switch of [effects] is off in effectsOff without a line written for it
TEST(settings_effects_off_turns_every_switch_off) {
    const EffectSettings off = effectsOff();
    std::string on;
    for (const settings::IniSetting* s : settings::effectKeys())
        if (std::strcmp(s->section, "effects") == 0 && s->field.kind() == settings::Field::Kind::Flag &&
            std::strncmp(s->key, "group_", 6) != 0 && s->field.value(off))
            on += settings::sectionKey(*s) + " ";
    CHECK_EQ(on, std::string());
}
