#include "core/effect_groups.hpp"
#include "core/config.hpp"
#include "core/effect_where.hpp"
#include "core/weather.hpp"
#include "test.hpp"

using namespace uagfx;
using effect_where::worksOn;

TEST(effect_where_a_cave_and_a_field) {
    // 2.6.22, the console's «Только на этой карте» (the user: «в пещере не будут мешать трава и погода»)
    const EffectSettings e;
    for (const char* k : {"effects.grass", "effects.flowers",
                          "effects.weather", "effects.storms", "effects.butterflies", "effects.morning_fog",
                          "effects.ground_seams", "effects.no_game_fog"})
        CHECK(!worksOn(k, "pay_dun00", e));
    for (const char* k : {"effects.wet_walls", "effects.cave_drips", "effects.lit_dust", "effects.torch",
                          "effects.actor_shadows", "effects.water", "effects.lamps", "effects.motes"})
        CHECK(worksOn(k, "pay_dun00", e));  // the map's file is not read: its torches, lamps, water are listed
    for (const char* k : {"effects.grass", "effects.flowers", "effects.butterflies",
                          "effects.morning_fog", "effects.footprints", "effects.seasons"})
        CHECK(worksOn(k, "prt_fild08", e));
    for (const char* k : {"effects.wet_walls", "effects.cave_drips", "effects.lit_dust", "effects.underwater",
                          "effects.swamp", "effects.lava",
                          "effects.sand_drift", "effects.weather", "effects.floor_reflections"})
        CHECK(!worksOn(k, "prt_fild08", e));
}

TEST(effect_where_the_weather_chosen) {
    EffectSettings e;  // auto: the map's own
    CHECK(worksOn("effects.weather", "niflheim", e) && worksOn("effects.storms", "niflheim", e));
    CHECK(worksOn("effects.wet_ground", "niflheim", e) && worksOn("effects.floor_reflections", "niflheim", e));
    e.weatherKind = weather::kWeatherRain;
    CHECK(worksOn("effects.storms", "prt_fild08", e) && worksOn("effects.rain_wet", "prt_fild08", e));
    CHECK(!worksOn("effects.storms", "prt_in", e));  // under a roof none
    e.weatherKind = weather::kWeatherSnow;
    CHECK(worksOn("effects.weather", "prt_fild08", e) && !worksOn("effects.storms", "prt_fild08", e));
    e.weatherKind = weather::kWeatherClear;
    CHECK(!worksOn("effects.weather", "xmas", e));
}

TEST(effect_where_the_places) {
    const EffectSettings e;
    CHECK(worksOn("effects.lava", "mag_dun01", e) && !worksOn("effects.lava", "mag_dun03", e));
    CHECK(worksOn("effects.footprints", "xmas", e) && worksOn("effects.footprints", "moc_fild12", e));
    CHECK(!worksOn("effects.footprints", "prt_in", e));
    CHECK(worksOn("effects.sand_drift", "moc_fild12", e) && !worksOn("effects.morning_fog", "moc_fild12", e));
    CHECK(worksOn("effects.underwater", "iz_dun02", e) && worksOn("effects.swamp", "um_fild01", e));
    CHECK(worksOn("effects.region_looks", "payon", e));
    CHECK(!worksOn("effects.seasons", "moc_fild12", e));  // the desert has no seasons
    // 3.0.26-beta.19: Assumptio in gold where the winter's snow lies - a field, not a house or the desert
    CHECK(worksOn("effects.season_halo", "prt_fild08", e) && worksOn("effects.season_halo", "payon", e));
    CHECK(!worksOn("effects.season_halo", "prt_in", e) && !worksOn("effects.season_halo", "moc_fild12", e));
    // 3.0.25-beta.3: the trodden paths where the grass grows - a field, not a dungeon or a town's hall
    for (const char* k : {"effects.trodden_paths", "effects.trodden_grass"})
        CHECK(worksOn(k, "prt_fild08", e) && !worksOn(k, "pay_dun00", e) && !worksOn(k, "prt_in", e));
    // no map yet: everything is listed
    for (int i = 0; i < effect_groups::memberCount(); ++i)
        CHECK(worksOn(std::string("effects.") + effect_groups::members()[i].key, "", e));
}

// 3.0.18-beta.252 (R-9UNG8S «в замке трава плоская с отражением»): the console's «Тільки на цій карті» shows the
// grass and its dew in a guild castle; the halls' floors reflect there as before, its sky's effects stay off
TEST(effect_where_grass_in_the_guild_castles) {
    const EffectSettings e;
    for (const char* k : {"effects.grass", "effects.dew", "effects.floor_reflections"})
        CHECK(worksOn(k, "prtg_cas01", e));
    for (const char* k : {"effects.morning_fog", "effects.ground_seams", "effects.butterflies"})
        CHECK(!worksOn(k, "prtg_cas01", e));
    CHECK(!worksOn("effects.grass", "prt_castle", e));
}
