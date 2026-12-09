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

// 3.0.25-beta.7 (the owner 9.12 «делай все, все нравится» - the seasons page's 10): spring's blossom by the land - a
// light winter's lands in March and April, a normal one's in April and May, a heavy one's in May; none in the desert,
// the tropics, Niflheim's dead woods
TEST(climate_blossom_by_the_land) {
    using climate::Winter;
    CHECK(climate::bloomIn(Winter::Light, 3) && climate::bloomIn(Winter::Light, 4));
    CHECK(!climate::bloomIn(Winter::Light, 5));
    CHECK(!climate::bloomIn(Winter::Normal, 3) && climate::bloomIn(Winter::Normal, 4));
    CHECK(climate::bloomIn(Winter::Normal, 5) && !climate::bloomIn(Winter::Normal, 6));
    CHECK(!climate::bloomIn(Winter::Heavy, 4) && climate::bloomIn(Winter::Heavy, 5));
    for (int m = 1; m <= 12; ++m) CHECK(!climate::bloomIn(Winter::None, m) && !climate::bloomIn(Winter::Rime, m));
    using trees::Season;
    CHECK(trees::seasonOf("pay_fild01", 3) == Season::Blossom);
    CHECK(trees::seasonOf("prt_fild08", 4) == Season::Blossom);
    CHECK(trees::seasonOf("prt_fild08", 3) == Season::Green);
    CHECK(trees::seasonOf("ra_fild01", 4) == Season::Green);  // the thaw still
    CHECK(trees::seasonOf("ra_fild01", 5) == Season::Blossom);
    CHECK(trees::seasonOf("moc_fild12", 4) == Season::Green);
    CHECK(trees::seasonOf("niflheim", 4) == Season::Green);
    CHECK(trees::seasonOf("prt_fild08", 10) == Season::Autumn);  // autumn's as before
}

// 3.0.25-beta.7 (items 10, 11): the blossom and the bright autumn parts of «Seasons on the map», each its own box
TEST(climate_blossom_and_bright_autumn_shown_by_their_boxes) {
    using trees::Season;
    CHECK(trees::shown(Season::Blossom, "prt_fild08", false, true, true) == Season::Green);
    CHECK(trees::shown(Season::Blossom, "prt_fild08", true, false, true) == Season::Green);
    CHECK(trees::shown(Season::Blossom, "prt_fild08", true, true, false) == Season::Blossom);
    CHECK(trees::shown(Season::Autumn, "prt_fild08", true, true, true) == Season::AutumnFull);
    CHECK(trees::shown(Season::Autumn, "prt_fild08", true, true, false) == Season::Autumn);
    CHECK(trees::shown(Season::Autumn, "prt_fild08", false, true, true) == Season::Autumn);
    CHECK(trees::shown(Season::Rime, "prt_fild08", true) == Season::Rime);  // the winter's as before
}

// 3.0.25-beta.7 (item 11): the bright autumn's grass drier - where the land has an autumn, in its months alone
TEST(climate_bright_autumn_grass_drier) {
    const living::Place field = living::placeOf("prt_fild08", true, true);
    for (int m = 9; m <= 11; ++m) {
        const seasons::Look l = seasons::of("prt_fild08", m, true, field);
        CHECK(seasons::withBrightAutumn(l, m).dry > l.dry + 0.1f);
    }
    const seasons::Look july = seasons::of("prt_fild08", 7, true, field);
    CHECK(seasons::withBrightAutumn(july, 7).dry == july.dry);
    const living::Place sand = living::placeOf("moc_fild12", true, false);
    const seasons::Look desert = seasons::of("moc_fild12", 10, true, sand);
    CHECK(seasons::withBrightAutumn(desert, 10).dry == 0.0f);
    const seasons::Look april = seasons::of("prt_fild08", 4, true, field);
    CHECK(seasons::same(seasons::withBrightAutumn(april, 4), april));
}

// 3.0.25-beta.15 (the owner 10.12, the winter page's 10 «Пайон и Альберта — больше снега в январе?» - «добавить»): a
// light winter's January nearly whole, still under a normal one's; its December and February more than patches; it
// melts first - none in March
TEST(climate_light_winter_more_snow) {
    using climate::Winter;
    CHECK(climate::snowIn(Winter::Light, 1) >= 0.6f);
    CHECK(climate::snowIn(Winter::Light, 1) < climate::snowIn(Winter::Normal, 1));
    CHECK(climate::snowIn(Winter::Light, 12) >= 0.35f);
    CHECK(climate::snowIn(Winter::Light, 2) >= 0.45f);
    CHECK(climate::snowIn(Winter::Light, 2) < climate::snowIn(Winter::Light, 1));
    CHECK(climate::snowIn(Winter::Light, 3) == 0.0f);
    CHECK(climate::snowIn(Winter::Rime, 1) < climate::snowIn(Winter::Light, 12));  // frost, no snow lying
}
