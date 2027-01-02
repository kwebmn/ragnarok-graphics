#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/catalogue.hpp"
#include "core/settings/effects_layout.hpp"
#include "core/settings/navigation.hpp"
#include "core/settings/old_names.hpp"
#include "core/settings/search.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::settings;

// 3.0.21-beta.1 (the concept «Настройки uaRO Graphics», Claude Doc JzcE4xZDus82grUxsQjgy7; the owner: «Вариант 4.
// Каждому месту своё дело»): one catalogue of uaro-graphics.ini's rows in place of the three lists made by hand (the
// settings app's, the console's, «Налаштування»'s) - a row's area, group, level, status and needs said once

TEST(catalogue_holds_every_row_of_the_schema_once) {
    std::map<std::string, int> seen;
    for (const catalogue::Group& g : catalogue::groups())
        for (const catalogue::Row& r : g.rows) ++seen[r.key];
    for (const IniSetting& s : iniSettings()) {
        const std::string key = sectionKey(s);
        if (seen[key] != 1) std::printf("    %s: %d time(s) in the catalogue\n", key.c_str(), seen[key]);
        CHECK_EQ(seen[key], 1);
    }
    for (const auto& [key, count] : seen) {  // and none of a key the schema has not
        if (!findSetting(key)) std::printf("    %s: not a row of the schema\n", key.c_str());
        CHECK(findSetting(key) != nullptr);
    }
}

TEST(catalogue_a_row_lives_where_its_nature_puts_it) {
    const auto home = [](const char* key) {
        const catalogue::Row* r = catalogue::find(key);
        return r ? catalogue::homeOf(*r) : catalogue::Home::File;
    };
    CHECK(catalogue::find("interface.far_bars") != nullptr);
    CHECK(home("interface.far_bars") == catalogue::Home::Game);    // applies at once: in the game
    CHECK(home("notify.whisper") == catalogue::Home::Game);
    CHECK(home("effects.grass") == catalogue::Home::Game);
    CHECK(home("quality.dlss") == catalogue::Home::Start);         // waits for the game's start: the settings app
    CHECK(home("sound.engine") == catalogue::Home::Start);
    CHECK(home("ai.enabled") == catalogue::Home::Start);
    CHECK(home("windows.start_count") == catalogue::Home::Start);  // the launcher's «Грати» reads it
    CHECK(home("renderer.remix") == catalogue::Home::Lab);         // a trial
    CHECK(home("view3d.crown_volume") == catalogue::Home::Game);   // a trial till 3.0.26-beta.31: a setting now
    CHECK(home("debug.log") == catalogue::Home::Lab);              // a diagnostic
    CHECK(home("effects.mage_effects") == catalogue::Home::File);  // hidden behind «Вигляд умінь»
    // every row in the game applies at once; nothing that waits for a start is offered there
    for (const catalogue::Group& g : catalogue::groups())
        for (const catalogue::Row& r : g.rows)
            if (catalogue::homeOf(r) == catalogue::Home::Game) CHECK(appliesNow(r.key));
}

TEST(catalogue_trials_and_diagnostics_are_marked) {
    // 3.0.26-beta.31 (the owner 15.12: «ок» on the trials' verdicts): RTX Remix the one trial left
    const catalogue::Row* remix = catalogue::find("renderer.remix");
    CHECK(remix && remix->status == catalogue::Status::Trial);
    for (const char* k : {"debug.log", "debug.profile", "debug.xray", "debug.state_cache", "quality.dlss_jitter",
                          "interface.uaui_showcase", "ai.generate", "display.window_x"}) {
        const catalogue::Row* r = catalogue::find(k);
        CHECK(r && r->status == catalogue::Status::Diagnostic);
    }
    const catalogue::Row* bars = catalogue::find("interface.far_bars");
    CHECK(bars && bars->status == catalogue::Status::Permanent);
}

TEST(catalogue_one_address_for_a_row) {
    const auto group = [](const char* key) { return catalogue::groupOf(key); };
    CHECK(group("interface.minimap_npcs") && group("interface.minimap_npcs")->area == catalogue::Area::Interface);
    CHECK(group("interface.minimap_npcs") && group("interface.minimap_npcs")->name == Text::InterfaceSecMinimap);
    CHECK(group("interface.net_badge") == group("interface.minimap_npcs"));  // what the eye is on: the minimap
    CHECK(group("interface.arrows_walk") && group("interface.arrows_walk")->area == catalogue::Area::Controls);
    CHECK(group("camera.tilt") && group("camera.tilt")->area == catalogue::Area::Controls);
    CHECK(group("notify.whisper") && group("notify.whisper")->area == catalogue::Area::Sound);
    CHECK(group("sound.output") && group("sound.output")->area == catalogue::Area::Sound);
    // «Моделі нашим рендером» works in the top view too: not a row of «3D-режим»
    CHECK(group("view3d.own_models") && group("view3d.own_models")->area == catalogue::Area::Speed);
    CHECK(group("view3d.vault") && group("view3d.vault")->area == catalogue::Area::View3d);
    CHECK(group("ai.model_trees") && group("ai.model_trees")->area == catalogue::Area::Textures);
    CHECK(group("debug.log") && group("debug.log")->area == catalogue::Area::Diagnostics);
    // an effect in its group of «Ефекти», its parts and sliders under it; the clock with the day and the night
    CHECK(group("effects.water") && group("effects.water")->area == catalogue::Area::Picture);
    CHECK(group("effects.water") == group("effects.group_waters"));
    CHECK(group("effects.clock") == group("effects.group_time"));
    const catalogue::Row* foam = catalogue::find("effects.water_foam");
    CHECK(foam && foam->under == "effects.water" && foam->level == catalogue::Level::Detail);
    const catalogue::Row* waves = catalogue::find("effects.water_waves");
    CHECK(waves && waves->under == "effects.water" && waves->level == catalogue::Level::Detail);
}

TEST(catalogue_a_group_shows_seven_basic_rows_at_most) {
    for (const catalogue::Group& g : catalogue::groups()) {
        int basic = 0;
        for (const catalogue::Row& r : g.rows)
            basic += r.level == catalogue::Level::Basic && r.status == catalogue::Status::Permanent ? 1 : 0;
        if (basic > 7) std::printf("    «%s»: %d basic rows\n", tr(Lang::Uk, g.name), basic);
        CHECK(basic <= 7);
        CHECK(!g.rows.empty());
    }
}

