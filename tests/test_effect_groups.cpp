#include <cstdio>
#include <string>

#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/settings/auto_setup.hpp"
#include "core/settings/effects_layout.hpp"
#include "core/settings/ini_edit.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::effect_groups;

TEST(effect_groups_hold_every_switch_of_the_page) {
    // 2.2: each box of the Effects page's list is in one group, each member is a box of it - 3.0.18-beta.183: or one
    // of the classes' looks, [effects] skill_looks their row
    const settings::EffectLayout* layout = settings::effectLayout();
    for (int i = 0; i < settings::effectLayoutCount(); ++i) CHECK(memberOf(layout[i].box) != nullptr);
    for (int m = 0; m < memberCount(); ++m) {
        const std::string key = std::string("effects.") + members()[m].key;
        bool found = settings::hiddenEffect(key.c_str());
        for (int i = 0; i < settings::effectLayoutCount(); ++i) found = found || std::string(layout[i].box) == key;
        CHECK(found);
        CHECK(members()[m].group >= 0 && members()[m].group < kEffectGroups);
    }
    CHECK(memberOf("effects.torch_flame") == nullptr);  // a setting of the torches, not a switch of its own
}

TEST(effect_groups_sets_grow_from_weak_to_strong) {
    EffectSettings e;
    e.preset = EffectPreset::Weak;
    const EffectSettings weak = effective(e, 3);
    e.preset = EffectPreset::Medium;
    const EffectSettings medium = effective(e, 3);
    e.preset = EffectPreset::Strong;
    const EffectSettings strong = effective(e, 3);
    e.preset = EffectPreset::Off;
    const EffectSettings off = effective(e, 3);
    for (int m = 0; m < memberCount(); ++m) {
        const Member& x = members()[m];
        CHECK(!(off.*x.on));
        CHECK(!(weak.*x.on) || (medium.*x.on));
        CHECK(!(medium.*x.on) || (strong.*x.on));
        CHECK((strong.*x.on) == (x.level > 0));  // the style's (kStyle) as written: off here
    }
    CHECK(weak.torch && !weak.grass && medium.grass && !medium.materials && strong.materials);
    CHECK(weak.tier == 1 && strong.tier == 2);
}

TEST(effect_groups_auto_follows_the_card) {
    CHECK_EQ(cardLevel(false, 16000), 1);  // Direct3D 11
    CHECK_EQ(cardLevel(true, 2048), 1);
    CHECK_EQ(cardLevel(true, 6144), 2);
    CHECK_EQ(cardLevel(true, 16311), 3);
    EffectSettings e;
    e.preset = EffectPreset::Auto;
    CHECK(!effective(e, 1).grass && effective(e, 2).grass && effective(e, 3).materials);
}

TEST(effect_groups_custom_keeps_the_switches_a_group_turns_its_off) {
    EffectSettings e;  // custom by default: as written
    e.grass = true;
    e.water = false;
    CHECK(effective(e, 1).grass && !effective(e, 3).water);
    e.groups[Plants] = false;
    CHECK(!effective(e, 3).grass && effective(e, 3).torch);
    e.preset = EffectPreset::Strong;
    CHECK(!effective(e, 3).grass && effective(e, 3).water);
}

TEST(effect_groups_strength_scales_its_effects) {
    EffectSettings e;
    e.groupStrength[Fire] = 50;
    e.groupStrength[Lights] = 50;
    e.groupStrength[Characters] = 200;
    const EffectSettings x = effective(e, 3);
    CHECK_EQ(x.torchLight, 50);
    CHECK_EQ(x.lampsLight, 30);
    CHECK_EQ(x.actorShadowsStrength, 100);  // 55 x 2, kept to its most
    CHECK_EQ(x.weatherAmount, e.weatherAmount);  // another group's as it was
    CHECK(!hasStrength(Creatures) && !hasStrength(Time) && !hasStrength(Caves) && !hasStrength(GameFixes));
    CHECK(hasStrength(Waters) && hasStrength(Characters) && hasStrength(SkillEffects) && hasStrength(Sky));
}

