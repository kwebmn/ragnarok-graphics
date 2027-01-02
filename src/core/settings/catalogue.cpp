#include "core/settings/catalogue.hpp"

#include <cstring>
#include <deque>
#include <map>
#include <utility>

#include "core/effect_groups.hpp"
#include "core/effect_where.hpp"
#include "core/holiday.hpp"
#include "core/live_config.hpp"
#include "core/outdoors.hpp"
#include "core/settings/effects_layout.hpp"
#include "core/settings/schema.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::settings::catalogue {
namespace {

// A row as the lists below say it: B - basic, D - a detail (`of`: the row it is a part of), X - the technique,
// trial - with the version it came with, diag - a diagnostic; need - another row on; next - from the next map;
// start - read before the game starts
struct Said : Row {
    Said need(const char* key, const char* orKey = nullptr) && {
        needs.push_back(Need{NeedKind::Row, key, orKey});
        return std::move(*this);
    }
    Said next() && {
        nextMap = true;
        return std::move(*this);
    }
    Said start() && {
        atStart = true;
        return std::move(*this);
    }
};

Said said(const std::string& key, Level level, Status status, const char* since, const std::string& of) {
    Said s;
    s.key = key;
    s.level = level;
    s.status = status;
    s.since = since;
    s.under = of;
    return s;
}
Said B(const std::string& key) { return said(key, Level::Basic, Status::Permanent, "", ""); }
Said D(const std::string& key, const std::string& of = "") {
    return said(key, Level::Detail, Status::Permanent, "", of);
}
Said X(const std::string& key, const std::string& of = "") {
    return said(key, Level::Expert, Status::Permanent, "", of);
}
Said trial(const std::string& key, const char* since) { return said(key, Level::Detail, Status::Trial, since, ""); }
Said diag(const std::string& key) { return said(key, Level::Expert, Status::Diagnostic, "", ""); }

Group group(Area area, Text name, std::vector<Said> rows) {
    Group g{area, name, {}};
    for (Said& s : rows) g.rows.push_back(std::move(s));
    return g;
}

// «Ефекти»: the groups as the effects' own (core/effect_groups) - a group's switch and strength, the rows said for it
// by hand (the clock with the day and the night), then each effect: its box, its parts and its sliders under it
// (core/settings/effects_layout). The boxes below are details - a group shows seven basic rows at most.
const char* const kDetailBoxes[] = {"no_server_night", "morning_fog",  "aura_portals", "footprints",  "round_light",
                                    "hit_flash",       "death_flash",  "body_tints",   "body_stamp",  "map_glows",
                                    "glint",           "ground_seams", "tree_tints",   "dew",
                                    "trodden_paths",   "trodden_grass",  // 3.0.25-beta.3
                                    "fix_assumptio_glow",  // 3.0.26-beta.24: «Game fixes»' seven basic rows full
                                    "fix_shields"};        // 3.0.29-beta.70
struct EffectNeed {
    const char* key;
    const char* needs;
};
const EffectNeed kEffectNeeds[] = {
    {"effects.footprints", "effects.actor_shadows"}, {"effects.skill_sparks", "effects.fire_light"},
    {"effects.flowers", "effects.grass"},            {"effects.dew", "effects.grass"},
    {"effects.trodden_grass", "effects.grass"},  // 3.0.25-beta.3
    {"effects.season_snowfall", "effects.weather"},  {"effects.season_blizzard", "effects.weather"},  // 3.0.25-beta.5
    {"effects.season_ice", "effects.water"},         {"effects.season_sea", "effects.water"},
    {"effects.season_falls", "effects.waterfalls"},
    {"effects.season_blossom", "effects.tree_seasons"},  // 3.0.25-beta.7
    {"effects.season_windows", "effects.night_windows"},  // 3.0.25-beta.6
    {"effects.season_wind", "sound.ambience"},       {"effects.season_crunch", "sound.ambience"},
    {"effects.swamp", "effects.water"},              {"effects.world_reflections", "effects.water"},
    {"effects.ripples", "effects.water"},            {"effects.rain_wet", "effects.weather"},
    {"effects.wet_ground", "effects.weather"},       {"effects.night_windows", "effects.materials"},
    {"effects.lit_dust", "effects.motes"},           {"effects.lit_dust", "effects.indoor_dust"},
    // 3.0.21-beta.12: the 3D view's icons stand on the character block
    {"interface.view3d_buttons", "interface.character"},
    {"interface.level_marks", "interface.character"},  // 3.0.27-beta.86: beside the block's small views
    {"interface.circle_look", "interface.character"},  // 3.0.29-beta.90: the block folded
    {"interface.circle_inside", "interface.character"},
    {"interface.circle_hat", "interface.character"},
    {"interface.circle_numbers", "interface.character"},
    {"interface.party_buffs", "interface.party"},  // 3.0.25-beta.24: the buffs stand on the party panel
    {"interface.party_frames", "interface.party"},  // 3.0.27-beta.13: the frames put out of the party panel
    {"interface.colour_role", "interface.own_colours"},  // 3.0.27-beta.14 (idea 13): the own colours' palette
    {"interface.layout_grid_step", "interface.layout_grid"},  // 3.0.27-beta.14 (idea 11): the grid's step
    {"effects.season_road_ripples", "effects.season_snow_ripples"},  // 3.0.25-beta.44: a part of the ripples
    {"effects.season_halo", "effects.season_snow"},  // 3.0.26-beta.19: gold where the snow lies
    // 3.0.25-beta.46: the sleigh's parts; its bells one of the world's sounds
    {"effects.holiday_sleigh_trail", "effects.holiday_sleigh"},
    {"effects.holiday_sleigh_bells", "effects.holiday_sleigh"},  {"effects.holiday_sleigh_bells", "sound.ambience"}};

// A key as a pointer that stays (a Need holds one): the strings made while the groups are built are kept here
const char* keep(const std::string& key) {
    static std::deque<std::string> kept;
    for (const std::string& k : kept)
        if (k == key) return k.c_str();
    kept.push_back(key);
    return kept.back().c_str();
}

bool detailBox(const char* key) {
    for (const char* k : kDetailBoxes)
        if (std::strcmp(k, key) == 0) return true;
    return false;
}

void effectGroups(std::vector<Group>& out) {
    out.push_back(group(Area::Picture, Text::FxPreset, {B("effects.preset"), B("effects.tier")}));
    const EffectLayout* fx = effectLayout();
    for (int g = 0; g < kEffectGroups; ++g) {
        const std::string word = effect_groups::groupWord(g);
        const std::string switchKey = "effects.group_" + word;
        const IniSetting* named = findSetting(switchKey);
        if (!named) continue;
        Group grp{Area::Picture, named->label, {}};
        grp.rows.push_back(B(switchKey));
        // 3.0.21-beta.4: a group off draws none of its effects (effect_groups::effective) - its strength and its
        // effects need it on; an effect's parts and sliders need the effect on
        if (effect_groups::hasStrength(g))
            grp.rows.push_back(D(switchKey + "_strength", switchKey).need(keep(switchKey)));
        if (word == "time") {
            grp.rows.push_back(B("effects.clock"));
            grp.rows.push_back(D("effects.night_strength", "effects.clock"));
            grp.rows.push_back(D("effects.timelapse_speed", "effects.clock"));  // 3.0.22-beta.24: Ctrl+Shift+T
            grp.rows.push_back(B("effects.season"));
        }
        if (word == "weather") grp.rows.push_back(B("effects.weather_kind"));
        if (word == "skill_effects") grp.rows.push_back(B("effects.skill_looks"));
        for (int i = 0; i < effect_groups::memberCount(); ++i) {
            const effect_groups::Member& m = effect_groups::members()[i];
            if (m.group != g) continue;
            const std::string box = std::string("effects.") + m.key;
            if (!findSetting(box)) continue;
            // a hidden one (behind «Вигляд умінь») is the file's alone: the technique
            const bool hidden = hiddenEffect(box.c_str());
            grp.rows.push_back((hidden ? X(box) : detailBox(m.key) ? D(box) : B(box)).need(keep(switchKey)));
            for (int e = 0; e < effectLayoutCount(); ++e) {
                if (box != fx[e].box) continue;
                for (int k = 0; k < kLayoutChecks && fx[e].checks[k]; ++k) {
                    if (!findSetting(fx[e].checks[k])) continue;
                    grp.rows.push_back(D(fx[e].checks[k], box).need(keep(switchKey)).need(keep(box)));
                    // 3.0.29-beta.65: the snow's colour right under the snow
                    if (std::strcmp(fx[e].checks[k], "effects.season_snow") == 0 &&
                        findSetting("effects.season_snow_tone"))
                        grp.rows.push_back(D("effects.season_snow_tone", box)
                                               .need(keep(switchKey))
                                               .need(keep(box))
                                               .need("effects.season_snow"));
                }
                for (int k = 0; k < settings::kLayoutSliders && fx[e].sliders[k]; ++k) {
                    if (!findSetting(fx[e].sliders[k])) continue;
                    Said s = D(fx[e].sliders[k], box).need(keep(switchKey)).need(keep(box));
                    if (fx[e].needs[k]) s.needs.push_back(Need{NeedKind::Row, fx[e].needs[k]});
                    grp.rows.push_back(std::move(s));
                }
            }
            // 3.0.25-beta.6: the holiday's days by the seasons' own parts (the garlands, the tree, the fireworks)
            if (box == "effects.seasons" && findSetting("effects.holiday"))
                grp.rows.push_back(D("effects.holiday", box).need(keep(switchKey)).need(keep(box)));
            // 3.0.25-beta.35: the roads' snow (core/snowdrifts) by the drifts' boxes
            if (box == "effects.seasons" && findSetting("effects.season_road_snow"))
                grp.rows.push_back(D("effects.season_road_snow", box).need(keep(switchKey)).need(keep(box)));
        }
        out.push_back(std::move(grp));
    }
}

// «Нейромережа»'s models by group: every [ai] model_* row, in the schema's order
std::vector<Said> aiModels() {
    std::vector<Said> rows{X("ai.model"), X("ai.sprite_model"), X("ai.small_pictures"),
                           X("ai.small_side", "ai.small_pictures"), X("ai.small_model", "ai.small_pictures")};
    for (const IniSetting& s : iniSettings())
        if (std::strcmp(s.section, "ai") == 0 && std::strncmp(s.key, "model_", 6) == 0)
            rows.push_back(X(sectionKey(s)));
    return rows;
}

// the crowns' trials need «Моделі нашим рендером» and «Листя на відеокарті»
const char* const kCrowns = "view3d.own_models";

std::vector<Group> build() {
    std::vector<Group> out;
    effectGroups(out);
    // --- «3D-режим»
    out.push_back(group(Area::View3d, Text::CatView3dCamera,
                        {B("view3d.fov_first"), B("view3d.fov_behind"), B("view3d.mouse"), B("view3d.distance"),
                         B("view3d.crosshair"), D("view3d.fan"), D("view3d.shoulder"), D("view3d.face"),
                         D("view3d.aim_pull"),
                         D("view3d.threat"), D("view3d.camera_walls"), D("view3d.near_fade"), B("view3d.free_speed"),
                         B("view3d.free_smooth"), D("view3d.mouse_smooth")}));  // 3.0.22-beta.24: the cinema camera
    out.push_back(group(Area::View3d, Text::CatView3dRooms,
                        {B("view3d.room_walls"),  // 3.0.29-beta.63: core/shells - on both renderers
                         D("view3d.one_room", "view3d.room_walls").need("view3d.room_walls", "view3d.ceiling"),
                         B("view3d.ceiling"),
                         B("view3d.vault"), D("view3d.vault_rock", "view3d.vault").need("view3d.vault"),
                         D("view3d.cave_rift", "view3d.vault").need("view3d.vault"),  // 3.0.24-beta.11
                         D("view3d.cave_crystals", "view3d.vault").need("view3d.vault"),
                         D("view3d.cave_grotto", "view3d.vault").need("view3d.vault"),
                         D("view3d.close_gaps").need("view3d.own_models").next()}));
    out.push_back(group(Area::View3d, Text::CatView3dSky,
                        {B("view3d.panorama"),
                         D("view3d.far_landmarks", "view3d.panorama").need("view3d.panorama"),  // 3.0.24-beta.58
                         // 3.0.24-beta.62; 3.0.24-beta.68 (the full check 29.11: a weak card's «auto» leaves the
                         // ground card off - the ring not drawn there; said plainly): it needs the ground card
                         B("view3d.near_maps").need("effects.own_ground_card"),
                         // 3.0.27-beta.16 (RO Classic+ idea 21): the ring in the game's own view as well
                         D("view3d.near_maps_normal").need("view3d.near_maps"),
                         // 3.0.27-beta.95 (F175): left out of the super-light mode unless asked for
                         D("view3d.near_maps_light").need("view3d.near_maps").need("quality.super_light"),
                         D("view3d.edge_land").need("effects.own_ground_card"),  // 3.0.27-beta.96 (F223)
                         D("view3d.next_map_ahead").need("view3d.near_maps"),  // 3.0.27-beta.69
                         D("view3d.airships"),  // 3.0.24-beta.74 (a detail: the group's seven basic rows full)
                         D("view3d.sea_ships"), D("view3d.lake_boats"),  // 3.0.24-beta.131
                         D("view3d.world_bend"), D("view3d.haze"),  // 3.0.24-beta.78
                         D("view3d.ease_seams").need("view3d.near_maps"),  // 3.0.24-beta.79
                         // 3.0.27-beta.8 (the owner 16.12 «а»): the old rule (edges touching) a switch; a setting
                         // since 3.0.27 (his answer 27.12)
                         D("view3d.seams_by_portals").need("view3d.near_maps"),
                         D("view3d.real_towns").need("view3d.near_maps"),  // 3.0.24-beta.159
                         D("view3d.far_maps").need("view3d.near_maps"),    // 3.0.24-beta.80
                         D("view3d.far_textures").need("view3d.far_maps"),  // 3.0.24-beta.155
                         D("view3d.world_sea").need("view3d.near_maps"),
                         D("view3d.one_sea"),  // 3.0.24-beta.129
                         B("view3d.ranges"), B("view3d.weather"), B("view3d.stars"), B("view3d.moon"),
                         B("view3d.dawn")}));
    // 3.0.26-beta.31 (the owner 15.12: «ок» on the trials' verdicts): the shadows and the crowns - trials till then
    out.push_back(group(Area::View3d, Text::FxGroupPlants,
                        {B("view3d.grass"), D("view3d.shadows").need("effects.own_ground"),
                         D("view3d.dense_crowns").need(kCrowns).need("effects.leaves_card"),
                         D("view3d.crown_volume").need(kCrowns).need("effects.leaves_card")}));
    // --- «Інтерфейс»
    // 3.0.24-beta.19 (the design 2026-11-27-item-windows-redesign): the theme first, the groups
    // and the accent in the full mode
    out.push_back(group(Area::Interface, Text::InterfaceSecTheme,
                        {B("interface.theme"), D("interface.accent"),
                         // 3.0.27-beta.14 (RO Classic+ idea 13): the own colours, their palette, the theme's file
                         D("interface.own_colours"), D("interface.colour_role", "interface.own_colours"),
                         D("interface.theme_file", "interface.own_colours"), D("interface.theme_hud"),
                         D("interface.theme_chat"), D("interface.theme_items"), D("interface.theme_trade"),
                         D("interface.theme_windows"), D("interface.theme_settings")}));
    out.push_back(group(Area::Interface, Text::InterfaceSecMain,
                        {B("interface.minimap"), B("interface.size"), B("interface.text_size"),
                         D("interface.item_windows"), D("interface.panel_opacity"),
                         D("interface.window_opacity"), D("interface.animations"), D("interface.uaui_motion"),
                         D("interface.uaui_effects"), D("interface.cursor"),
                         D("interface.cursor_now"),  // 3.0.28-beta.23
                        
                         D("interface.layout_per_char"),
                         // 3.0.27-beta.14 (RO Classic+ idea 11): the layouts - grid, frames, file, the controller's
                         D("interface.layout_grid"), D("interface.layout_grid_step", "interface.layout_grid"),
                         D("interface.layout_placeholders"), D("interface.layout_file"), D("interface.pad_layout"),
                         D("interface.pad_bigger"), D("interface.pack_icons"), D("interface.low_hp_edge"),
                         D("interface.item_words"),  // 3.0.28-beta.31
                         D("interface.element_colours"), D("interface.refine_chance"),  // 3.0.25-beta.23
                         D("interface.gear_bonuses"),  // 3.0.27-beta.13 (idea 18)
                         B("interface.reference"),
                         B("interface.quests"),     // 3.0.27-beta.92
                         B("interface.next_step"),  // 3.0.27-beta.89: in the plain list - a newcomer's
                         D("interface.settings_full"),
                         B("interface.seamless_maps")}));  // 3.0.25-beta.21
    out.push_back(group(Area::Interface, Text::InterfaceSecPanels,
                        {B("interface.character"), D("interface.view3d_buttons", "interface.character"),
                         D("interface.level_marks", "interface.character"),  // 3.0.27-beta.86
                         D("interface.circle_look", "interface.character"),  // 3.0.29-beta.90
                         D("interface.circle_inside", "interface.character").need("interface.circle_look"),
                         D("interface.circle_hat", "interface.character").need("interface.circle_look"),
                         D("interface.circle_numbers", "interface.character").need("interface.circle_look"),
                         B("interface.target"), B("interface.party"),
                         D("interface.party_buffs", "interface.party"),  // 3.0.25-beta.24
                         D("interface.party_frames", "interface.party"),  // 3.0.27-beta.13 (idea 16)
                         B("interface.buffs"),
                         D("interface.buffs_overflow", "interface.buffs"), D("buffs.timers", "interface.buffs"),
                         D("buffs.eaten", "interface.buffs"),  // 3.0.29-beta.1
                         B("interface.tracker"),
                         B("interface.cast"), B("interface.exp_bars").need("interface.character"),
                         D("interface.exp_bars_look", "interface.exp_bars").need("interface.exp_bars"),  // .29-beta.78
                         D("interface.exp_bars_size", "interface.exp_bars").need("interface.exp_bars"),
                         D("interface.item_toast"), D("interface.hunt_panel"),
                         D("interface.mvp_timers"), D("interface.collection"), D("interface.broken_gear"),
                         D("interface.pet_hunger")}));
    out.push_back(group(Area::Interface, Text::InterfaceHotbar,
                        {B("interface.hotbar"), D("interface.hotbar_per_character"), D("interface.hotbar_ammo"),
                         D("interface.ammo_sound", "interface.hotbar_ammo"), D("interface.hotbar_supplies"),
                         D("interface.hotbar_next"), D("interface.hotbar_next_shape", "interface.hotbar_next"),
                         D("interface.hotbar_third"), D("interface.hotbar_third_shape", "interface.hotbar_third"),
                         D("interface.hotbar_own"), D("interface.hotbar_own_shape", "interface.hotbar_own"),
                         D("interface.hotbar_sets"),  // 3.0.27-beta.15 (idea 12)
                         D("interface.skill_needs"), D("interface.combo_window"), D("interface.delay_ring"),
                         D("interface.ground_counts")}));
    out.push_back(group(Area::Interface, Text::InterfaceChat,
                        {B("interface.chat"), B("interface.chat_look"), B("interface.chat_fade"),
                         D("interface.chat_person_tabs"), D("interface.chat_events_one_row"),
                         D("interface.chat_mention"), D("interface.chat_times"),
                         D("interface.chat_own_line"), D("interface.long_chat"), D("interface.chat_log"),
                         D("interface.skill_jokes"),
                         D("interface.swear_filter"),
                         D("interface.chat_party"), D("interface.chat_guild"), D("interface.chat_own"),
                         D("interface.chat_others")}));
    out.push_back(group(Area::Interface, Text::InterfaceSecMinimap,
                        {B("interface.minimap_style"), B("interface.minimap_npcs"), B("interface.minimap_warps"),
                         B("interface.minimap_kafra"), B("interface.minimap_party"), B("interface.minimap_mobs"),
                         B("interface.minimap_way"), D("interface.minimap_hd"), D("interface.minimap_classic"),
                         D("interface.minimap_view"), D("interface.net_badge"),
                         D("interface.corner_clock")}));  // 3.0.27-beta.11 (idea 14)
    out.push_back(group(Area::Interface, Text::InterfaceSecFight,
                        {B("interface.mob_hp"), D("interface.mob_hp_percent", "interface.mob_hp"),
                         D("interface.far_bars", "interface.mob_hp"), B("interface.boss_bars"),
                         D("interface.monster_casts"),  // 3.0.27-beta.9 (#293)
                         B("interface.who_hits"), B("interface.target_ring"), B("interface.mob_card"),
                         B("interface.death_recap"), B("interface.screen_shake"), D("interface.kill_counts"),
                         D("interface.taming_chance"),  // 3.0.25-beta.23
                         D("interface.target_of_target"), D("interface.boss_frame"),  // 3.0.27-beta.12 (idea 17)
                         D("interface.smart_cast"),     // 3.0.25-beta.24
                         D("interface.target_skip_taken"), D("interface.target_skip_plants"),  // 3.0.27-beta.10
                         D("interface.target_bosses_first"), D("interface.heal_lowest"),       // (#291)
                         D("interface.target_skip_passive"), D("interface.target_after_kill"),  // .27-beta.11
                         D("interface.party_marks"),                                           // (#292)
                         D("interface.quick_teleport"),
                         D("interface.esc_cutin"), D("interface.follow"), D("interface.skill_cells"),
                         D("interface.mouse_cell"), D("interface.wall_cell"), D("interface.ground_timers"),
                         D("interface.server_position"),  // 3.0.27-beta.11 (idea 20)
                         D("interface.potion_warn"),
                         D("interface.party_alarm")}));
    // 3.0.27-beta.11 (RO Classic+ idea 9): every actor's name on the screen, each kind its own
    out.push_back(group(Area::Interface, Text::InterfaceSecNames,
                        {B("interface.names_monsters"), B("interface.names_npcs"), B("interface.names_players"),
                         B("interface.names_pets"),
                         B("interface.map_title")}));  // 3.0.29-beta.62: and the place's
    // 3.0.29-beta.62: the HP bars' look; 3.0.27-beta.12 (RO Classic+ idea 8): over the heads - yours, the party's -
    // and their parts
    out.push_back(group(Area::Interface, Text::InterfaceSecHeadBars,
                        {B("interface.hp_bars"), B("interface.head_bar_self"), B("interface.head_bars_party"),
                         B("interface.head_bar_numbers"), B("interface.head_bar_ticks"),
                         B("interface.head_bar_hide_full")}));
    out.push_back(group(Area::Interface, Text::InterfaceSecDamageNumbers,  // 3.0.27-beta.12 (idea 15)
                        {B("interface.short_numbers"), B("interface.miss_hidden"), B("interface.number_opacity"),
                         B("interface.number_motion"),
                         B("interface.exp_gain"),  // 3.0.29-beta.62: with the other numbers that fly over a fight
                         B("interface.exp_gain_look").need("interface.exp_gain"),
                         B("interface.exp_gain_back").need("interface.exp_gain"),  // 3.0.29-beta.76
                         D("interface.exp_gain_size", "interface.exp_gain")}));
    out.push_back(group(Area::Interface, Text::InterfaceSecGround,
                        {B("interface.drop_names"), B("interface.drop_highlight"), B("interface.signs")}));
    out.push_back(group(Area::Interface, Text::InterfaceSecLogin,
                        {B("interface.login"), D("interface.login_status"), D("interface.login_news"),
                         D("interface.login_view"), B("interface.char_select"), B("interface.char_make"),
                         D("interface.portraits"), D("interface.char_carousel")}));
    out.push_back(group(Area::Interface, Text::InterfaceSecHomun,
                        {B("interface.homun_ai"), D("interface.homun_aggressive", "interface.homun_ai"),
                         D("interface.homun_defend", "interface.homun_ai"),
                         D("interface.homun_skills", "interface.homun_ai")}));
    // each window's own switch a detail: the group shows behind a button
    out.push_back(group(Area::Interface, Text::InterfaceSecWindows,
                        {D("interface.items"),
                         D("interface.status"), D("interface.skills"), D("interface.equip"),
                         D("interface.npc_talk"), D("interface.npc_remember", "interface.npc_talk"),
                         D("interface.shop"),
                         D("interface.storage"),
                         D("interface.trade"),
                         D("interface.cart"),
                         D("interface.vending"),
                         D("interface.my_shop"), D("interface.sale_chime", "interface.my_shop"),  // .23
                         D("interface.vend_setup"),
                         D("interface.menu"), D("interface.cards"), D("interface.asks"),
                         D("interface.messages"), D("interface.counts"), D("interface.picks"),
                         D("interface.pharmacy_chance", "interface.picks"),  // 3.0.25-beta.23
                         D("interface.party_setup"), D("interface.pet"), D("interface.homun"), D("interface.merc"),
                         D("interface.social"),
                         D("interface.guild"), D("interface.servers"),
                         D("interface.whispers"), D("interface.whisper_setup"), D("interface.macros"),
                         D("interface.tips"), D("interface.loading_bar"), D("interface.emotes"),
                         D("interface.commands"), D("interface.chat_rooms"), D("interface.popups")}));
    out.push_back(group(Area::Interface, Text::PanelHeading,
                        {B("panel.show"), D("panel.layout", "panel.show"), D("panel.size", "panel.show"),
                         D("panel.opacity", "panel.show")}));
    // --- «Керування»
    out.push_back(group(Area::Controls, Text::InterfaceSecKeys,
                        {B("interface.control_hints"), B("interface.arrows_walk"), B("interface.walk_mode"),
                         B("interface.space_action"),
                         B("interface.edge_walk"),  // 3.0.27-beta.16 (RO Classic+ idea 22)
                         D("interface.key_hunt"), D("interface.key_mvp"), D("interface.key_tracker"),
                         D("interface.key_party"), D("interface.key_recap"), D("interface.key_collection"),
                         D("interface.key_quests"),
                         D("interface.detail_console")}));
    // 3.0.24-beta.55 (item 12): the walk mode's keys, under its switch
    out.push_back(group(Area::Controls, Text::KeysHeading,
                        {D("keys.walk_toggle"), D("keys.attack"), D("keys.pick_up"), D("keys.talk"), D("keys.sit"),
                         D("keys.target"), D("keys.camera_left"), D("keys.camera_right"),
                         D("keys.friend")}));  // 3.0.27-beta.11 (RO Classic+ idea 10)
    out.push_back(group(Area::Controls, Text::CameraHeading,
                        {B("camera.indoor"), B("camera.zoom_limit"), B("camera.remember"), B("camera.tilt"),
                         B("camera.smooth"),         // 3.0.27-beta.11 (idea 19)
                         B("camera.portal_behind"),  // 3.0.29-beta.67
                         D("camera.even")}));  // 3.0.28-beta.5
    out.push_back(group(Area::Controls, Text::PagePad,
                        {B("pad.enabled"), B("interface.pad_hints"), B("interface.pad_tiles"),
                         B("interface.pad_walk"), D("interface.walk_arrow", "interface.pad_walk"),
                         D("interface.walk_mark", "interface.pad_walk")}));
    out.push_back(group(Area::Controls, Text::RoextHeading,
                        {B("display.window_lock"), B("display.window_on_top"), B("roext.mouse_buttons"),
                         D("roext.alt_f4"), D("roext.minimize_key"), D("roext.free_cpu"), X("roext.code_page")}));
    // --- «Звук і сповіщення»
    out.push_back(group(Area::Sound, Text::PageSound,
                        {B("sound.output"), B("sound.ambience"), D("sound.ambience_volume", "sound.ambience"),
                         B("sound.engine"), D("sound.rate"), D("sound.voices"), D("sound.background"),
                         D("sound.limiter"), D("sound.stereo"), D("sound.stereo_flip", "sound.stereo"),
                         D("sound.steal"), D("sound.crossfade"), D("sound.reverb"), D("sound.headphones"),
                         D("sound.duck")}));
    out.push_back(group(Area::Sound, Text::NotifyHeading,
                        {B("notify.on"), B("notify.whisper"), B("notify.party"), D("notify.trade"),
                         D("notify.guild"), D("notify.friend"), B("notify.death"), B("notify.attack"),
                         D("notify.recovered"), D("notify.recovered_percent", "notify.recovered"),
                         B("notify.buff_ending"), D("notify.buff_seconds", "notify.buff_ending"),
                         D("notify.party_death"), D("notify.party_low_hp"),
                         D("notify.party_hp", "notify.party_low_hp"), D("notify.party_chat"),
                         D("notify.guild_chat"), D("notify.mention"), D("notify.disconnect"), B("notify.sound"),
                         D("notify.report_answer")}));
    // --- «Швидкість і екран»
    out.push_back(group(Area::Speed, Text::PageQuality,
                        {B("quality.super_light"), B("quality.render_scale"),
                         B("quality.finer"),  // 3.0.28-beta.3
                         D("quality.world_scale"),
                         // «Змінене в грі діє на текстури, завантажені після зміни»
                         B("quality.sharpen"), X("quality.full_colour").next()}));
    out.push_back(group(Area::Speed, Text::PageSmoothing,
                        {B("quality.msaa"), B("quality.taa"), D("quality.alpha_to_coverage").need("quality.msaa"),
                         D("quality.anisotropy"), B("quality.dlss"),
                         D("quality.dlss_model", "quality.dlss").need("quality.dlss"),
                         D("quality.dlss_wait", "quality.dlss").need("quality.dlss"),  // 3.0.27-beta.95
                         D("quality.dlss_scale", "quality.dlss").need("quality.dlss"),
                         D("quality.dlss_width", "quality.dlss").need("quality.dlss"),
                         D("quality.dlss_height", "quality.dlss").need("quality.dlss")}));
    out.push_back(group(Area::Speed, Text::PageFrames,
                        {B("frames.vsync"), B("frames.fps_limit"),
                         B("frames.by_screen").need("frames.fps_limit"),  // 3.0.28-beta.3
                         B("frames.fps_counter"),
                         B("frames.battery_saver"), B("frames.keep_effects"),  // 3.0.23-beta.2
                         D("frames.battery_fps", "frames.battery_saver").need("frames.battery_saver"),
                         D("frames.save_power"), D("frames.keep_fps"), D("frames.light_skills"),
                         D("frames.keep_world", "frames.keep_fps").need("frames.keep_fps"),  // 3.0.28-beta.1
                         B("frames.frame_generation").need("quality.dlss"), D("frames.reflex"),
                         D("frames.reflex_yield", "frames.reflex").need("frames.reflex"),  // 3.0.28-beta.18
                         D("frames.fast_cells"),  // 3.0.28-beta.21
                         D("frames.third_list"),  // 3.0.28-beta.23
                         D("frames.allow_tearing")}));
    out.push_back(group(Area::Speed, Text::PageScreen,
                        {B("display.high_resolution"), B("display.hdr"),
                         D("display.hdr_highlights", "display.hdr").need("display.hdr"),  // 3.0.26-beta.20
                         D("display.ui_native"),
                         D("display.ui_filter"), D("display.crisp_text"), D("display.crisp_numbers"),
                         D("display.number_style"),  // 3.0.25-beta.25: the digits' look, by their sharpness
                         D("display.window_art").need("display.crisp_text"),
                         D("display.dpi_aware")}));  // 3.0.22-beta.6: the window in real pixels where it is needed
    out.push_back(group(Area::Speed, Text::PageRender,
                        {B("renderer.api"), B("renderer.gpu"), D("renderer.bridge"), D("renderer.safe_mode"),
                         // a laptop's two cards: set before the game is playable at all (R-T8FGMM: 5 frames a second)
                         X("renderer.cross_present").start(), D("renderer.gpu_priority"),  // 3.0.27-beta.9 (#290)
                         trial("renderer.remix", "")}));
    // what our renderer draws in the game's place - in the top view too
    out.push_back(group(Area::Speed, Text::CatOwnWorld,
                        {X("view3d.own_models"), X("view3d.fast_ground"),
                         X("effects.leaves_card").need("view3d.own_models"), X("quality.batch_ground")}));
    // --- «Гра й мережа»
    out.push_back(group(Area::Game, Text::WindowsHeading,
                        {B("windows.title_name"), B("windows.remember_place"), B("windows.switch_keys"),
                         B("windows.start_count").start(), D("windows.others_light"), D("windows.others_music"),
                         D("windows.others_sounds")}));
    out.push_back(group(Area::Game, Text::InterfaceSecNet,
                        {B("interface.smooth_fixes"), D("interface.predict_walk"),  // 3.0.21-beta.16: a setting
                         B("connection.patient_entry"), D("connection.entry_pause", "connection.patient_entry"),
                         B("connection.patient_link"),  // 3.0.27-beta.9 (#289)
                         B("connection.auto_relogin")}));  // 3.0.22-beta.3
    out.push_back(group(Area::Game, Text::PageService,
                        // what is told the developers is agreed in the settings app (its first start asks)
                        {B("report.auto"), B("report.disconnects").start(), B("stats.send").start(),
                         B("launcher.direct_start")}));
    out.push_back(group(Area::Game, Text::CatClientFiles,
                        {B("client.updates"), B("client.exe_4gb"),
                         D("client.cps"), D("client.bink"), D("client.ijl"), D("client.mss"),
                         D("client.roext")}));
    // --- «Текстури»
    out.push_back(group(Area::Textures, Text::AiTabWhat,
                        {B("ai.enabled"), D("ai.ground", "ai.enabled"), D("ai.objects", "ai.enabled"),
                         D("ai.monsters", "ai.enabled"), D("ai.players", "ai.enabled"), D("ai.npcs", "ai.enabled"),
                         D("ai.items", "ai.enabled"), D("ai.dyes", "ai.enabled"), D("ai.effects", "ai.enabled"),
                         D("ai.icons", "ai.enabled"), D("ai.ui_pieces", "ai.enabled")}));
    out.push_back(group(Area::Textures, Text::AiTabModels, aiModels()));
    out.push_back(group(Area::Textures, Text::CatAiWork,
                        {D("ai.scale"), D("ai.denoise"), D("ai.budget"), D("ai.min_size"), D("ai.max_size"),
                         D("ai.compress"), D("ai.ahead")}));
    // --- «Діагностика»
    out.push_back(group(Area::Diagnostics, Text::PageDiagnostics,
                        {diag("debug.log"), diag("debug.profile"), diag("debug.xray"), diag("debug.seams_view"),
                         diag("view3d.hide_part"),  // 3.0.24-beta.96
                         diag("interface.uaui_showcase"), diag("mcp.enabled"), diag("mcp.port"),
                         // 3.0.21-beta.7: «Налаштування» itself - turned off there, the window with every other
                         // row was gone; the console opens whatever is off
                         diag("interface.settings_window")}));
    out.push_back(group(Area::Diagnostics, Text::PageDebug,
                        {diag("debug.weak_card"), diag("debug.shader_variants"), diag("debug.record_scene"),
                         diag("debug.state_cache"), diag("debug.merge_draws"), diag("debug.fast_pick"),
                         diag("debug.fast_ftol"), diag("debug.fast_textures"), diag("debug.quick_acks"),
                         diag("debug.text_sizes"),  // 3.0.28-beta.37
                         diag("debug.record_effects"),  // 3.0.28-beta.39
                         diag("debug.login_mark"),  // 3.0.24-beta.139
                         diag("quality.dlss_jitter"), diag("quality.dlss_motion"), diag("renderer.bridge_present"),
                         diag("renderer.bridge_dpi_scale"), diag("display.window_x"), diag("display.window_y"),
                         diag("ai.generate")}));
    // The effects hidden behind «Вигляд умінь» that no group's member is (the mages' parts): the file's alone, with
    // the skills
    std::map<std::string, bool> placed;
    Group* skills = nullptr;
    for (Group& g : out) {
        for (const Row& r : g.rows) placed[r.key] = true;
        if (g.area == Area::Picture && g.name == Text::FxGroupSkillEffects) skills = &g;
    }
    for (const IniSetting& s : iniSettings()) {
        const std::string key = sectionKey(s);
        if (skills && !placed[key] && hiddenEffect(key.c_str())) skills->rows.push_back(X(key));
    }
    // Direct3D 12 alone draws these; the 3D view's rows do nothing in the top view («Моделі нашим рендером» does)
    static const char* const kDirect3D12[] = {
        "view3d.shadows",         "renderer.cross_present",
        "frames.third_list",  // 3.0.28-beta.23
        "renderer.remix",         "display.hdr",              "display.ui_native",     "quality.taa",
        "display.hdr_highlights",  // 3.0.26-beta.20
        "effects.motes",          "effects.floor_reflections", "effects.shafts",       "effects.bloom",
        "effects.storms",           "effects.grass",         "effects.skill_sparks",
        "effects.map_fade",       "effects.ripples",          "effects.wet_ground",    "effects.sand_drift",
        "effects.wet_walls",      "effects.butterflies",      "effects.night_fireflies",
        "effects.leaf_fall",      "effects.embers",           "effects.splashes",      "effects.cave_drips",
        "effects.underwater",     "effects.materials",        "effects.ground_seams",  "effects.smooth_hills",
        "effects.own_ground",     "effects.world_reflections",  "effects.season_falls",  // 3.0.25-beta.5
        // (3.0.25-beta.4: the seasons, the rain's wet and the footprints drawn by Direct3D 11 too - off the list)
        "effects.night_windows",  "effects.shared_wind",      "effects.lit_dust",      "effects.rain_splashes",
        "effects.dragonflies",    "ai.generate",
        // (3.0.29-beta.27: the near ring, the land, the sea past the edges by Direct3D 11 too - off the list)
        "view3d.airships",  // 3.0.24-beta.74
        "view3d.sea_ships",  "view3d.lake_boats",  // 3.0.24-beta.131
        "view3d.next_map_ahead"};  // 3.0.27-beta.69
    for (Group& g : out)
        for (Row& r : g.rows) {
            for (const EffectNeed& n : kEffectNeeds)
                if (r.key == n.key) r.needs.push_back(Need{NeedKind::Row, n.needs});
            for (const char* k : kDirect3D12)
                if (r.key == k) r.needs.push_back(Need{NeedKind::Direct3D12});
            // 3.0.27-beta.16: the ring in the game's own view - the 3D view's not needed
            if (r.key.compare(0, 7, "view3d.") == 0 && r.key != "view3d.own_models" &&
                r.key != "view3d.near_maps_normal")
                r.needs.push_back(Need{NeedKind::View3d});
            // 3.0.21-beta.10: the aura is made when the character appears - «після телепорту чи нової карти»
            // 3.0.24-beta.41: drawn in the remaster mode alone (impl.hpp shadowCollecting, mirrorCollecting)
            if (r.key == "effects.torch_shadows" || r.key == "effects.world_reflections")
                r.needs.push_back(Need{NeedKind::Remaster});
            if (r.key == "effects.aura") r.nextMap = true;
            // 3.0.25-beta.46: the first star in the 3D view's sky alone; the sleigh there, by Direct3D 12 alone
            if (r.key == "effects.holiday_star") r.needs.push_back(Need{NeedKind::View3d});
            if (r.key == "effects.holiday_sleigh") {
                r.needs.push_back(Need{NeedKind::View3d});
                r.needs.push_back(Need{NeedKind::Direct3D12});
            }
        }
    return out;
}

struct Index {
    std::vector<Group> groups = build();
    std::map<std::string, std::pair<int, int>> at;
    Index() {
        for (size_t g = 0; g < groups.size(); ++g)
            for (size_t r = 0; r < groups[g].rows.size(); ++r) at.emplace(groups[g].rows[r].key, std::pair{g, r});
    }
};

const Index& index() {
    static const Index i;
    return i;
}

}  // namespace