// 3.0.29-beta.74 (the owner 2.01.2027: «Вид полосок, опыта и названия карты. это надо чтобы можно было выбирать в
// настройках»): all three chosen in the simple mode too, every look of theirs
TEST(catalogue_the_looks_he_asked_for_are_basic) {
    for (const char* key : {"interface.hp_bars", "interface.exp_gain_look", "interface.map_title"}) {
        const catalogue::Row* r = catalogue::find(key);
        CHECK(r && r->level == catalogue::Level::Basic);
        const IniSetting* s = findSetting(key);
        CHECK(s && s->tokens.size() == 4 && s->choices.size() == 4);
    }
    // 3.0.29-beta.76 (the same day: «сделай возможность выбора режимов отображения, с фоном»)
    const catalogue::Row* back = catalogue::find("interface.exp_gain_back");
    const catalogue::Row* size = catalogue::find("interface.exp_gain_size");
    CHECK(back && back->level == catalogue::Level::Basic);
    CHECK(size && size->level == catalogue::Level::Detail && size->under == "interface.exp_gain");
    const IniSetting* s = findSetting("interface.exp_gain_back");
    CHECK(s && s->tokens.size() == 5 && s->choices.size() == 5);
    for (const catalogue::Row* r : {back, size}) {
        if (!r) continue;
        CHECK(catalogue::whyNot(*r, parseConfig(""), catalogue::Now{}, Lang::Uk).empty());
        const Config words = parseConfig("[interface]\nexp_gain_look = words\n");  // plain words: nothing behind them
        const std::string why = catalogue::whyNot(*r, words, catalogue::Now{}, Lang::Uk);
        CHECK(why.find(tr(Lang::Uk, Text::InterfaceExpLookWords)) != std::string::npos);
    }
    const Config off = parseConfig("[interface]\nexp_gain = 0\n");
    if (back) CHECK(!catalogue::whyNot(*back, off, catalogue::Now{}, Lang::Uk).empty());
}

// 3.0.29-beta.78 (the same day: «полоска внизу с опытом такая маленькая что вообще не понятно что там»): its looks and
// its size under it, idle while it is off or the character block, whose numbers it has, is
TEST(catalogue_the_experience_at_the_foot) {
    const IniSetting* s = findSetting("interface.exp_bars_look");
    CHECK(s && s->tokens.size() == 3 && s->choices.size() == 3 && s->tokens[1] == std::string("row"));
    CHECK(parseConfig("").expBarsLook == ExpBarsLook::Row && parseConfig("").expBarsSize == 100);
    const Config all = parseConfig("[interface]\nexp_bars_look = two\nexp_bars_size = 130\n");
    CHECK(all.expBarsLook == ExpBarsLook::Two && all.expBarsSize == 130);
    CHECK(parseConfig("[interface]\nexp_bars_look = thin\nexp_bars_size = 20\n").expBarsSize == 70);
    const Config off = parseConfig("[interface]\nexp_bars = 0\n");
    const Config alone = parseConfig("[interface]\ncharacter = off\n");
    for (const char* key : {"interface.exp_bars_look", "interface.exp_bars_size"}) {
        const catalogue::Row* r = catalogue::find(key);
        CHECK(r && r->level == catalogue::Level::Detail && r->under == "interface.exp_bars");
        if (!r) continue;
        CHECK(catalogue::whyNot(*r, parseConfig(""), catalogue::Now{}, Lang::Uk).empty());
        CHECK(!catalogue::whyNot(*r, off, catalogue::Now{}, Lang::Uk).empty());
    }
    const catalogue::Row* bars = catalogue::find("interface.exp_bars");
    CHECK(bars && catalogue::whyNot(*bars, parseConfig(""), catalogue::Now{}, Lang::Uk).empty());
    CHECK(bars && !catalogue::whyNot(*bars, alone, catalogue::Now{}, Lang::Uk).empty());
}

// 3.0.29-beta.90: the character's circle - four rows under the block's own; what is in it idle while it is as before,
// all of them while the block is off
TEST(catalogue_the_character_s_circle) {
    const IniSetting* look = findSetting("interface.circle_look");
    CHECK(look && look->tokens.size() == 4 && look->choices.size() == 4 && look->tokens[0] == std::string("plain"));
    const Config before = parseConfig("[interface]\ncircle_look = plain\n");
    const Config off = parseConfig("[interface]\ncharacter = off\n");
    for (const char* key : {"interface.circle_look", "interface.circle_inside", "interface.circle_hat",
                            "interface.circle_numbers"}) {
        const catalogue::Row* r = catalogue::find(key);
        CHECK(r && r->level == catalogue::Level::Detail && r->under == "interface.character");
        if (!r) continue;
        CHECK(catalogue::groupOf(key) == catalogue::groupOf("interface.character"));
        CHECK(catalogue::whyNot(*r, parseConfig(""), catalogue::Now{}, Lang::Uk).empty());
        CHECK(!catalogue::whyNot(*r, off, catalogue::Now{}, Lang::Uk).empty());
        const std::string why = catalogue::whyNot(*r, before, catalogue::Now{}, Lang::Uk);
        CHECK(why.empty() == (r->key == "interface.circle_look"));
    }
}

TEST(catalogue_a_part_sits_under_a_row_of_its_group) {
    for (const catalogue::Group& g : catalogue::groups())
        for (size_t i = 0; i < g.rows.size(); ++i) {
            const catalogue::Row& r = g.rows[i];
            if (r.under.empty()) continue;
            bool before = false;
            for (size_t k = 0; k < i; ++k) before = before || g.rows[k].key == r.under;
            if (!before) std::printf("    %s under %s: not before it in its group\n", r.key.c_str(), r.under.c_str());
            CHECK(before);
            CHECK(r.level != catalogue::Level::Basic);  // a part is a detail
        }
}

TEST(catalogue_a_row_says_what_it_needs) {
    for (const catalogue::Group& g : catalogue::groups())
        for (const catalogue::Row& r : g.rows)
            for (const catalogue::Need& n : r.needs)
                if (n.kind == catalogue::NeedKind::Row) CHECK(n.key && findSetting(n.key) != nullptr);
    const auto has = [](const char* key, catalogue::NeedKind kind, const char* other = nullptr) {
        const catalogue::Row* r = catalogue::find(key);
        if (!r) return false;
        for (const catalogue::Need& n : r->needs)
            if (n.kind == kind && (!other || std::string(n.key ? n.key : "") == other)) return true;
        return false;
    };
    CHECK(has("effects.grass", catalogue::NeedKind::Direct3D12));
    CHECK(!has("effects.torch", catalogue::NeedKind::Direct3D12));
    CHECK(has("view3d.vault", catalogue::NeedKind::View3d));
    CHECK(!has("view3d.own_models", catalogue::NeedKind::View3d));  // the top view's too
    CHECK(has("view3d.dense_crowns", catalogue::NeedKind::Row, "view3d.own_models"));
    CHECK(has("view3d.dense_crowns", catalogue::NeedKind::Row, "effects.leaves_card"));
    CHECK(has("view3d.one_room", catalogue::NeedKind::Row, "view3d.room_walls"));
    CHECK(has("effects.dew", catalogue::NeedKind::Row, "effects.grass"));
    CHECK(has("frames.frame_generation", catalogue::NeedKind::Row, "quality.dlss"));
    const catalogue::Row* gaps = catalogue::find("view3d.close_gaps");
    CHECK(gaps && gaps->nextMap);
    // met by the settings shown, the renderer and the view
    const Config on = parseConfig("");
    const Config off = parseConfig("[view3d]\nown_models = 0\n");
    const catalogue::Need models{catalogue::NeedKind::Row, "view3d.own_models"};
    CHECK(catalogue::met(models, on, true, true));
    CHECK(!catalogue::met(models, off, true, true));
    const catalogue::Need dlss{catalogue::NeedKind::Row, "quality.dlss"};  // a list: not at its first word
    CHECK(!catalogue::met(dlss, parseConfig("[quality]\ndlss = off\n"), true, false));
    CHECK(catalogue::met(dlss, parseConfig("[quality]\ndlss = quality\n"), true, false));
    CHECK(catalogue::met(catalogue::Need{catalogue::NeedKind::Direct3D12}, on, true, false));
    CHECK(!catalogue::met(catalogue::Need{catalogue::NeedKind::Direct3D12}, on, false, false));
    CHECK(!catalogue::met(catalogue::Need{catalogue::NeedKind::View3d}, on, true, false));
    CHECK(catalogue::met(catalogue::Need{catalogue::NeedKind::View3d}, on, true, true));
}

