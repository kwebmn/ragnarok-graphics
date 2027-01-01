#include "core/outdoors.hpp"
#include "core/cave_vault.hpp"
#include "core/climate.hpp"
#include "core/sound_place.hpp"
#include "core/living.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(outdoors_the_desert_shimmers) {
    // 0.35: Morroc and its fields shimmer far off in the heat.
    for (const char* m : {"morocc", "moc_fild01", "moc_fild20", "moc_ruins"}) CHECK(desert(m));
    for (const char* m : {"prontera", "moc_pryd01", "moc_prydb1", "prt_fild08", ""}) CHECK(!desert(m));
}

TEST(outdoors_are_the_fields_and_the_towns) {
    // 0.33: cloud shadows only under the open sky.
    for (const char* m : {"prontera", "payon", "morocc", "geffen", "alberta", "aldebaran", "umbala", "yuno",
                          "lighthalzen", "rachel", "splendide", "manuk", "eclage", "prt_fild08", "moc_fild20",
                          "pay_fild01", "um_fild02", "spl_fild01", "cmd_fild03", "mid_camp"})
        CHECK(outdoors(m));
    for (const char* m : {"mag_dun01", "prt_in", "geffen_in", "alberta_in", "1@tower", "gld_dun01", "prtg_cas01",
                          "pvp_y_1-1", "que_qsch01", "job3_war01", "mid_campin", "", "prt_maze01", "gl_prison"})
        CHECK(!outdoors(m));
}

TEST(outdoors_floors_shine_where_they_are_smooth) {
    // 2.5.17: the floors reflected what stands on them on every map under a roof - a cave's cracked earth too (the
    // developer's report R-HNEYBN: anthell01, smeared copies of the loot and the knight under them). Now the smooth
    // floors alone: castles, churches, towers, labs, temples, ice; houses half; dungeons of earth and rock none.
    CHECK(floorShine("anthell01") == 0.0f && floorShine("mag_dun01") == 0.0f && floorShine("iz_dun02") == 0.0f);
    CHECK(floorShine("orcsdun01") == 0.0f && floorShine("moc_pryd04") == 0.0f && floorShine("gl_prison") == 0.0f);
    CHECK(floorShine("thor_v02") == 0.0f && floorShine("odin_tem02") == 0.0f);  // lava rock; a temple under the sky
    CHECK(floorShine("prt_church") == 1.0f && floorShine("prtg_cas01") == 1.0f && floorShine("gl_cas02") == 1.0f);
    CHECK(floorShine("c_tower2") == 1.0f && floorShine("lhz_dun03") == 1.0f && floorShine("tha_t07") == 1.0f);
    CHECK(floorShine("ice_dun02") == 1.0f && floorShine("ra_san04") == 1.0f && floorShine("kh_dun01") == 1.0f);
    CHECK(floorShine("prt_in") == 0.5f && floorShine("payon_in01") == 0.5f && floorShine("yuno_in03") == 0.5f);
    CHECK(floorShine("prontera") == 0.0f && floorShine("moc_fild15") == 0.0f);  // under the sky: the rain decides
    CHECK(floorShine("") == 0.0f);
}

// 3.0.11-beta.299 (the owner: «нубзона, мжолниры ... плоской карта быть не должна»): the green open maps the name
// rule took for a roof - Mjolnir, the novice grounds, the guild castles' fields, Byalan Island, Moscovia's forests -
// under the sky now; their castles, the school's rooms and the dungeons still not
TEST(outdoors_the_green_open_maps) {
    for (const char* m : {"mjolnir_01", "mjolnir_12", "new_1-2", "new_5-3", "new_zone03", "pay_gld", "izlu2dun",
                          "mosk_dun01", "glast_01", "alb2trea", "pvp_y_2-3", "prt_monk"})
        CHECK(uagfx::outdoors(m));
    for (const char* m : {"new_1-1", "new_1-4", "payg_cas01", "izlu_dun01", "mosk_in", "gl_cas01", "gefenia01"})
        CHECK(!uagfx::outdoors(m));
}

// 3.0.18-beta.252 (R-9UNG8S, the owner on prtg_cas01: «в замке трава плоская с отражением»): a guild castle's map is
// mostly its courtyards' grass under the sky, its halls (the Emperium's) inside the same map - our grass grows there
// (off the halls' floors: ground_heights::interiorTexture), the rest stays as under a roof: no weather, no sky's
// light, the halls' polished floors reflecting
TEST(outdoors_grass_grows_in_the_guild_castles_courtyards) {
    for (const char* m : {"prtg_cas01", "payg_cas03", "gefg_cas05", "aldeg_cas02", "schg_cas01", "arug_cas02",
                          "nguild_prt", "nguild_pay"}) {
        CHECK(castleGrounds(m));
        CHECK(grassGrows(m));
        CHECK(!outdoors(m));
        CHECK(floorShine(m) == 1.0f);
    }
    for (const char* m : {"prt_fild08", "prontera", "mjolnir_01", "pay_gld"}) {
        CHECK(grassGrows(m));
        CHECK(!castleGrounds(m));
    }
    for (const char* m : {"prt_castle", "gl_cas01", "prt_church", "pay_dun00", "prt_in", "gefenia01", ""}) {
        CHECK(!grassGrows(m));
        CHECK(!castleGrounds(m));
    }
}