Text areaName(Area a) {
    switch (a) {
        case Area::Picture: return Text::LookPicture;
        case Area::View3d: return Text::View3dHeading;
        case Area::Interface: return Text::ViewInterface;
        case Area::Controls: return Text::CatControls;
        case Area::Sound: return Text::CatSound;
        case Area::Speed: return Text::CatSpeed;
        case Area::Game: return Text::CatGame;
        case Area::Textures: return Text::LookTextures;
        case Area::Diagnostics: break;
    }
    return Text::PageDiagnostics;
}

const std::vector<Group>& groups() { return index().groups; }

const Row* find(const std::string& sectionKey) {
    const Index& i = index();
    const auto it = i.at.find(sectionKey);
    return it == i.at.end() ? nullptr : &i.groups[size_t(it->second.first)].rows[size_t(it->second.second)];
}

const Group* groupOf(const std::string& sectionKey) {
    const Index& i = index();
    const auto it = i.at.find(sectionKey);
    return it == i.at.end() ? nullptr : &i.groups[size_t(it->second.first)];
}

Home homeOf(const Row& r) {
    if (hiddenEffect(r.key.c_str())) return Home::File;
    if (r.status != Status::Permanent) return Home::Lab;
    return appliesNow(r.key) && !r.atStart ? Home::Game : Home::Start;
}