TEST(catalogue_the_areas_have_names_and_rows) {
    for (int a = 0; a < catalogue::kAreaCount; ++a) {
        CHECK(std::string(tr(Lang::Uk, catalogue::areaName(catalogue::Area(a)))).size() > 2);
        int rows = 0;
        for (const catalogue::Group& g : catalogue::groups())
            rows += g.area == catalogue::Area(a) ? int(g.rows.size()) : 0;
        CHECK(rows > 0);
    }
    CHECK_EQ(std::string(tr(Lang::Uk, catalogue::areaName(catalogue::Area::Speed))), std::string("Швидкість і екран"));
    CHECK_EQ(std::string(tr(Lang::Ru, catalogue::areaName(catalogue::Area::Sound))), std::string("Звук и уведомления"));
}

// the lists made by hand before - «Інтерфейс»'s sections and the controller's rows - now read from the catalogue: the
// groups that hold [interface] rows, in its order; the windows' group (no basic row) folded behind a button
TEST(catalogue_feeds_the_interface_sections) {
    const auto holds = [](const InterfaceSection& s, const char* key) {
        return std::any_of(s.keys.begin(), s.keys.end(), [&](const char* k) { return std::string(k) == key; });
    };
    const std::vector<InterfaceSection>& secs = interfaceSections();
    CHECK(secs.size() >= 10);
    bool minimap = false, windows = false, chat = false;
    for (const InterfaceSection& s : secs) {
        minimap = minimap || (s.heading == Text::InterfaceSecMinimap && holds(s, "interface.minimap_npcs") && !s.folded);
        windows = windows || (s.heading == Text::InterfaceSecWindows && holds(s, "interface.items") && s.folded);
        // the chat's rows a group of their own (the panels' section held 32 rows)
        chat = chat || (s.heading == Text::InterfaceChat && holds(s, "interface.chat_fade") && !s.folded);
        for (const char* k : s.keys)  // 3.0.24-beta.55: [keys] (the walk mode's keys) on the page too
            CHECK(std::string(k).rfind("interface.", 0) == 0 || std::string(k).rfind("keys.", 0) == 0);
        if (s.heading != Text::InterfaceSecWindows) CHECK(!s.folded);  // one folded list: the windows'
    }
    CHECK(minimap);
    CHECK(windows);
    CHECK(chat);
}

// 3.0.21-beta.2 (step 2: the console's laboratory): the trials by area, the diagnostics that apply at once, what a
// row says about itself
TEST(catalogue_the_laboratory_lists_the_trials_by_area) {
    const std::vector<catalogue::LabSection> lab = catalogue::trials();
    // 3.0.26-beta.31 (the owner 15.12: «ок» on the verdicts): RTX Remix («Швидкість і екран») the one trial left;
    // 3.0.27: the seams by the portals (3.0.27-beta.8) a setting since
    CHECK_EQ(lab.size(), size_t(1));
    const auto section = [&](catalogue::Area a) -> const catalogue::LabSection* {
        for (const catalogue::LabSection& s : lab)
            if (s.area == a) return &s;
        return nullptr;
    };
    const catalogue::LabSection* speed = section(catalogue::Area::Speed);
    CHECK(speed && !section(catalogue::Area::View3d));  // 3.0.27: the seams by the portals a setting
    if (!speed) return;
    CHECK_EQ(int(speed->rows.size()), 1);
    CHECK_EQ(speed->rows[0]->key, std::string("renderer.remix"));
    int listed = 0, trials = 0;
    for (const catalogue::LabSection& s : lab)
        for (const catalogue::Row* r : s.rows) {
            CHECK(r->status == catalogue::Status::Trial);
            ++listed;
        }
    for (const catalogue::Group& g : catalogue::groups())
        for (const catalogue::Row& r : g.rows) trials += r.status == catalogue::Status::Trial ? 1 : 0;
    CHECK_EQ(listed, trials);  // each once
    for (size_t i = 1; i < lab.size(); ++i) CHECK(lab[i].area != lab[i - 1].area);  // an area one section
    // the diagnostics the console can switch: those that apply at once
    const std::vector<const catalogue::Row*> diag = catalogue::liveDiagnostics();
    const auto has = [&](const char* key) {
        return std::any_of(diag.begin(), diag.end(), [&](const catalogue::Row* r) { return r->key == key; });
    };
    CHECK(has("debug.log") && has("debug.xray") && has("debug.quick_acks") && has("interface.uaui_showcase"));
    CHECK(!has("debug.state_cache"));  // waits for the game's start: the settings app's developer page
    CHECK(!has("display.window_x"));
    CHECK(!has("renderer.remix"));     // a trial is not a diagnostic
}

TEST(catalogue_a_row_tells_about_itself) {
    const Config on = parseConfig("");
    const catalogue::Row* crown = catalogue::find("view3d.crown_volume");
    CHECK(crown != nullptr);
    if (!crown) return;
    catalogue::About a = catalogue::about(*crown, on, true, true, Lang::Uk);
    CHECK(a.since.empty());  // a setting since 3.0.26-beta.31: no trial's «since»
    CHECK_EQ(int(a.needs.size()), 3);
    if (a.needs.size() != 3) return;
    CHECK_EQ(a.needs[0].name, std::string("Будинки й дерева малює uaRO Graphics"));  // 3.0.21-beta.5: renamed
    CHECK_EQ(a.needs[1].name, std::string("Листя дерев швидше: рахує відеокарта"));
    CHECK_EQ(a.needs[2].name, std::string("3D-режим"));
    CHECK(a.needs[0].met && a.needs[1].met && a.needs[2].met && a.allMet());
    CHECK(!a.afterRestart && !a.nextMap && !a.empty());
    CHECK_EQ(catalogue::aboutText(a, Lang::Uk, "+", "-"),
             std::string("потрібні: +Будинки й дерева малює uaRO Graphics, +Листя дерев швидше: "
                         "рахує відеокарта, +3D-режим"));
    // the top view with the models off: two needs not met
    a = catalogue::about(*crown, parseConfig("[view3d]\nown_models = 0\n"), true, false, Lang::Ru);
    CHECK(!a.needs[0].met && a.needs[1].met && !a.needs[2].met && !a.allMet());
    CHECK_EQ(catalogue::aboutText(a, Lang::Ru, "+", "-"),
             std::string("нужны: -Дома и деревья рисует uaRO Graphics, +Листва деревьев быстрее: "
                         "считает видеокарта, -3D-режим"));
    // a row that waits for the game's start; one whose change shows from the next map; Direct3D 12
    // (3.0.21-beta.16: «Вікно з масштабом Windows» removed - RTX Remix, a trial that waits for the start, in its place)
    const catalogue::Row* remix = catalogue::find("renderer.remix");
    CHECK(remix && catalogue::about(*remix, on, true, false, Lang::Uk).afterRestart);
    if (remix)
        CHECK_EQ(catalogue::aboutText(catalogue::about(*remix, on, true, false, Lang::Uk), Lang::Uk, "+", "-"),
                 std::string("потрібні: +Direct3D 12 · після перезапуску гри"));
    const catalogue::Row* gaps = catalogue::find("view3d.close_gaps");
    CHECK(gaps && catalogue::about(*gaps, on, true, true, Lang::Uk).nextMap);
    const catalogue::Row* grass = catalogue::find("effects.grass");
    CHECK(grass != nullptr);
    if (grass) {
        // 3.0.21-beta.4: an effect needs its group on too - «Трава й дерева» (on), then Direct3D 12 (not here)
        const catalogue::About g11 = catalogue::about(*grass, on, false, false, Lang::Uk);
        CHECK_EQ(int(g11.needs.size()), 2);
        if (g11.needs.size() == 2) {
            CHECK(g11.needs[0].name == "Трава й дерева" && g11.needs[0].met);
            CHECK(g11.needs[1].name == "Direct3D 12" && !g11.needs[1].met);
        }
    }
    // a row with nothing to say: no line under it
    const catalogue::Row* bars = catalogue::find("interface.far_bars");
    CHECK(bars && catalogue::about(*bars, on, true, false, Lang::Uk).empty());
    if (bars) CHECK_EQ(catalogue::aboutText(catalogue::about(*bars, on, true, false, Lang::Uk), Lang::Uk, "+", "-"),
                       std::string());
}