// 3.0.22-beta.17 (the owner's R-EE9QTG, new_zone02 «интересный глюк нашел в помещении»: the open sky over a hall and
// a white void past its door): the novice academy's hall a room - the 3D view's vault over it; the novice grounds
// round it still under the sky (.299)
TEST(outdoors_the_novice_academy_hall_is_a_room) {
    CHECK(!uagfx::outdoors("new_zone02"));
    CHECK(uagfx::outdoors("new_zone01") && uagfx::outdoors("new_zone03") && uagfx::outdoors("new_zone04"));
}

// 3.0.24-beta.10 (a player: «Comodo Beach was inside a cave ... Seeing a sun and a horizon there is just wrong»): the
// town lies in a cave - its pink is the crystals' light on the roof (comodo.rsw: diffuse 0.6/0.2/0.3, ambient
// 0.3/0.4/0.8); its fields stand under the sky (cmd_fild01-09: white light)
TEST(outdoors_comodo_town_in_a_cave_its_fields_open) {
    CHECK(!uagfx::outdoors("comodo"));
    CHECK(uagfx::outdoors("cmd_fild01"));
    CHECK(uagfx::outdoors("cmd_fild09"));
    CHECK(uagfx::cave_vault::forMap("comodo"));
    CHECK(!uagfx::cave_vault::forMap("cmd_fild02"));
    CHECK(uagfx::sound::roomOf("comodo") == uagfx::sound::Room::Cave);
    CHECK(uagfx::sound::roomOf("cmd_fild02") == uagfx::sound::Room::Open);
}

// 3.0.24-beta.143 (the owner 5.12 «надо тест на новые карты»: the 23 maps the server opened again, walked through
// on the desktop): the client has them by other maps' files (data\resnametable.txt) - each looks as the map it is,
// by name: Bossnia (gef_dun03) a cave with its vault, que_san04/que_temsky the sanctuary's and the Pope's polished
// floors (ra_san04, ra_temsky), z_agit the priests' house (job_prist)
TEST(outdoors_the_new_maps_look_as_the_maps_they_are) {
    const char* const pairs[][2] = {
        {"dic_dun03", "dic_dun02"},   {"que_san04", "ra_san04"},    {"que_temsky", "ra_temsky"},
        {"z_agit", "job_prist"},      {"arug_cas04", "arug_cas03"}, {"arug_cas05", "arug_cas03"},
        {"schg_cas04", "schg_cas01"}, {"schg_cas05", "schg_cas01"}, {"itemmall", "auction_01"},
        {"force_4-1", "force_map1"},  {"force_5-1", "force_map1"},  {"06guild_01", "guild_vs2"},
        {"06guild_02", "guild_vs2"},  {"06guild_03", "guild_vs2"},  {"06guild_04", "guild_vs2"},
        {"06guild_05", "guild_vs2"},  {"06guild_06", "guild_vs2"},  {"06guild_07", "guild_vs2"},
        {"06guild_08", "guild_vs2"},  {"bossnia_01", "gef_dun03"},  {"bossnia_02", "gef_dun03"},
        {"bossnia_03", "gef_dun03"},  {"bossnia_04", "gef_dun03"}};
    for (const auto& p : pairs) {
        const std::string map = p[0], was = p[1];
        CHECK(outdoors(map) == outdoors(was) && grassGrows(map) == grassGrows(was) && desert(map) == desert(was));
        CHECK(castleGrounds(map) == castleGrounds(was) && floorShine(map) == floorShine(was));
        CHECK(cave_vault::forMap(map) == cave_vault::forMap(was));
        CHECK(cave_vault::postsFor(map) == cave_vault::postsFor(was));
        CHECK(cave_vault::ceilingFor(map, outdoors(map)) == cave_vault::ceilingFor(was, outdoors(was)));
        CHECK(sound::roomOf(map) == sound::roomOf(was));
        CHECK(living::placeOf(map, outdoors(map), false) == living::placeOf(was, outdoors(was), false));
        if (!(floorShine(map) == floorShine(was)) || !(cave_vault::forMap(map) == cave_vault::forMap(was)) ||
            !(sound::roomOf(map) == sound::roomOf(was)))
            std::printf("  %s looks other than %s\n", map.c_str(), was.c_str());
    }
}

