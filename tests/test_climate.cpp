#include "core/climate.hpp"
#include "core/seasons.hpp"
#include "core/trees.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.4 (the owner 9.12 «делай все, все нравится» - the seasons page's climate table)
TEST(climate_by_the_region) {
    using climate::Winter;
    CHECK(climate::of("ra_fild01") == Winter::Heavy);  // Rachel's fields
    CHECK(climate::of("rachel") == Winter::Heavy);
    CHECK(climate::of("moscovia") == Winter::Heavy);
    CHECK(climate::of("mosk_fild01") == Winter::Heavy);
    CHECK(climate::of("prontera") == Winter::Normal);
    CHECK(climate::of("prt_fild08") == Winter::Normal);
    CHECK(climate::of("gef_fild01") == Winter::Normal);
    CHECK(climate::of("yuno_fild01") == Winter::Normal);
    CHECK(climate::of("einbroch") == Winter::Normal);  // the «?» of the table, taken as proposed
    CHECK(climate::of("lighthalzen") == Winter::Normal);
    CHECK(climate::of("payon") == Winter::Light);
    CHECK(climate::of("pay_fild01") == Winter::Light);
    CHECK(climate::of("alberta") == Winter::Light);
    CHECK(climate::of("amatsu") == Winter::Light);
    CHECK(climate::of("louyang") == Winter::Light);
    CHECK(climate::of("gonryun") == Winter::Light);
    CHECK(climate::of("niflheim") == Winter::Rime);
    CHECK(climate::of("gl_church") == Winter::Rime);
    CHECK(climate::of("morocc") == Winter::None);  // the desert
    CHECK(climate::of("moc_fild12") == Winter::None);
    CHECK(climate::of("comodo") == Winter::None);
    CHECK(climate::of("um_fild01") == Winter::None);
    CHECK(climate::of("veins") == Winter::None);
    CHECK(climate::of("malangdo") == Winter::None);
    CHECK(climate::of("jawaii") == Winter::None);
}

TEST(climate_snow_by_the_month) {
    using climate::Winter;
    CHECK(climate::snowIn(Winter::Normal, 7) == 0.0f);
    CHECK(climate::snowIn(Winter::Normal, 1) > climate::snowIn(Winter::Normal, 12));  // January the deepest
    CHECK(climate::snowIn(Winter::Heavy, 1) > climate::snowIn(Winter::Normal, 1));
    CHECK(climate::snowIn(Winter::Light, 1) < climate::snowIn(Winter::Normal, 1));
    CHECK(climate::snowIn(Winter::Rime, 1) < climate::snowIn(Winter::Light, 1));  // frost, no snow lying
    CHECK(climate::snowIn(Winter::Heavy, 11) > 0.0f && climate::snowIn(Winter::Heavy, 3) > 0.0f);  // longer
    CHECK(climate::snowIn(Winter::Normal, 11) == 0.0f && climate::snowIn(Winter::Normal, 4) == 0.0f);
    // 3.0.25-beta.5 (item 5): March's thaw - a little left of February's deepest
    CHECK(climate::snowIn(Winter::Normal, 3) < climate::snowIn(Winter::Normal, 2));
    CHECK(climate::snowIn(Winter::None, 1) == 0.0f);
}

TEST(climate_the_seasons_look) {
    living::Place field;
    // Payon's light winter, Rachel's heavy one, Prontera's between
    CHECK(seasons::of("pay_fild01", 1, true, field).snow < seasons::of("prt_fild08", 1, true, field).snow);
    CHECK(seasons::of("ra_fild01", 1, true, field).snow > seasons::of("prt_fild08", 1, true, field).snow);
    CHECK(seasons::of("ra_fild01", 11, true, field).snow > 0.0f);
    // Einbroch has its winter now; Niflheim a frost - no autumn's grass nor spring's there
    CHECK(seasons::of("einbroch", 1, true, field).snow > 0.3f);
    const seasons::Look nif = seasons::of("niflheim", 1, true, field);
    CHECK(nif.snow > 0.0f && nif.snow < 0.3f && nif.dry == 0.0f);
    CHECK(seasons::of("niflheim", 10, true, field).dry == 0.0f);
    CHECK(seasons::of("comodo", 1, true, field).snow == 0.0f);
}

TEST(climate_winter_crowns_in_rime) {
    using trees::Season;
    // 3.0.25-beta.4: the crowns in rime from December to February wherever the land has a winter, not in Lutie alone
    CHECK(trees::seasonOf("prt_fild08", 12) == Season::Rime);
    CHECK(trees::seasonOf("pay_fild01", 1) == Season::Rime);
    CHECK(trees::seasonOf("gef_fild01", 2) == Season::Rime);
    CHECK(trees::seasonOf("niflheim", 1) == Season::Rime);
    CHECK(trees::seasonOf("ra_fild01", 11) == Season::Rime);  // the heavy winter's longer
    CHECK(trees::seasonOf("ra_fild01", 3) == Season::Rime);
    CHECK(trees::seasonOf("prt_fild08", 3) == Season::Green);
    CHECK(trees::seasonOf("prt_fild08", 11) == Season::Autumn);
    CHECK(trees::seasonOf("moc_fild12", 1) == Season::Green);  // the desert's palms
    CHECK(trees::seasonOf("cmd_fild01", 1) == Season::Green);
    CHECK(trees::seasonOf("xmas", 7) == Season::Rime);  // Lutie all year
    CHECK(trees::seasonOf("einbroch", 10) == Season::Autumn);  // off the evergreen list
}

TEST(climate_winter_rime_shown_with_the_seasons_alone) {
    using trees::Season;
    // 3.0.25-beta.4 (feedback «new looks off by default»): the winter's rime beyond Lutie a part of «Seasons on the
    // map» - the crowns' own box (tree_seasons) is on for most players; Lutie's and autumn's as before
    CHECK(trees::shown(Season::Rime, "prt_fild08", false) == Season::Green);
    CHECK(trees::shown(Season::Rime, "prt_fild08", true) == Season::Rime);
    CHECK(trees::shown(Season::Rime, "xmas_fild01", false) == Season::Rime);
    CHECK(trees::shown(Season::Autumn, "prt_fild08", false) == Season::Autumn);
}