// 3.0.21-beta.7: the switch of «Налаштування» itself is not a row of «Налаштування» (turned off there, the window
// with every other row was gone) - a diagnostic of the console, which Ctrl+~ opens whatever is off
TEST(catalogue_the_settings_window_is_switched_in_the_laboratory) {
    CHECK(catalogue::find("interface.options") == nullptr);
    const catalogue::Row* r = catalogue::find("interface.settings_window");
    CHECK(r != nullptr);
    if (!r) return;
    CHECK(r->status == catalogue::Status::Diagnostic);
    CHECK(catalogue::homeOf(*r) == catalogue::Home::Lab);
    bool live = false;
    for (const catalogue::Row* d : catalogue::liveDiagnostics()) live = live || d->key == "interface.settings_window";
    CHECK(live);
    const IniSetting* st = findSetting("interface.settings_window");
    CHECK(st && settingMatches(*st, "Картка налаштувань гри"));  // its name until 3.0.21-beta.7
}

// 3.0.21-beta.4 («строка сама говорит, почему не работает»): what keeps a row from doing anything now - the renderer,
// the view, a row it needs that is off (an effect's part needs its effect, an effect its group); nothing said when
// nothing is in its way
TEST(catalogue_a_row_says_why_it_does_nothing) {
    const Config on = parseConfig("");
    const auto why = [&](const char* key, const Config& c, bool d3d12, bool view3d, Lang l = Lang::Uk) {
        const catalogue::Row* r = catalogue::find(key);
        return r ? catalogue::whyNot(*r, c, d3d12, view3d, l) : std::string("?");
    };
    CHECK_EQ(why("interface.far_bars", on, true, false), std::string());
    CHECK_EQ(why("effects.grass", on, true, false), std::string());
    CHECK_EQ(why("effects.grass", on, false, false), std::string("Працює лише на Direct3D 12"));
    CHECK_EQ(why("effects.grass", on, false, false, Lang::Ru), std::string("Работает только на Direct3D 12"));
    // a part of an effect needs the effect on; an effect needs its group on
    CHECK_EQ(why("effects.torch_flame", on, true, false), std::string());
    CHECK_EQ(why("effects.torch_flame", parseConfig("[effects]\ntorch = 0\n"), true, false),
             std::string("Щоб працювало, увімкніть: «Живі смолоскипи»"));
    CHECK_EQ(why("effects.torch", parseConfig("[effects]\ngroup_fire = 0\n"), true, false),
             std::string("Щоб працювало, увімкніть: «Вогонь і дим»"));
    CHECK_EQ(why("effects.group_fire_strength", parseConfig("[effects]\ngroup_fire = 0\n"), true, false),
             std::string("Щоб працювало, увімкніть: «Вогонь і дим»"));
    CHECK_EQ(why("effects.torch_flame", parseConfig("[effects]\ngroup_fire = 0\ntorch = 0\n"), true, false),
             std::string("Щоб працювало, увімкніть: «Вогонь і дим», «Живі смолоскипи»"));
    CHECK_EQ(why("effects.group_fire", parseConfig("[effects]\ngroup_fire = 0\n"), true, false), std::string());
    // another row it needs, and the renderer, in one line
    CHECK_EQ(why("effects.dew", on, true, false), std::string("Щоб працювало, увімкніть: «Трава»"));
    CHECK_EQ(why("effects.lit_dust", parseConfig("[effects]\nmotes = 0\n"), false, false),
             std::string("Працює лише на Direct3D 12 \xC2\xB7 Щоб працювало, увімкніть: "
                         "«Пилок і порошинки в повітрі»"));
    // 3.0.25-beta.4: the footprints drawn by Direct3D 11 too (Renderer11::applySteps) - its row alone
    CHECK_EQ(why("effects.footprints", parseConfig("[effects]\nactor_shadows = 0\n"), false, false),
             std::string("Щоб працювало, увімкніть: «Тіні від сонця й вогню»"));
    CHECK_EQ(why("effects.seasons", on, false, false), std::string());  // the seasons: Direct3D 11's ground life too
    // the 3D view's own area needs no telling that it is the 3D view's; a row of another area does
    CHECK_EQ(why("view3d.vault", on, true, false), std::string());
    CHECK_EQ(why("view3d.fast_ground", on, true, false), std::string("Працює лише у 3D-режимі"));
    CHECK_EQ(why("view3d.fast_ground", on, true, true), std::string());
    // 3.0.29-beta.63: one of two will do
    CHECK_EQ(why("view3d.one_room", parseConfig("[view3d]\nceiling = 0\n"), true, true), std::string());
    CHECK_EQ(why("view3d.one_room", parseConfig("[view3d]\nroom_walls = 0\n"), true, true), std::string());
    CHECK_EQ(why("view3d.one_room", parseConfig("[view3d]\nceiling = 0\nroom_walls = 0\n"), true, true),
             std::string("Щоб працювало, увімкніть: «Домальовані стіни, стелі та склепіння» або «Стеля в "
                         "приміщеннях»"));
    CHECK_EQ(why("view3d.room_walls", on, false, true), std::string());  // on Direct3D 11 too
    // when a change shows
    CHECK_EQ(why("view3d.close_gaps", on, true, true), std::string("Зміна діє з наступної карти"));
}

