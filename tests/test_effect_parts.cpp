#include <string>

#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/settings/effects_layout.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::settings;

namespace {

// The box a check sits under on the Effects page (and in the game's console), or "" under none.
std::string boxOf(const std::string& check) {
    const EffectLayout* fx = effectLayout();
    for (int e = 0; e < effectLayoutCount(); ++e)
        for (int k = 0; k < kLayoutChecks && fx[e].checks[k]; ++k)
            if (check == fx[e].checks[k]) return fx[e].box;
    return "";
}

}  // namespace

TEST(effect_parts_have_their_own_boxes_under_the_effect) {
    // 2.4: what an effect draws besides its main picture has a box of its own under it - on, as it was drawn before
    static const char* const kParts[][2] = {
        {"effects.water", "effects.water_foam"},       {"effects.water", "effects.water_glints"},
        {"effects.water", "effects.caustics"},         {"effects.water", "effects.waterfalls"},
        {"effects.footprints", "effects.step_dust"},   {"effects.footprints", "effects.footprints_by_gait"},
        {"effects.seasons", "effects.season_snow"},    {"effects.seasons", "effects.season_grass"},
        {"effects.seasons", "effects.season_roads"},   {"effects.seasons", "effects.season_paths"},  // 3.0.25-beta.4
        {"effects.seasons", "effects.season_tree_snow"},
        {"effects.seasons", "effects.season_snowfall"}, {"effects.seasons", "effects.season_drifts"},  // 3.0.25-beta.5
        {"effects.seasons", "effects.season_blizzard"}, {"effects.seasons", "effects.season_ice"},
        {"effects.seasons", "effects.season_falls"},    {"effects.seasons", "effects.season_sea"},
        {"effects.seasons", "effects.season_sky"},      {"effects.seasons", "effects.season_short_day"},
        {"effects.seasons", "effects.season_cool"},
        {"effects.seasons", "effects.season_roofs"},    {"effects.seasons", "effects.season_windows"},  // 3.0.25-beta.6
        {"effects.seasons", "effects.season_wind"},     {"effects.seasons", "effects.season_crunch"},
        {"effects.seasons", "effects.holiday_garlands"}, {"effects.seasons", "effects.holiday_tree"},
        {"effects.seasons", "effects.holiday_fireworks"},
        {"effects.seasons", "effects.season_blossom"},  {"effects.seasons", "effects.season_autumn"},  // 3.0.25-beta.7
        {"effects.seasons", "effects.season_ui"},       {"effects.seasons", "effects.season_login"},
        {"effects.seasons", "effects.season_minimap"},
        {"effects.motes", "effects.pollen"},           {"effects.motes", "effects.indoor_dust"},
        {"effects.weather", "effects.rain_splashes"},  {"effects.weather", "effects.overcast"},
        {"effects.no_game_fog", "effects.thin_dungeon_fog"}, {"effects.heat", "effects.desert_heat"},
        {"effects.shafts", "effects.sky_rays"},        {"effects.tree_tints", "effects.tree_seasons"},
        {"effects.butterflies", "effects.dragonflies"}, {"effects.night_fireflies", "effects.fireflies_light"},
        {"effects.moon_light", "effects.moon_beams"},  {"effects.fire_light", "effects.light_orbs"}};
    const Config defaults = parseConfig("");
    for (const auto& p : kParts) {
        if (boxOf(p[1]) != p[0]) std::printf("  not under %s: %s\n", p[0], p[1]);
        CHECK(boxOf(p[1]) == p[0]);
        const IniSetting* s = findSetting(p[1]);
        CHECK(s != nullptr);
        if (!s) continue;
        CHECK(s->control == Control::Check);
        CHECK(tokenOf(*s, defaults) == "1");
        CHECK(effect_groups::memberOf(p[1]) == nullptr);  // the effect's, not a switch of a group
        Config off = defaults;
        off.effects = effectsOff();
        CHECK(tokenOf(*s, off) == "0");  // Pause shows the game's own picture
    }
}

TEST(effect_pebbles_are_gone) {
    // 2.4: the pebbles were specks a few pixels across over every paved square - gone; their old line is read and left
    CHECK(findSetting("effects.ground_clutter") == nullptr);
    CHECK(effect_groups::memberOf("effects.ground_clutter") == nullptr);
    CHECK(boxOf("effects.ground_clutter").empty());
    CHECK(parseConfig("[effects]\nground_clutter = 1\n").effects == parseConfig("").effects);
}

TEST(effect_soft_map_light_is_gone) {
    // 2.7.33 (the user's choice, «1»): 2.7.32's «Світло карти без пересвіту» made no difference by the sewers' torch -
    // the wall plain and its light strong - gone; its old line is read and left
    CHECK(findSetting("effects.soft_map_light") == nullptr);
    CHECK(effect_groups::memberOf("effects.soft_map_light") == nullptr);
    CHECK(boxOf("effects.soft_map_light").empty());
    CHECK(parseConfig("[effects]\nsoft_map_light = 0\n").effects == parseConfig("").effects);
}