static bool rowOn(const char* key, const Config& shown) {
    const IniSetting* s = key ? findSetting(key) : nullptr;
    if (!s || s->tokens.empty()) return true;
    return tokenOf(*s, shown) != s->tokens[0];  // a check on, a list off its first word
}

// A needed row's name, its stand-in's after it, each between `open` and `close`; "" none such
static std::string neededName(const Need& n, Lang l, const char* open, const char* close) {
    const IniSetting* s = n.key ? findSetting(n.key) : nullptr;
    if (!s) return {};
    const std::string name = open + std::string(tr(l, s->label)) + close;
    const IniSetting* other = n.orKey ? findSetting(n.orKey) : nullptr;
    return other ? fmt(tr(l, Text::NeedEither), {name, open + std::string(tr(l, other->label)) + close}) : name;
}

bool met(const Need& n, const Config& shown, bool direct3d12, bool view3d) {
    if (n.kind == NeedKind::Direct3D12) return direct3d12;
    if (n.kind == NeedKind::Direct3D11) return !direct3d12;
    if (n.kind == NeedKind::View3d) return view3d;
    if (n.kind == NeedKind::Remaster) return shown.effects.tier != 1;  // 3.0.24-beta.41: not «Класика»
    return rowOn(n.key, shown) || (n.orKey && rowOn(n.orKey, shown));
}