TEST(effect_groups_ini_words) {
    const Config c = parseConfig("[effects]\npreset = medium\ngroup_waters = 0\ngroup_lights_strength = 70\n");
    CHECK(c.effects.preset == EffectPreset::Medium);
    CHECK(!c.effects.groups[Waters] && c.effects.groups[Lights]);
    CHECK_EQ(c.effects.groupStrength[Lights], 70);
    CHECK(!hasLegacy(c.effects));
    CHECK(parseConfig("").effects.preset == EffectPreset::Custom);  // an old ini keeps its switches
    EffectPreset p = EffectPreset::Custom;
    CHECK(presetFrom("strong", p) && p == EffectPreset::Strong && !presetFrom("ultra", p));
    CHECK(std::string(presetToken(EffectPreset::Auto)) == "auto");
}

TEST(effect_groups_auto_setup_picks_the_set) {
    settings::Machine m;
    m.windows10 = m.d3d12 = true;
    m.vendor = 0x10de;
    m.vramMb = 16311;
    auto word = [](const settings::AutoSetup& a) {
        for (const settings::IniEdit& e : a.edits)
            if (e.section == "effects" && e.key == "preset") return e.value;
        return std::string();
    };
    // 3.0.11-beta.58 (the autopilot): the automatic set on every card with a driver - its memory's level to start
    // with, then judged by how it draws (core/card_speed)
    CHECK(word(settings::autoSetup(m)) == "auto");
    m.vramMb = 6144;
    CHECK(word(settings::autoSetup(m)) == "auto");
    m.vramMb = 2048;
    CHECK(word(settings::autoSetup(m)) == "auto");
    m.vendor = 0x1414;  // no driver
    CHECK(word(settings::autoSetup(m)) == "off");
}

TEST(effect_groups_shown_takes_the_sets_switches_and_mode) {
    EffectSettings e;  // custom: as written
    e.grass = true;
    e.tier = 0;
    e.groups[Plants] = false;
    e.groupStrength[Lights] = 50;
    CHECK(shown(e, 1).grass && shown(e, 1).tier == 0);  // a group off is shown over the switch, not in it
    e.preset = EffectPreset::Weak;
    const EffectSettings s = shown(e, 3);
    CHECK(!s.grass && s.torch && s.tier == 1);
    CHECK(!s.groups[Plants] && s.groups[Lights]);  // the groups as written
    CHECK_EQ(s.groupStrength[Lights], 50);
    CHECK_EQ(s.torchLight, e.torchLight);  // the strengths as written, not scaled by the group's
    e.preset = EffectPreset::Auto;
    CHECK(shown(e, 3).materials && shown(e, 3).tier == 2 && !shown(e, 2).materials);
}

TEST(effect_groups_materialize_writes_the_set_then_custom) {
    EffectSettings e;
    CHECK(materialize(e, 3).empty());  // custom already: nothing to write
    e.preset = EffectPreset::Medium;
    e.groups[Plants] = false;  // the group stays the group's: the switches are the set's
    const auto lines = materialize(e, 3, "grass");
    // every switch but the one left out and the style's (3.0.29-beta.17: kStyle), then tier, preset
    CHECK_EQ(lines.size(), size_t(memberCount()) - 2 + 2);
    CHECK(lines.back().first == "preset" && lines.back().second == "custom");
    bool grass = false, torch = false, materials = false, tier = false;
    for (const auto& [key, value] : lines) {
        grass = grass || key == "grass";
        torch = torch || (key == "torch" && value == "1");
        materials = materials || (key == "materials" && value == "0");
        tier = tier || (key == "tier" && value == "classic");
    }
    CHECK(!grass && torch && materials && tier);
    e.preset = EffectPreset::Strong;
    bool remaster = false;
    for (const auto& [key, value] : materialize(e, 1)) remaster = remaster || (key == "tier" && value == "remaster");
    CHECK(remaster);
    // custom chosen (the console): the caller writes the preset itself, once
    bool preset = false;
    for (const auto& [key, value] : materialize(e, 1, "preset")) preset = preset || key == "preset";
    CHECK(!preset);
}