// 3.0.25-beta.6 (the seasons page's 21): the holiday's garlands go on the towns' roofs alone
TEST(outdoors_the_towns_by_name) {
    CHECK(town("prontera"));
    CHECK(town("xmas"));
    CHECK(town("alberta"));
    CHECK(town("moscovia"));
    CHECK(!town("prt_fild08"));
    CHECK(!town("prt_in"));
    CHECK(!town("pay_dun00"));
    CHECK(!town(""));
}

// 3.0.27-beta.48 (TestHD 22.12: Rachel's temple garden in the 3D view under a black sky in broad day, nothing past its
// walls): open maps the name rule took for a roof, all but Nameless Island's day and El Dicastes on the world map's
// sheet - no word of a field in their names, «dun» or «gld» in some
TEST(outdoors_the_open_maps_of_the_world_map) {
    for (const char* m : {"ra_temple", "moc_ruins", "tur_dun01", "aru_gld", "nameless_n", "nameless_i", "dicastes01",
                          "dicastes02"})
        CHECK(outdoors(m));
    for (const char* m : {"ra_temin", "ra_temsky", "tur_dun02", "nameless_in", "dic_in01", "arug_cas01", "moc_pryd01",
                          "gld_dun01", "aru_in01"})
        CHECK(!outdoors(m));
    CHECK(floorShine("ra_temple") == 0.0f);  // stone walks: the rain decides there
    CHECK(floorShine("ra_temin") == 1.0f);
    // the turtles' jungle and the guilds' land among Veins' fields have no winter; the temple has Rachel's
    CHECK(climate::of("tur_dun01") == climate::Winter::None);
    CHECK(climate::of("aru_gld") == climate::Winter::None);
    CHECK(climate::of("ra_temple") == climate::of("rachel"));
}

// 3.0.27-beta.48: an open map with «dun» or «gld» in its name answers as a field, not as a cave
TEST(outdoors_the_open_maps_sound) {
    for (const char* m : {"tur_dun01", "izlu2dun", "mosk_dun01", "aru_gld", "pay_gld", "prt_gld"})
        CHECK(uagfx::sound::roomOf(m) == uagfx::sound::Room::Open);
    CHECK(uagfx::sound::roomOf("ein_fild01") == uagfx::sound::Room::Open);  // «in_» in it: a room
    CHECK(uagfx::sound::roomOf("ra_temple") == uagfx::sound::Room::Town);  // its walls
    for (const char* m : {"tur_dun02", "gld_dun01", "pay_dun01", "comodo"})
        CHECK(uagfx::sound::roomOf(m) == uagfx::sound::Room::Cave);
    CHECK(uagfx::sound::roomOf("arug_cas01") == uagfx::sound::Room::Indoor);
}

// 3.0.27-beta.54 (from Geffen's west shore, TestHD 22.12: the horizon's mountains stretched up as a town is; Aldebaran
// never placed onto mjolnir_12's copy of its gate): the twelve maps of the Mjolnir mountains are fields by another name
TEST(field_maps) {
    for (const char* m : {"prt_fild08", "um_fild04", "mjolnir_01", "mjolnir_12"}) CHECK(uagfx::fieldMap(m));
    for (const char* m : {"prontera", "glast_01", "prt_gld", "alb2trea", "nameless_n", "mjo_dun01", ""})
        CHECK(!uagfx::fieldMap(m));
}

// 3.0.29-beta.65 (the maps under a roof looked at one by one for beta.64's walls and vaults): three dungeons' first
// maps have no roof - Louyang's tomb from without with its river and houses, Kunlun's Arcadia, the volcano's island in
// the sea at Dewata. They had a vault of rock over them and no sky. Their own deeper levels are caves as before
TEST(outdoors_the_dungeons_first_maps_under_the_sky) {
    for (const char* m : {"lou_dun01", "gon_dun03", "dew_dun01"}) {
        CHECK(uagfx::outdoors(m));
        CHECK(!cave_vault::ceilingFor(m, uagfx::outdoors(m)));
        CHECK(uagfx::sound::roomOf(m) == uagfx::sound::Room::Open);
        CHECK(floorShine(m) == 0.0f);
    }
    for (const char* m : {"lou_dun02", "lou_dun03", "gon_dun01", "gon_dun02", "dew_dun02"}) CHECK(!uagfx::outdoors(m));
    CHECK(climate::of("lou_dun01") == climate::of("louyang") && climate::of("gon_dun03") == climate::of("gonryun"));
    CHECK(climate::of("dew_dun01") == climate::Winter::None);
    // the volcano: no bubbles (they rose in its dry cave, taken for the sea's floor), no butterflies over its rock
    CHECK(!living::placeOf("dew_dun02", false, false).underwater && !living::placeOf("dew_dun02", false, false).cave);
    CHECK(!living::placeOf("dew_dun01", true, false).wildlife && living::placeOf("dew_dun01", true, false).flowers < 0);
    CHECK(living::placeOf("gon_dun03", true, false).wildlife && living::placeOf("lou_dun01", true, false).wildlife);
}