std::vector<LabSection> trials() {
    std::vector<LabSection> out;
    for (const Group& g : groups())
        for (const Row& r : g.rows) {
            if (r.status != Status::Trial) continue;
            if (out.empty() || out.back().area != g.area) out.push_back(LabSection{g.area, {}});
            out.back().rows.push_back(&r);
        }
    return out;
}

std::vector<const Row*> liveDiagnostics() {
    std::vector<const Row*> out;
    for (const Group& g : groups())
        for (const Row& r : g.rows)
            if (r.status == Status::Diagnostic && appliesNow(r.key)) out.push_back(&r);
    return out;
}

bool About::allMet() const {
    for (const NeedWord& n : needs)
        if (!n.met) return false;
    return true;
}

About about(const Row& r, const Config& shown, bool direct3d12, bool view3d, Lang l) {
    About a;
    a.since = r.since;
    for (const Need& n : r.needs) {
        NeedWord w;
        w.met = met(n, shown, direct3d12, view3d);
        if (n.kind == NeedKind::Direct3D12) {
            w.name = "Direct3D 12";
        } else if (n.kind == NeedKind::Direct3D11) {
            w.name = "Direct3D 11";
        } else if (n.kind == NeedKind::View3d) {
            w.name = tr(l, Text::View3dHeading);
        } else if (n.kind == NeedKind::Remaster) {
            w.name = tr(l, Text::FxTierRemaster);
        } else {
            w.name = neededName(n, l, "", "");
            if (w.name.empty()) continue;
        }
        a.needs.push_back(std::move(w));
    }
    a.afterRestart = !appliesNow(r.key);
    a.nextMap = r.nextMap;
    return a;
}