TEST(effect_snow_sparkle_and_breath_are_gone) {
    // 2.7.45 (the user, after three rounds in Lutie: «не вижу пара, снег редко поблискивает. может уберем эти
    // функции»): «Іскристий сніг» and «Пара з рота на морозі» gone; their old lines are read and left
    for (const char* key : {"effects.snow_sparkle", "effects.breath"}) {
        CHECK(findSetting(key) == nullptr);
        CHECK(effect_groups::memberOf(key) == nullptr);
        CHECK(boxOf(key).empty());
    }
    CHECK(parseConfig("[effects]\nsnow_sparkle = 1\nbreath = 1\n").effects == parseConfig("").effects);
}

TEST(effect_settings_compare_every_field) {
    // 2.4: the comparison left out every field since 1.9 - a change of one of them alone never reached the 64-bit
    // renderer (Remote::setEffects sends only what differs): the seasons off in the console did nothing under DLSS
    int fields = 0;
    for (const IniSetting& s : iniSettings()) {
        if (std::string(s.section) != "effects" || (!s.flag && !s.number)) continue;
        EffectSettings a, b;
        if (s.flag) b.*s.flag = !(a.*s.flag);
        if (s.number) b.*s.number = a.*s.number == s.min ? s.max : s.min;
        ++fields;
        if (a == b) std::printf("  not compared: effects.%s\n", s.key);
        CHECK(a != b);
    }
    CHECK(fields >= 100);
}

TEST(effect_new_trees_are_gone) {
    // 2.4.1: the new trees (2.0) and their anime style are gone - the player keeps the game's own trees (their
    // volume, light, tints and seasons stay); the old lines in the settings are read and left alone
    for (const char* k : {"effects.new_trees", "effects.anime_trees"}) {
        CHECK(findSetting(k) == nullptr);
        CHECK(effect_groups::memberOf(k) == nullptr);
        CHECK(boxOf(k).empty());
    }
    CHECK(parseConfig("[effects]\nnew_trees = 1\nanime_trees = 1\n").effects == parseConfig("").effects);
}

TEST(effect_hidden_lights_orbs_are_a_part_of_their_own_off_by_default) {
    // 3.0.7-beta.1 (the user: «чтобы подсвечивали но не рисовались сами шары»): the hidden lights' orbs in the air - a
    // box of their own under «Приховані вогники карт», off unless turned on: the light they throw stays
    CHECK(boxOf("effects.map_glow_orbs") == "effects.map_glows");
    const IniSetting* s = findSetting("effects.map_glow_orbs");
    CHECK(s != nullptr);
    if (!s) return;
    CHECK(s->control == Control::Check);
    const Config defaults = parseConfig("");
    CHECK(tokenOf(*s, defaults) == "0");
    CHECK(!defaults.effects.mapGlowOrbs && defaults.effects.mapGlows);
    CHECK(parseConfig("[effects]\nmap_glow_orbs = 1\n").effects.mapGlowOrbs);
    CHECK(effect_groups::memberOf("effects.map_glow_orbs") == nullptr);  // the effect's, not a group's
}

TEST(effect_fireflies_in_the_air_are_a_part_of_their_own_off_by_default) {
    // 3.0.7-beta.3 (the user: «сделать как лампы, чтобы от них исходил свет и освещал карту дополнительно ... а их
    // убрать»): the maps' fireflies light the map from their places as lamps (on with «Світлячки карт»); the fireflies
    // themselves in the air - a box of their own under it, off unless turned on
    CHECK(boxOf("effects.firefly_dots") == "effects.fireflies");
    const IniSetting* s = findSetting("effects.firefly_dots");
    CHECK(s != nullptr);
    if (!s) return;
    CHECK(s->control == Control::Check);
    const Config defaults = parseConfig("");
    CHECK(tokenOf(*s, defaults) == "0");
    CHECK(!defaults.effects.fireflyDots && defaults.effects.fireflies);
    CHECK(parseConfig("[effects]\nfirefly_dots = 1\n").effects.fireflyDots);
    CHECK(!effectsOff().fireflyDots);
    CHECK(effect_groups::memberOf("effects.firefly_dots") == nullptr);  // the effect's, not a group's
}

TEST(effect_glowing_air_at_lamps_is_a_part_of_its_own_off_by_default) {
    // 3.0.7-beta.5 (R-PB9EME «посмотри на скрине остались шарики», c_tower2): the air glowing about a lamp of the map's
    // - a ball of light in the air where no lamp is seen (the .rsw's lights bake the map's light); the same about the
    // hidden lights and the fireflies - a box of its own under «Сяюче повітря біля вогню», off; the fire's stays
    CHECK(boxOf("effects.shafts_lamps") == "effects.shafts");
    const IniSetting* s = findSetting("effects.shafts_lamps");
    CHECK(s != nullptr);
    if (!s) return;
    CHECK(s->control == Control::Check);
    const Config defaults = parseConfig("");
    CHECK(tokenOf(*s, defaults) == "0");
    CHECK(!defaults.effects.shaftsLamps);
    CHECK(parseConfig("[effects]\nshafts = 1\nshafts_lamps = 1\n").effects.shaftsLamps);
    CHECK(!effectsOff().shaftsLamps);
    CHECK(effect_groups::memberOf("effects.shafts_lamps") == nullptr);  // the effect's, not a group's
}