// 3.0.21-beta.10 (the owner: «иногда когда чтото в настройках выбираю то ничего не меняется. если надо перегружать
// для этого игру то надо делать подсказку»; his log: «Пора року» five times in three seconds, the 3D view's «Кут
// огляду» dragged in the usual view): a row says every reason known for a change not to show now - the other
// renderer, a row it stands on, the map that has nothing of it, the next map
// 3.0.29-beta.79: the client ships an AI of its own in AI\\USER_AI, ours is never put over another - the box and what
// stands under it did nothing for anyone, and did not say so
TEST(catalogue_our_ai_beside_another) {
    const Config c;
    catalogue::Now now;
    for (const char* key : {"interface.homun_ai", "interface.homun_aggressive", "interface.homun_defend"}) {
        const catalogue::Row* r = catalogue::find(key);
        CHECK(r != nullptr);
        if (!r) continue;
        now.otherAi = false;
        CHECK(catalogue::whyNot(*r, c, now, Lang::Uk).find("USER_AI") == std::string::npos);
        now.otherAi = true;
        CHECK(catalogue::whyNot(*r, c, now, Lang::Uk).find("USER_AI") != std::string::npos);
    }
    const catalogue::Row* other = catalogue::find("interface.hunt_panel");
    CHECK(other && catalogue::whyNot(*other, c, now, Lang::En).find("USER_AI") == std::string::npos);
}

TEST(catalogue_a_row_says_why_a_change_does_not_show) {
    const Config on = parseConfig("");
    const auto why = [&](const char* key, const Config& c, const catalogue::Now& now, Lang l = Lang::Uk) {
        const catalogue::Row* r = catalogue::find(key);
        return r ? catalogue::whyNot(*r, c, now, l) : std::string("?");
    };
    catalogue::Now top;  // Direct3D 12, the usual view, the map not known
    // a row of the 3D view listed outside its own entry (the search, «Змінені») says the view it needs
    catalogue::Now found = top;
    found.ownEntry = false;
    CHECK_EQ(why("view3d.fov_first", on, top), std::string());  // in its entry the entry's note says it once
    CHECK_EQ(why("view3d.fov_first", on, found), std::string("Працює лише у 3D-режимі"));
    found.view3d = true;
    CHECK_EQ(why("view3d.fov_first", on, found), std::string());
    // 3.0.27-beta.95: the neighbouring maps left out of the super-light mode
    CHECK(why("view3d.near_maps", parseConfig("[quality]\nsuper_light = 1\n[effects]\nown_ground_card = 1\n"), found)
              .find("супер-легкому") != std::string::npos);
    CHECK_EQ(why("view3d.near_maps_light", parseConfig("[quality]\nsuper_light = 1\n"), found), std::string());
    CHECK(why("view3d.near_maps_light", on, found).find("Супер-легкий режим") != std::string::npos);
    // 3.0.28-beta.1: «Роздільність світу» on both, but where the world has a size of its own
    const Config plain = parseConfig("[quality]\nmsaa = 0\ndlss = off\n");
    CHECK_EQ(why("quality.world_scale", plain, top), std::string());
    CHECK_EQ(why("quality.world_scale", parseConfig("[quality]\nmsaa = 4\ndlss = off\n"), top),
             std::string("Не діє з DLSS, TAA або MSAA: спершу вимкніть їх"));
    CHECK_EQ(why("quality.world_scale", parseConfig("[quality]\nmsaa = 0\ndlss = quality\n"), top, Lang::Ru),
             std::string("Не действует с DLSS, TAA или MSAA: сначала выключите их"));
    CHECK(why("frames.keep_world", parseConfig("[frames]\nkeep_fps = 60\nkeep_effects = 1\n"), top)
              .find("Не вимикати ефекти") != std::string::npos);
    catalogue::Now eleven = top;
    eleven.direct3d12 = false;
    CHECK_EQ(why("quality.world_scale", on, eleven), std::string());
    // rows that stand on another row
    CHECK_EQ(why("quality.alpha_to_coverage", parseConfig("[quality]\nmsaa = 1\n"), top),
             std::string("Щоб працювало, увімкніть: «Згладжування країв (MSAA)»"));
    CHECK_EQ(why("quality.alpha_to_coverage", parseConfig("[quality]\nmsaa = 4\n"), top), std::string());
    CHECK_EQ(why("display.window_art", parseConfig("[display]\ncrisp_text = 0\n"), top),
             std::string("Щоб працювало, увімкніть: «Чіткий текст»"));
    CHECK_EQ(why("frames.battery_fps", parseConfig("[frames]\nbattery_saver = 0\n"), top),
             std::string("Щоб працювало, увімкніть: «Берегти батарею ноутбука»"));
    // the map: nothing of it shows here - the weather indoors, the year in a cave or the desert; a map not known
    // says nothing, a field says nothing
    catalogue::Now indoors = top;
    indoors.map = "prt_in";
    CHECK_EQ(why("effects.weather_kind", on, indoors), std::string("На цій карті цього не видно"));
    CHECK_EQ(why("effects.weather", on, indoors, Lang::Ru), std::string("На этой карте этого не видно"));
    CHECK_EQ(why("effects.season", on, indoors), std::string("На цій карті цього не видно"));
    CHECK_EQ(why("effects.grass", on, indoors), std::string("На цій карті цього не видно"));
    // a part of an effect the map lacks says it too, after what it needs
    CHECK_EQ(why("effects.dew", on, indoors),
             std::string("Щоб працювало, увімкніть: «Трава» \xC2\xB7 На цій карті цього не видно"));
    catalogue::Now field = top;
    field.map = "prt_fild08";
    // the weather's kind is a choice: any kind falls on a field, whatever is chosen now; «Погода» itself shows
    // nothing while the sky chosen is clear (the field has no weather of its own)
    CHECK_EQ(why("effects.weather_kind", on, field), std::string());
    CHECK_EQ(why("effects.weather", on, field), std::string("На цій карті цього не видно"));
    CHECK_EQ(why("effects.weather", parseConfig("[effects]\nweather_kind = rain\n"), field), std::string());
    CHECK_EQ(why("effects.season", on, field), std::string());
    CHECK_EQ(why("effects.grass", on, field), std::string());
    catalogue::Now desert = top;
    desert.map = "moc_fild01";
    CHECK_EQ(why("effects.season", on, desert), std::string("На цій карті цього не видно"));
    // when a change shows: the aura is made when the character appears, the full colours with a texture's loading
    CHECK_EQ(why("effects.aura", on, top), std::string("Зміна діє з наступної карти"));
    CHECK_EQ(why("quality.full_colour", on, top), std::string("Зміна діє з наступної карти"));
}

// 3.0.21-beta.5 (the concept's question 5, the owner: «делай» on the list of names): a name says what is seen - the
// inner words (our renderer, a library's file, «нова бібліотека», a trial's «(експеримент)») are out of the names
// of the rows players see; a row is still found by the name it had
// 3.0.27-beta.86: so are a new level's marks
TEST(catalogue_the_new_levels_marks_are_a_part_of_the_character_block) {
    const catalogue::Row* r = catalogue::find("interface.level_marks");
    CHECK(r != nullptr);
    if (!r) return;
    CHECK(r->under == "interface.character" && r->status == catalogue::Status::Permanent);
    CHECK(catalogue::groupOf("interface.level_marks") == catalogue::groupOf("interface.character"));
    const std::string why = catalogue::whyNot(*r, parseConfig("[interface]\ncharacter = off\n"), catalogue::Now{},
                                              Lang::Uk);
    CHECK(why.find("Блок персонажа") != std::string::npos);
    CHECK(catalogue::whyNot(*r, parseConfig(""), catalogue::Now{}, Lang::Uk).empty());
}