std::string aboutText(const About& a, Lang l, const char* yes, const char* no) {
    std::vector<std::string> parts;
    if (!a.since.empty()) parts.push_back(fmt(tr(l, Text::LabSince), {a.since}));
    if (!a.needs.empty()) {
        std::string list;
        for (const NeedWord& n : a.needs) list += (list.empty() ? "" : ", ") + std::string(n.met ? yes : no) + n.name;
        parts.push_back(fmt(tr(l, Text::LabNeeds), {list}));
    }
    if (a.afterRestart) parts.push_back(tr(l, Text::LabAfterRestart));
    if (a.nextMap) parts.push_back(tr(l, Text::LabNextMap));
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : " \xC2\xB7 ") + p;
    return out;
}

std::string whyNot(const Row& r, const Config& shown, bool direct3d12, bool view3d, Lang l) {
    Now now;
    now.direct3d12 = direct3d12;
    now.view3d = view3d;
    return whyNot(r, shown, now, l);
}

namespace {

// The map cannot show what the row is about (core/effect_where: by the map's name - the open sky, the desert, a
// cave…): an effect's own switch, a part by the effect it stands under, the season by «Пори року». The weather's
// kind is a choice: whichever is chosen falls under the open sky alone - said indoors only
bool notHere(const Row& r, const std::string& map, const EffectSettings& e) {
    if (r.key == "effects.weather_kind") return !outdoors(map);
    std::string effect;
    if (r.key == "effects.season") effect = "effects.seasons";
    else if (effect_groups::memberOf(r.key)) effect = r.key;
    else if (!r.under.empty() && effect_groups::memberOf(r.under)) effect = r.under;
    return !effect.empty() && !effect_where::worksOn(effect, map, e);
}

}  // namespace