// 3.0.22-beta.23 (the owner 19.11 «возьми»: a sandstorm now and then; new looks ship off): the storm a part of the
// weather's box, its own box under it - off as it comes, off with the effects' set «off»
TEST(effect_parts_the_sandstorm_off_as_it_comes) {
    CHECK(boxOf("effects.sandstorm") == "effects.weather");
    const IniSetting* s = findSetting("effects.sandstorm");
    CHECK(s != nullptr && s->control == Control::Check);
    if (!s) return;
    const Config defaults = parseConfig("");
    CHECK(tokenOf(*s, defaults) == "0");
    Config on = parseConfig("[effects]\nsandstorm = 1\n");
    CHECK(tokenOf(*s, on) == "1" && on.effects.sandstorm);
    on.effects = effectsOff();
    CHECK(tokenOf(*s, on) == "0");
}

TEST(effect_winter_trifles_have_their_boxes_on) {
    // 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи (по умолчанию выключены): сосульки по карнизам ... пар изо рта на
    // морозе»): their own boxes under «Пори року», off under Pause; 3.0.25-beta.15 (the owner 10.12 «да»): on by
    // default - and the light snow between the snowfalls and the winter light (the winter page's 5, 6 «сразу»)
    const Config defaults = parseConfig("");
    for (const char* key : {"effects.season_icicles", "effects.season_breath", "effects.season_flurries",
                            "effects.season_light"}) {
        CHECK(boxOf(key) == "effects.seasons");
        const IniSetting* s = findSetting(key);
        CHECK(s != nullptr);
        if (!s) continue;
        CHECK(s->control == Control::Check);
        CHECK(tokenOf(*s, defaults) == "1");
        CHECK(effect_groups::memberOf(key) == nullptr);
        Config on = parseConfig(std::string("[effects]\n") + (key + 8) + " = 1\n");
        CHECK(tokenOf(*s, on) == "1");
        on.effects = effectsOff();
        CHECK(tokenOf(*s, on) == "0");
    }
    // 2.7.45's «breath» stays gone: its old line read and left
    CHECK(parseConfig("[effects]\nbreath = 1\n").effects == parseConfig("").effects);
}

TEST(effect_holiday_snowmen_and_music_have_their_boxes_on) {
    // 3.0.25-beta.21 (RO Classic+ 9 - the owner 10.12 «нужно сделать так чтобы эту функцию можно было включать и
    // выключать»): Lutie's snowmen and gifts round Prontera's fountain, Lutie's tune in Prontera - each its own box
    // under «Пори року», off under Pause. 3.0.25-beta.26 (the owner 10.12 on the test page's 1, «включать ли их по
    // умолчанию в праздничные дни 15.12–15.01»: «включай»): on by default, as the garlands, the tree and the
    // fireworks - shown with the seasons on the holiday's days ([effects] holiday = auto), each still its own box
    const Config defaults = parseConfig("");
    for (const char* key : {"effects.holiday_snowmen", "effects.holiday_music"}) {
        CHECK(boxOf(key) == "effects.seasons");
        const IniSetting* s = findSetting(key);
        CHECK(s != nullptr);
        if (!s) continue;
        CHECK(s->control == Control::Check);
        CHECK(tokenOf(*s, defaults) == "1");
        CHECK(effect_groups::memberOf(key) == nullptr);
        const Config off = parseConfig(std::string("[effects]\n") + (key + 8) + " = 0\n");
        CHECK(tokenOf(*s, off) == "0");
        Config on = parseConfig(std::string("[effects]\n") + (key + 8) + " = 1\n");
        CHECK(tokenOf(*s, on) == "1");
        on.effects = effectsOff();
        CHECK(tokenOf(*s, on) == "0");
    }
    const EffectSettings fx;
    CHECK(fx.holidaySnowmen && fx.holidayMusic);
    CHECK_EQ(fx.holiday, 0);  // on the holiday's days alone, by the calendar
}

TEST(effect_season_sakura_has_its_box_on) {
    // 3.0.25-beta.14 (the owner 9.12 «1 делай»: the game's own sakura over Prontera all year, by its data\etcinfo.txt):
    // shown in the land's spring alone - its own box under «Пори року», on as the seasons' others, off under Pause
    const Config defaults = parseConfig("");
    const char* key = "effects.season_sakura";
    CHECK(boxOf(key) == "effects.seasons");
    const IniSetting* s = findSetting(key);
    CHECK(s != nullptr);
    if (!s) return;
    CHECK(s->control == Control::Check);
    CHECK(tokenOf(*s, defaults) == "1");
    CHECK(defaults.effects.seasonSakura);
    CHECK(effect_groups::memberOf(key) == nullptr);
    Config off = parseConfig("[effects]\nseason_sakura = 0\n");
    CHECK(tokenOf(*s, off) == "0" && !off.effects.seasonSakura);
    Config on = parseConfig("");
    on.effects = effectsOff();
    CHECK(tokenOf(*s, on) == "0");
}