// 3.0.21-beta.12: the 3D view's buttons on the character block - a part of «Блок персонажа» (shown right under it in
// the game's «Налаштування»), nothing to do while the block is off
TEST(catalogue_the_3d_views_buttons_are_a_part_of_the_character_block) {
    const catalogue::Row* r = catalogue::find("interface.view3d_buttons");
    CHECK(r != nullptr);
    if (!r) return;
    CHECK(r->under == "interface.character" && r->status == catalogue::Status::Permanent);
    CHECK(catalogue::homeOf(*r) == catalogue::Home::Game);
    const catalogue::Group* g = catalogue::groupOf("interface.view3d_buttons");
    CHECK(g != nullptr && g == catalogue::groupOf("interface.character"));
    const std::string why = catalogue::whyNot(*r, parseConfig("[interface]\ncharacter = off\n"), catalogue::Now{},
                                              Lang::Uk);
    CHECK(why.find("Блок персонажа") != std::string::npos);
    CHECK(catalogue::whyNot(*r, parseConfig(""), catalogue::Now{}, Lang::Uk).empty());
}

TEST(catalogue_names_say_what_is_seen) {
    const auto name = [](const char* key, Lang l) {
        const IniSetting* s = findSetting(key);
        return std::string(s ? tr(l, s->label) : "?");
    };
    CHECK_EQ(name("view3d.own_models", Lang::Uk), std::string("Будинки й дерева малює uaRO Graphics"));
    CHECK_EQ(name("view3d.own_models", Lang::Ru), std::string("Дома и деревья рисует uaRO Graphics"));
    CHECK_EQ(name("effects.own_ground_card", Lang::Uk), std::string("Своя земля швидше: рахує відеокарта"));
    CHECK_EQ(name("effects.leaves_card", Lang::Uk), std::string("Листя дерев швидше: рахує відеокарта"));
    CHECK_EQ(name("quality.batch_ground", Lang::Uk), std::string("Земля гри швидше: одним малюванням"));
    CHECK_EQ(name("client.roext", Lang::Uk), std::string("Вікно, миша й клавіші гри — від uaRO Graphics"));
    CHECK_EQ(name("client.cps", Lang::Uk), std::string("Читання архівів гри — від uaRO Graphics"));
    CHECK_EQ(name("client.bink", Lang::Uk), std::string("Без відеобібліотеки Bink"));
    CHECK_EQ(name("client.ijl", Lang::Uk), std::string("Картинки JPEG і знімки екрана — від uaRO Graphics"));
    CHECK_EQ(name("client.mss", Lang::Uk), std::string("Звук гри — від uaRO Graphics"));
    CHECK_EQ(name("renderer.bridge", Lang::Uk), std::string("Малювати в окремому 64-бітному процесі"));
    CHECK_EQ(name("renderer.cross_present", Lang::Uk),
             std::string("Ноутбук із двома відеокартами: показ через відеокарту екрана"));
    CHECK_EQ(name("quality.taa", Lang::Uk), std::string("Згладжування TAA (будь-яка відеокарта)"));
    CHECK_EQ(name("interface.uaui_motion", Lang::Uk), std::string("Плавний рух вікон і кнопок"));
    CHECK_EQ(name("interface.uaui_effects", Lang::Uk), std::string("Тіні й світіння вікон"));
    CHECK_EQ(name("interface.pack_icons", Lang::Uk), std::string("Чіткі іконки з пакета текстур"));
    CHECK_EQ(name("interface.theme", Lang::Uk), std::string("Тема інтерфейсу"));  // 3.0.24-beta.19
    CHECK_EQ(name("interface.theme_trade", Lang::Uk), std::string("Тема: торгівля"));
    CHECK_EQ(name("interface.accent", Lang::Uk), std::string("Колір акценту"));
    CHECK_EQ(name("sound.engine", Lang::Uk), std::string("Об'ємний звук"));
    CHECK_EQ(name("view3d.shadows", Lang::Uk), std::string("Тіні від будинків і дерев"));
    CHECK_EQ(name("interface.predict_walk", Lang::Uk), std::string("Хода без очікування сервера"));
    CHECK_EQ(name("renderer.remix", Lang::Uk), std::string("RTX Remix"));
    // 3.0.21-beta.7: the console is the laboratory - Alt+D in the game's detail window's place opens «Налаштування»
    CHECK_EQ(name("interface.detail_console", Lang::Uk), std::string("Alt+D відкриває «Налаштування»"));
    CHECK_EQ(name("interface.detail_console", Lang::Ru), std::string("Alt+D открывает «Настройки»"));
    // found by the name before, in each language
    const IniSetting* models = findSetting("view3d.own_models");
    CHECK(models && settingMatches(*models, "моделі нашим рендером"));
    CHECK(models && settingMatches(*models, "модели нашим рендером"));
    CHECK(models && settingMatches(*models, "models by our renderer"));
    const IniSetting* detail = findSetting("interface.detail_console");
    CHECK(detail && settingMatches(*detail, "консоль графіки"));
    // the file's name stays in the hint
    const IniSetting* ijl = findSetting("client.ijl");
    CHECK(ijl && std::string(tr(Lang::Uk, ijl->hint)).find("ijl15.dll") != std::string::npos);
    const IniSetting* mss = findSetting("client.mss");
    CHECK(mss && std::string(tr(Lang::Uk, mss->hint)).find("mss32.dll") != std::string::npos);
    const IniSetting* cps = findSetting("client.cps");
    CHECK(cps && std::string(tr(Lang::Ru, cps->hint)).find("cps.dll") != std::string::npos);
    // no name of a row players see holds the inner words, in any language
    const char* const inner[] = {".dll",          "нова бібліотека", "новая библиотека", "new library",
                                 "(експеримент)", "(эксперимент)",   "(experiment)",     "(an experiment)",
                                 "(проба)",       "(trial)",         "(тест)",           "(test)",
                                 "(перевірка)",   "(проверка)",      "рендером",         "пачками"};
    for (const catalogue::Group& g : catalogue::groups())
        for (const catalogue::Row& r : g.rows) {
            if (r.status == catalogue::Status::Diagnostic) continue;
            const IniSetting* s = findSetting(r.key);
            if (!s) continue;
            for (Lang l : {Lang::Uk, Lang::Ru, Lang::En})
                for (const char* word : inner) {
                    const bool has = std::string(tr(l, s->label)).find(word) != std::string::npos;
                    if (has) std::printf("    %s: «%s» holds «%s»\n", r.key.c_str(), tr(l, s->label), word);
                    CHECK(!has);
                }
        }
}