std::string whyNot(const Row& r, const Config& shown, const Now& now, Lang l) {
    std::vector<std::string> parts;
    std::string rows;
    bool card12 = false, card11 = false, view = false, remaster = false;
    const Group* g = groupOf(r.key);
    for (const Need& n : r.needs) {
        if (met(n, shown, now.direct3d12, now.view3d)) continue;
        if (n.kind == NeedKind::Direct3D12) {
            card12 = true;
        } else if (n.kind == NeedKind::Direct3D11) {
            card11 = true;
        } else if (n.kind == NeedKind::View3d) {
            view = !now.ownEntry || !g || g->area != Area::View3d;
        } else if (n.kind == NeedKind::Remaster) {
            remaster = true;
        } else if (const std::string name = neededName(n, l, "\xC2\xAB", "\xC2\xBB"); !name.empty()) {
            rows += (rows.empty() ? "" : ", ") + name;
        }
    }
    if (card12) parts.push_back(tr(l, Text::WhyDirect3D12));
    if (card11) parts.push_back(tr(l, Text::WhyDirect3D11));
    if (view) parts.push_back(tr(l, Text::WhyView3d));
    if (remaster) parts.push_back(tr(l, Text::WhyRemaster));
    if (!rows.empty()) parts.push_back(fmt(tr(l, Text::WhyNeeds), {rows}));
    // 3.0.21-beta.10: the map cannot show it (the weather indoors, the year in the desert, grass in a cave)
    if (!now.map.empty() && notHere(r, now.map, shown.effects)) parts.push_back(tr(l, Text::WhyNotHere));
    // 3.0.25-beta.13 (the owner 9.12: the tree «так и не нашел» - «Свято» on «Авто» before its days): the holiday's
    // parts - their days while it is off by the calendar, «Ніколи» chosen; the tree's place and Prontera entered anew;
    // the fireworks' minutes (a date not known: no days said)
    const bool garlands = r.key == "effects.holiday_garlands", tree = r.key == "effects.holiday_tree",
               fireworks = r.key == "effects.holiday_fireworks", snowmen = r.key == "effects.holiday_snowmen",
               music = r.key == "effects.holiday_music";  // 3.0.25-beta.21: the snowmen, Lutie's tune
    const bool townTrees = r.key == "effects.holiday_town_trees", star = r.key == "effects.holiday_star";  // .46
    const bool hats = r.key == "effects.holiday_hats", sleighRow = r.key == "effects.holiday_sleigh";
    if (garlands || tree || fireworks || snowmen || music || townTrees || star || hats || sleighRow) {
        const int choice = shown.effects.holiday;
        if (choice == holiday::kNever)
            parts.push_back(tr(l, Text::WhyHolidayNever));
        else if (fireworks && now.month > 0)
            parts.push_back(tr(l, Text::WhyFireworksWhen));
        else if (star && now.month > 0)  // 3.0.25-beta.46: its own evening, not the holiday's days
            parts.push_back(tr(l, Text::WhyFirstStarWhen));
        else if (!fireworks && now.month > 0 && !holiday::on(choice, now.month, now.day))
            parts.push_back(tr(l, Text::WhyHolidayDays));
        if (tree) parts.push_back(tr(l, Text::WhyHolidayTree));
        if (snowmen) parts.push_back(tr(l, Text::WhyHolidaySnowmen));
        if (music) parts.push_back(tr(l, Text::WhyHolidayMusic));
        if (townTrees) parts.push_back(tr(l, Text::WhyHolidayTownTrees));
        if (hats) parts.push_back(tr(l, Text::WhyHolidayHats));
        if (sleighRow) parts.push_back(tr(l, Text::WhyHolidaySleigh));
    }
    // 3.0.25-beta.14: the game's own sakura - its two places and the trees' blossom there (core/game_weather)
    if (r.key == "effects.season_sakura") parts.push_back(tr(l, Text::WhySakuraWhere));
    // 3.0.25-beta.35: the drifts - while the snow lies, by the winter
    if (r.key == "effects.season_snowdrifts" || r.key == "effects.season_drift_posts" ||
        r.key == "effects.season_snow_ripples" || r.key == "effects.season_road_ripples" ||
        r.key == "effects.season_drift_height" ||
        r.key == "effects.season_road_snow")
        parts.push_back(tr(l, Text::WhyDriftsWhen));
    // 3.0.25-beta.21: the seamless map change - a map changed in the world alone, a load up to 2.5 s
    if (r.key == "interface.seamless_maps") parts.push_back(tr(l, Text::WhySeamlessWhen));
    // 3.0.25-beta.22: the kills and «Колекція» - from when they are on, on this computer; where the window opens
    if (r.key == "interface.kill_counts") parts.push_back(tr(l, Text::WhyKillCounts));
    if (r.key == "interface.collection") parts.push_back(tr(l, Text::WhyCollection));
    if (r.key == "interface.quests") parts.push_back(tr(l, Text::WhyQuests));                 // 3.0.27-beta.92
    if (r.key == "interface.refine_chance") parts.push_back(tr(l, Text::WhyRefineChance));      // 3.0.25-beta.23
    if (r.key == "interface.gear_bonuses") parts.push_back(tr(l, Text::WhyGearBonuses));        // 3.0.27-beta.13
    if (r.key == "interface.taming_chance") parts.push_back(tr(l, Text::WhyTamingChance));      // 3.0.25-beta.23
    if (r.key == "interface.target_of_target" || r.key == "interface.boss_frame")
        parts.push_back(tr(l, Text::WhyTargetFrame));  // 3.0.27-beta.12 (idea 17)
    if (r.key == "interface.pharmacy_chance") parts.push_back(tr(l, Text::WhyPharmacyChance));  // 3.0.25-beta.23
    if (r.key == "interface.smart_cast") parts.push_back(tr(l, Text::WhySmartCast));            // 3.0.25-beta.24
    if (r.key == "interface.target_skip_taken" || r.key == "interface.target_skip_plants" ||
        r.key == "interface.target_bosses_first" || r.key == "interface.target_skip_passive" ||
        r.key == "interface.target_after_kill")
        parts.push_back(tr(l, Text::WhyTargetRules));                                           // 3.0.27-beta.10
    if (r.key == "interface.heal_lowest") parts.push_back(tr(l, Text::WhyHealLowest));          // 3.0.27-beta.10
    if (r.key == "interface.party_marks") parts.push_back(tr(l, Text::WhyPartyMarks));          // 3.0.27-beta.10
    if (r.key.rfind("interface.names_", 0) == 0) parts.push_back(tr(l, Text::WhyNames));        // 3.0.27-beta.11
    if (r.key == "interface.head_bar_self" || r.key == "interface.head_bars_party")
        parts.push_back(tr(l, Text::WhyHeadBars));  // 3.0.27-beta.12
    else if (r.key.rfind("interface.head_bar_", 0) == 0 && shown.hpBars == HpBars::Game && !shown.headBarSelf &&
             !shown.headBarsParty)
        parts.push_back(fmt(tr(l, Text::WhyHpBarsGame),  // 3.0.29-beta.62: nothing of ours to show them on
                            {tr(l, Text::InterfaceHpBars), tr(l, Text::InterfaceHpBarsGame)}));
    if (r.key == "interface.short_numbers" || r.key == "interface.miss_hidden" ||
        r.key == "interface.number_opacity" || r.key == "interface.number_motion")
        parts.push_back(tr(l, Text::WhyDamageNumbers));  // 3.0.27-beta.12 (idea 15)
    if ((r.key == "interface.exp_gain_back" || r.key == "interface.exp_gain_size") &&
        shown.expGainLook == ExpGainLook::Words)  // 3.0.29-beta.76
        parts.push_back(fmt(tr(l, Text::WhyExpWords), {tr(l, Text::InterfaceExpLookWords)}));
    if (r.key == "interface.corner_clock") parts.push_back(tr(l, Text::WhyCornerClock));        // 3.0.27-beta.11
    if (r.key == "interface.server_position") parts.push_back(tr(l, Text::WhyServerPosition));  // 3.0.27-beta.11
    if (r.key == "camera.smooth") parts.push_back(tr(l, Text::WhyCameraSmooth));                // 3.0.27-beta.11
    if (r.key == "interface.party_buffs") parts.push_back(tr(l, Text::WhyPartyBuffs));          // 3.0.25-beta.24
    if (r.key == "interface.party_frames") parts.push_back(tr(l, Text::WhyPartyFrames));        // 3.0.27-beta.13
    if (r.key == "interface.own_colours") parts.push_back(tr(l, Text::WhyOwnColours));          // 3.0.27-beta.14
    if (r.key == "interface.layout_grid" || r.key == "interface.layout_placeholders")
        parts.push_back(tr(l, Text::WhyLayouts));  // 3.0.27-beta.14 (idea 11)
    if (r.key == "interface.pad_layout" || r.key == "interface.pad_bigger") parts.push_back(tr(l, Text::WhyPadLayout));
    if (r.key == "interface.hotbar_next" || r.key == "interface.hotbar_third" || r.key == "interface.hotbar_own")
        parts.push_back(tr(l, Text::WhyMoreBars));  // 3.0.27-beta.15 (idea 12)
    if (r.key == "interface.hotbar_sets") parts.push_back(tr(l, Text::WhyHotbarSets));
    if (r.key == "interface.edge_walk") parts.push_back(tr(l, Text::WhyEdgeWalk));  // 3.0.27-beta.16 (idea 22)
    if (r.key == "interface.next_step") parts.push_back(tr(l, Text::WhyNextStep));  // 3.0.27-beta.89
    if (now.otherAi && (r.key == "interface.homun_ai" || r.under == "interface.homun_ai"))
        parts.push_back(tr(l, Text::WhyOtherAi));  // 3.0.29-beta.79
    if (r.key == "view3d.near_maps_normal") parts.push_back(tr(l, Text::WhyNearMapsNormal));  // (idea 21)
    // 3.0.28-beta.1 (core/small_world): the world has a size of its own under DLSS, TAA and MSAA - Direct3D 12's all
    if ((r.key == "quality.world_scale" || r.key == "frames.keep_world") && now.direct3d12 &&
        (shown.dlss != "off" || shown.taa || shown.msaa > 1))
        parts.push_back(tr(l, Text::WhyWorldScale));
    if (r.key == "frames.keep_world" && shown.keepEffects) parts.push_back(tr(l, Text::WhyKeepWorld));
    // 3.0.28-beta.3 (core/finer): at the picture's most already, or the frames kept by lowering
    if (r.key == "quality.finer" && (shown.dlss == "dlaa" || (shown.dlss == "off" && shown.renderScale >= 200)))
        parts.push_back(tr(l, Text::WhyFinerMost));
    if ((r.key == "quality.finer" || r.key == "quality.dlss") && shown.superLight)  // DLSS: 3.0.28-beta.32
        parts.push_back(tr(l, Text::WhyFinerLight));
    if (r.key == "view3d.near_maps" && shown.superLight && !shown.nearMapsLight)
        parts.push_back(tr(l, Text::WhyNearMapsLight));  // 3.0.27-beta.95 (F175)
    if (r.key == "view3d.next_map_ahead") parts.push_back(tr(l, Text::WhyNextMapAhead));        // 3.0.27-beta.69
    if (r.key == "display.number_style") parts.push_back(tr(l, Text::WhyNumberStyle));          // 3.0.25-beta.25
    if (r.nextMap) parts.push_back(tr(l, Text::WhyNextMap));
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : " \xC2\xB7 ") + p;
    return out;
}

}  // namespace uagfx::settings::catalogue