TEST(effect_groups_a_materialized_set_draws_the_same) {
    // what the set drew is drawn the same once it is written out as the player's own (custom)
    for (const char* word : {"auto", "off", "weak", "medium", "strong"})
        for (int card = 1; card <= 3; ++card) {
            const std::string text = std::string("[effects]\npreset = ") + word + "\ngroup_waters = 0\n";
            const EffectSettings before = parseConfig(text).effects;
            std::vector<settings::IniEdit> edits;
            for (const auto& [key, value] : materialize(before, card)) edits.push_back({"effects", key, value});
            const EffectSettings after = parseConfig(settings::applyIniEdits(text, edits)).effects;
            CHECK(after.preset == EffectPreset::Custom);
            const EffectSettings a = effective(before, card), b = effective(after, card);
            for (int m = 0; m < memberCount(); ++m) CHECK(a.*members()[m].on == b.*members()[m].on);
            CHECK_EQ(a.tier, b.tier);
        }
}

TEST(effect_groups_fourteen_by_what_the_eye_is_on) {
    // 2.6.22 (the user: «непонятно что где искать»): a group is what the eye is on - characters, fire, water...; the
    // night's, the season's and the weather's under the choices at the top of the page
    const struct {
        const char* key;
        int group;
    } kWhere[] = {
        {"day_cycle", Time}, {"night_windows", Time}, {"morning_fog", Time}, {"no_server_night", Time},
        {"moon_light", Time},
        {"seasons", Time},
        {"weather", Weather}, {"storms", Weather}, {"wet_ground", Weather}, {"rain_wet", Weather},
        {"sand_drift", Weather},
        {"actor_shadows", Characters}, {"sprite_light", Characters}, {"round_light", Characters},
        {"rim_light", Characters}, {"footprints", Characters},
        {"hit_flash", Characters}, {"death_flash", Characters},
        {"body_tints", Characters}, {"body_stamp", Characters}, {"sharp_sprites", Characters},
        {"aura", Characters}, {"aura_portals", Characters},
        {"silhouette", Characters},
        {"skills_soft", SkillEffects}, {"crowd_effects", SkillEffects}, {"mage_effects", SkillEffects},
        {"crisp_storm_gust", SkillEffects},  // 3.0.18-beta.181
        {"sword_effects", SkillEffects}, {"acolyte_effects", SkillEffects}, {"archer_effects", SkillEffects},
        {"thief_effects", SkillEffects}, {"merchant_effects", SkillEffects}, {"other_effects", SkillEffects},
        {"hit_effects", SkillEffects}, {"item_effects", SkillEffects}, {"status_effects", SkillEffects},
        {"travel_effects", SkillEffects}, {"monster_effects", SkillEffects},
        {"skill_sparks", SkillEffects},
        {"fire_light", SkillEffects},
        {"torch", Fire}, {"torch_shadows", Fire}, {"embers", Fire}, {"smoke", Fire}, {"lava", Fire}, {"heat", Fire},
        {"lamps", Lights}, {"map_glows", Lights}, {"fireflies", Lights}, {"portals", Lights}, {"glow", Lights},
        {"shafts", Lights}, {"rays", Lights},
        {"relief", Ground}, {"materials", Ground}, {"ground_seams", Ground}, {"smooth_hills", Ground}, {"ao", Ground},
        {"own_ground", Ground},  // 3.0.4-beta.10
        {"floor_reflections", Ground}, {"glint", Ground},
        {"trodden_paths", Ground},  // 3.0.25-beta.3 (Reddit 9.12)
        {"grass", Plants}, {"flowers", Plants}, {"dew", Plants}, {"foliage", Plants},
        {"tree_volume", Plants}, {"leaf_light", Plants}, {"tree_tints", Plants},
        {"leaf_fall", Plants},
        {"trodden_grass", Plants},  // 3.0.25-beta.3
        {"water", Waters}, {"ripples", Waters}, {"splashes", Waters},
        {"underwater", Waters}, {"swamp", Waters}, {"world_reflections", Waters},
        {"butterflies", Creatures}, {"night_fireflies", Creatures},
        {"wet_walls", Caves}, {"cave_drips", Caves}, {"lit_dust", Caves},
        {"motes", Sky}, {"shared_wind", Sky},
        {"anime", Screen},  // 3.0.29-beta.4
        {"grade", Screen}, {"region_looks", Screen}, {"bloom", Screen},
        {"hallucination_wave", Screen},
        {"smooth_light", GameFixes}, {"soft_particles", GameFixes}, {"map_fade", GameFixes},
        {"no_game_fog", GameFixes},
        {"fix_negative", GameFixes},  // 3.0.18-beta.229 (R-H2CQCJ)
        {"fix_glow_square", GameFixes},  // 3.0.24-beta.146 (R-QVKRKE)
        {"fix_assumptio_glow", GameFixes},  // 3.0.26-beta.24 (the owner 14.12: the Blessing Master's Assumptio)
        {"fix_shields", GameFixes},  // 3.0.29-beta.70 (R-2KR9SK)
    };
    CHECK_EQ(int(sizeof kWhere / sizeof kWhere[0]), memberCount());
    for (const auto& w : kWhere) {
        const Member* m = memberOf(w.key);
        if (!m || m->group != w.group) std::printf("  %s: group %d, not %d\n", w.key, m ? m->group : -1, w.group);
        CHECK(m && m->group == w.group);
    }
    CHECK_EQ(kEffectGroups, 14);
    // the file's words: none of the ten before (an old file's groups are read as they were)
    for (int g = 0; g < kEffectGroups; ++g)
        for (const char* old :
             {"fixes", "light", "shadows", "surfaces", "nature", "water", "air", "life", "skills", "picture"})
            CHECK(std::string(groupWord(g)) != old);
    CHECK(std::string(groupWord(Time)) == "time" && std::string(groupWord(GameFixes)) == "game_fixes");
}