// 3.0.21-beta.16 (before 3.0.21, the owner's «ок» to the trials' verdicts): «Підсвітити, куди можна дійти», «Вікно з
// масштабом Windows» and «Direct3D 11 у власному потоці» removed whole; «Хода без очікування сервера» a setting of
// its group (a detail, off); the crowns, the 3D view's shadows and RTX Remix stay trials
TEST(catalogue_trials_decided_for_3_0_21) {
    for (const char* k : {"interface.minimap_reach", "renderer.render_thread"}) {
        CHECK(catalogue::find(k) == nullptr);
        CHECK(findSetting(k) == nullptr);
    }
    // 3.0.22-beta.6 (idea 10, «убрать рывки 72/48»): «Вікно в справжніх пікселях» back - a setting, auto by default
    const catalogue::Row* dpi = catalogue::find("display.dpi_aware");
    CHECK(dpi && dpi->status == catalogue::Status::Permanent && dpi->level == catalogue::Level::Detail);
    const catalogue::Row* walk = catalogue::find("interface.predict_walk");
    CHECK(walk && walk->status == catalogue::Status::Permanent && walk->level == catalogue::Level::Detail);
    if (walk) CHECK(catalogue::homeOf(*walk) == catalogue::Home::Game);
    std::vector<std::string> trials;
    for (const catalogue::LabSection& s : catalogue::trials())
        for (const catalogue::Row* r : s.rows) trials.push_back(r->key);
    std::sort(trials.begin(), trials.end());
    // 3.0.26-beta.31: the verdicts of 15.12; 3.0.27: the seams by the portals a setting (27.12)
    CHECK(trials == (std::vector<std::string>{"renderer.remix"}));
    const catalogue::Row* seams = catalogue::find("view3d.seams_by_portals");
    CHECK(seams && seams->status == catalogue::Status::Permanent && seams->level == catalogue::Level::Detail);
}

// 3.0.24-beta.19 (the themes): the theme a basic row of its own group, first on «Інтерфейс»; the groups and the
// accent in the full mode; the glass windows gone
TEST(catalogue_theme_is_basic_groups_and_accent_detail) {
    const catalogue::Row* th = catalogue::find("interface.theme");
    CHECK(th && th->level == catalogue::Level::Basic && catalogue::homeOf(*th) == catalogue::Home::Game);
    for (const char* k : {"interface.theme_hud", "interface.theme_chat", "interface.theme_items",
                          "interface.theme_trade", "interface.theme_windows", "interface.theme_settings",
                          "interface.accent"}) {
        const catalogue::Row* r = catalogue::find(k);
        CHECK(r && r->level == catalogue::Level::Detail && catalogue::homeOf(*r) == catalogue::Home::Game);
    }
    CHECK(catalogue::find("interface.uaui_glass") == nullptr);
    CHECK(interfaceSections().front().heading == Text::InterfaceSecTheme);
    CHECK(interfaceSections().front().keys.front() == std::string("interface.theme"));
    CHECK(!interfaceSections().front().folded);
}

// 3.0.24-beta.41 (the laptop's effects run: «Тіні від факелів» and «Відбиття світу у воді» on in «Класика» showed
// nothing - both are drawn in the remaster mode alone): the row says so in the classic mode; auto leaves it to the card
// 3.0.25-beta.13 (the owner 9.12 «ты про елку говорил в пронте. я ее так и не нашел» - «Свято» on «Авто» on the 9th
// of December): the holiday's parts say their days while the holiday is not on, «Ніколи» chosen, the tree where it
// stands and that it comes with Prontera entered anew, the fireworks their minutes; a date not known says no days
TEST(catalogue_holiday_parts_say_their_days) {
    const auto why = [&](const char* key, const Config& c, const catalogue::Now& now, Lang l = Lang::Uk) {
        const catalogue::Row* r = catalogue::find(key);
        return r ? catalogue::whyNot(*r, c, now, l) : std::string("?");
    };
    const Config autoDays = parseConfig("[effects]\nseasons = 1\n");
    const Config always = parseConfig("[effects]\nseasons = 1\nholiday = always\n");
    const Config never = parseConfig("[effects]\nseasons = 1\nholiday = never\n");
    catalogue::Now dec9;
    dec9.month = 12;
    dec9.day = 9;
    const std::string days =
        "Свято — з 15.12 до 15.01 за календарем комп'ютера; щоб побачити зараз: «Свято» → «Завжди»";
    const std::string tree =
        "Стоїть у квітнику на північний захід від фонтана — з'являється, коли знову зайти в Пронтеру";
    CHECK_EQ(why("effects.holiday_garlands", autoDays, dec9), days);
    CHECK_EQ(why("effects.holiday_tree", autoDays, dec9), days + " · " + tree);
    CHECK_EQ(why("effects.holiday_garlands", autoDays, dec9, Lang::Ru),
             std::string("Праздник — с 15.12 по 15.01 по календарю компьютера; чтобы увидеть сейчас: «Праздник» → "
                         "«Всегда»"));
    CHECK_EQ(why("effects.holiday_garlands", always, dec9), std::string());
    CHECK_EQ(why("effects.holiday_tree", always, dec9), tree);
    CHECK_EQ(why("effects.holiday_garlands", never, dec9), std::string("«Свято»: «Ніколи»"));
    catalogue::Now dec20 = dec9;
    dec20.day = 20;
    CHECK_EQ(why("effects.holiday_garlands", autoDays, dec20), std::string());
    catalogue::Now unknown;  // no date: no days said
    CHECK_EQ(why("effects.holiday_garlands", autoDays, unknown), std::string());
    const std::string minutes =
        "У новорічну північ: 1.1, 00:00–00:10 за годинником комп'ютера; із «Свято» → «Завжди» — першу хвилину кожної "
        "години";
    CHECK_EQ(why("effects.holiday_fireworks", autoDays, dec9), minutes);
    CHECK_EQ(why("effects.holiday_fireworks", always, dec9), minutes);
    CHECK_EQ(why("effects.holiday_fireworks", never, dec9), std::string("«Свято»: «Ніколи»"));
}

// 3.0.25-beta.21 (RO Classic+ 9): the snowmen and Lutie's tune say their days as the tree, then where they are and
// when they come - Prontera entered anew; the tune the game's music on
TEST(catalogue_holiday_snowmen_and_music_say_where) {
    const auto why = [&](const char* key, const Config& c, const catalogue::Now& now, Lang l = Lang::Uk) {
        const catalogue::Row* r = catalogue::find(key);
        return r ? catalogue::whyNot(*r, c, now, l) : std::string("?");
    };
    const Config autoDays = parseConfig("[effects]\nseasons = 1\nholiday_snowmen = 1\nholiday_music = 1\n");
    const Config always =
        parseConfig("[effects]\nseasons = 1\nholiday = always\nholiday_snowmen = 1\nholiday_music = 1\n");
    const Config never =
        parseConfig("[effects]\nseasons = 1\nholiday = never\nholiday_snowmen = 1\nholiday_music = 1\n");
    catalogue::Now dec9;
    dec9.month = 12;
    dec9.day = 9;
    const std::string days =
        "Свято — з 15.12 до 15.01 за календарем комп'ютера; щоб побачити зараз: «Свято» → «Завжди»";
    const std::string snowmen =
        "Стоять у трьох інших квітниках біля фонтана — з'являються, коли знову зайти в Пронтеру";
    const std::string music =
        "Мелодія Лютьє заграє замість мелодії Пронтери, коли знову зайти в Пронтеру (музика гри увімкнена)";
    CHECK_EQ(why("effects.holiday_snowmen", autoDays, dec9), days + " · " + snowmen);
    CHECK_EQ(why("effects.holiday_music", autoDays, dec9), days + " · " + music);
    CHECK_EQ(why("effects.holiday_snowmen", always, dec9), snowmen);
    CHECK_EQ(why("effects.holiday_music", always, dec9), music);
    CHECK_EQ(why("effects.holiday_music", never, dec9), "«Свято»: «Ніколи» · " + music);
    CHECK_EQ(why("effects.holiday_snowmen", always, dec9, Lang::En),
             std::string("They stand in the three other flowerbeds by the fountain - they show on entering Prontera "
                         "anew"));
    CHECK_EQ(why("effects.holiday_music", always, dec9, Lang::Ru),
             std::string("Мелодия Лютье заиграет вместо мелодии Пронтеры, когда снова зайти в Пронтеру (музыка игры "
                         "включена)"));
}