TEST(effect_groups_an_old_files_groups_still_hold) {
    // 2.6.22: the ten groups before - an old file's group off keeps its effects off (as they were grouped then), its
    // strength their strengths; the new groups stay as they are
    const Config c = parseConfig("[effects]\npreset = custom\ngrass = 1\nflowers = 1\ntorch = 1\nlamps = 1\n"
                                 "group_nature = 0\ngroup_light_strength = 50\n");
    CHECK(hasLegacy(c.effects));
    for (int g = 0; g < kEffectGroups; ++g) CHECK(c.effects.groups[g] && c.effects.groupStrength[g] == 100);
    const EffectSettings x = effective(c.effects, 3);
    CHECK(!x.grass && !x.flowers && x.torch);  // nature's grass and flowers off
    CHECK_EQ(x.torchLight, 50);  // light at 50 %: the torches' and the lamps' light
    CHECK_EQ(x.lampsLight, 30);
    CHECK(!shown(c.effects, 3).grass);  // and so they are shown
    CHECK(!hasLegacy(parseConfig("[effects]\ngroup_nature = 1\ngroup_light_strength = 100\n").effects));
}

TEST(effect_groups_an_old_files_groups_settle_into_the_effects) {
    // the settings app and the console write them out once: the same picture, the old lines gone
    for (const char* word : {"custom", "auto", "medium", "strong", "off"})
        for (int card = 1; card <= 3; ++card) {
            const std::string text = std::string("[effects]\npreset = ") + word +
                                     "\ngrass = 1\ngroup_nature = 0\ngroup_light_strength = 50\ngroup_skills = 0\n";
            const EffectSettings before = parseConfig(text).effects;
            const std::string after = settings::applyIniEdits(text, settleLegacy(before, card));
            CHECK(after.find("group_nature") == std::string::npos);
            CHECK(after.find("group_light") == std::string::npos && after.find("group_skills") == std::string::npos);
            const EffectSettings e = parseConfig(after).effects;
            CHECK(!hasLegacy(e));
            const EffectSettings a = effective(before, card), b = effective(e, card);
            for (int m = 0; m < memberCount(); ++m) CHECK(a.*members()[m].on == b.*members()[m].on);
            CHECK_EQ(a.torchLight, b.torchLight);
            CHECK_EQ(a.lampsLight, b.lampsLight);
            CHECK_EQ(a.tier, b.tier);
        }
    CHECK(settleLegacy(parseConfig("[effects]\npreset = auto\n").effects, 3).empty());  // nothing old: nothing
}