TEST(catalogue_remaster_only_rows_say_why) {
    const auto why = [&](const char* key, const Config& c, Lang l = Lang::Uk) {
        const catalogue::Row* r = catalogue::find(key);
        return r ? catalogue::whyNot(*r, c, true, false, l) : std::string("?");
    };
    const Config classic = parseConfig("[effects]\npreset = custom\ntier = classic\ntorch = 1\nwater = 1\n");
    const Config remaster = parseConfig("[effects]\npreset = custom\ntier = remaster\ntorch = 1\nwater = 1\n");
    const Config autoTier = parseConfig("[effects]\npreset = custom\ntier = auto\ntorch = 1\nwater = 1\n");
    for (const char* key : {"effects.torch_shadows", "effects.world_reflections"}) {
        CHECK_EQ(why(key, classic), std::string("Лише в режимі «Ремастер»"));
        CHECK_EQ(why(key, classic, Lang::Ru), std::string("Только в режиме «Ремастер»"));
        CHECK_EQ(why(key, remaster), std::string());
        CHECK_EQ(why(key, autoTier), std::string());
    }
    // the others as before
    CHECK_EQ(why("effects.torch_flame", classic), std::string());
}

// 3.0.24-beta.68 (the full check 29.11: on a weak card «auto» leaves the ground card off and the near ring needs it -
// on the Radeon 610M it was not drawn at all; drawn by force 7-34 ms a picture; the owner: «сделай» - off there as
// now, said plainly): «Сусідні карти поруч» says what it needs - the ground by the card
TEST(catalogue_near_maps_say_they_need_the_ground_card) {
    const auto why = [](const Config& c, bool d3d12) {
        const catalogue::Row* r = catalogue::find("view3d.near_maps");
        return r ? catalogue::whyNot(*r, c, d3d12, true, Lang::Uk) : std::string("?");
    };
    CHECK_EQ(why(parseConfig("[effects]\nown_ground_card = 0\n"), true),
             std::string("Щоб працювало, увімкніть: «Своя земля швидше: рахує відеокарта»"));
    CHECK_EQ(why(parseConfig("[effects]\nown_ground_card = 1\n"), true), std::string());
    // 3.0.29-beta.27 (the owner: «переноси»): by Direct3D 11 too, by the ground card there as well
    CHECK_EQ(why(parseConfig("[effects]\nown_ground_card = 1\n"), false), std::string());
    CHECK_EQ(why(parseConfig("[effects]\nown_ground_card = 0\n"), false),
             std::string("Щоб працювало, увімкніть: «Своя земля швидше: рахує відеокарта»"));
}

// 3.0.26-beta.31 (the owner 15.12: «ок» on the trials' verdicts): the 3D view's shadows, fuller crowns and crowns with a
// body - settings in Alt+O («3D view → Grass and trees»), off by default, the files' words kept; the crowns' light gone;
// the item windows' and the friends' invite's own packets built in - no switch, always on
TEST(catalogue_trials_verdicts_15_12) {
    for (const char* k : {"view3d.shadows", "view3d.dense_crowns", "view3d.crown_volume"}) {
        const catalogue::Row* r = catalogue::find(k);
        CHECK(r && r->status == catalogue::Status::Permanent && r->level == catalogue::Level::Detail);
        if (r) CHECK(catalogue::homeOf(*r) == catalogue::Home::Game);
    }
    const Config d = parseConfig("");
    CHECK(!d.effects.sunShadows3d && !d.effects.denseCrowns && !d.effects.crownVolume);
    const Config kept = parseConfig("[view3d]\nshadows = 1\ndense_crowns = 1\ncrown_volume = 1\n");
    CHECK(kept.effects.sunShadows3d && kept.effects.denseCrowns && kept.effects.crownVolume);
    for (const char* k : {"view3d.crown_light", "interface.items_packets", "interface.shop_packets",
                          "interface.storage_packets", "interface.trade_packets", "interface.cart_packets",
                          "interface.vend_packets", "interface.vend_open_packets", "interface.party_invite"}) {
        CHECK(catalogue::find(k) == nullptr);
        CHECK(settings::findSetting(k) == nullptr);
    }
}

// 3.0.27-beta.77 (F185): what a map's own ground and its neighbours are read for acts at once (core/map_wishes) -
// neither the window's line under a setting nor its hint puts the change off to the next map
TEST(catalogue_the_ground_and_the_neighbours_act_at_once) {
    for (const char* key : {"view3d.near_maps", "view3d.ease_seams", "view3d.real_towns", "view3d.seams_by_portals",
                            "view3d.far_maps", "view3d.world_sea", "view3d.far_textures", "view3d.room_walls"}) {
        const catalogue::Row* row = catalogue::find(key);
        const IniSetting* setting = findSetting(key);
        CHECK(row && setting);
        if (!row || !setting) continue;
        CHECK(!row->nextMap);
        CHECK(appliesNow(key));
        for (Lang l : {Lang::En, Lang::Uk, Lang::Ru}) {
            const std::string hint = tr(l, setting->hint);
            bool later = false;
            for (const char* words : {"from the next map", "з наступної карти", "со следующей карты"})
                later = later || hint.find(words) != std::string::npos;
            if (later) std::printf("    %s puts it off: %s\n", key, hint.c_str());
            CHECK(!hint.empty() && !later);
        }
    }
}

// 3.0.27-beta.89: the newcomer's card is brought back by the path it says when hidden, in the plain list («Просто»)
TEST(catalogue_the_newcomers_card_stands_where_it_says) {
    const catalogue::Row* r = catalogue::find("interface.next_step");
    const catalogue::Group* g = nullptr;
    for (const catalogue::Group& each : catalogue::groups())
        for (const catalogue::Row& row : each.rows)
            if (row.key == "interface.next_step") g = &each;
    CHECK(r && g && r->level == catalogue::Level::Basic);
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru})
        if (g) CHECK(std::string(tr(l, Text::NextBack)).find(tr(l, g->name)) != std::string::npos);
}
