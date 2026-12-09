#include <cmath>

#include "core/seasons.hpp"
#include "core/trees.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(seasons_by_the_month_and_the_place) {
    living::Place field;
    CHECK(seasons::of("prt_fild08", 1, true, field).snow > 0.5f);
    CHECK(seasons::of("prt_fild08", 10, true, field).dry > 0.3f);  // 2.4: the leaves on the ground are gone
    CHECK(seasons::of("prt_fild08", 4, true, field).lush > 0.5f);
    CHECK(seasons::of("prt_fild08", 7, true, field).snow == 0.0f);
    CHECK(seasons::of("prt_fild08", 1, false, field).snow == 0.0f);  // indoors
    CHECK(seasons::of("cmd_fild01", 1, true, field).snow == 0.0f);   // Comodo: no winter
    living::Place desert;
    desert.sand = true;
    CHECK(seasons::of("moc_fild01", 1, true, desert).snow == 0.0f);
    living::Place lutie;
    lutie.snow = true;
    CHECK(seasons::of("xmas", 7, true, lutie).snow > 0.5f);  // all year
}

TEST(seasons_chosen_like_the_clock) {
    // 2.6.22, [effects] season (the user: «время года по принципу с часами»): the computer's calendar, or a season
    // of the player's choice that stays - its month in the middle of it
    CHECK_EQ(seasons::monthFor(seasons::kSeasonAuto, 10), 10);
    CHECK_EQ(seasons::monthFor(seasons::kSeasonSpring, 10), 4);
    CHECK_EQ(seasons::monthFor(seasons::kSeasonSummer, 10), 7);
    CHECK_EQ(seasons::monthFor(seasons::kSeasonAutumn, 1), 10);
    CHECK_EQ(seasons::monthFor(seasons::kSeasonWinter, 10), 1);
    CHECK_EQ(seasons::monthFor(42, 10), 10);  // none of them: the calendar's
    // winter's month snows on the fields, autumn's is dry, spring's lush, summer's as the game
    const living::Place field = living::placeOf("prt_fild08", true, false);
    CHECK(seasons::of("prt_fild08", seasons::monthFor(seasons::kSeasonWinter, 10), true, field).snow > 0.5f);
    CHECK(seasons::of("prt_fild08", seasons::monthFor(seasons::kSeasonSpring, 10), true, field).lush > 0.5f);
    const seasons::Look summer = seasons::of("prt_fild08", seasons::monthFor(seasons::kSeasonSummer, 10), true, field);
    CHECK(summer.snow == 0.0f && summer.dry == 0.0f && summer.lush == 0.0f);
}

TEST(seasons_change_the_creatures_place_in_autumn_alone) {
    // 2.7.5: another season chosen made the map's creatures anew every time (the butterflies came again); the place
    // differs only by autumn's leaves - the same place, the same creatures
    const living::Place summer = living::placeOf("prt_fild08", true, false);
    const living::Place autumn = living::placeOf("prt_fild08", true, true);
    CHECK(summer == living::placeOf("prt_fild08", true, false));
    CHECK(!(summer == autumn));
    CHECK(!(summer == living::placeOf("moc_fild12", true, false)));
}

TEST(seasons_no_insects_while_snow_lies) {
    // 2.7.5 (the tester: «бабочки зимой?»): butterflies, dragonflies and the night's fireflies keep away while the
    // season's snow lies on the map; the birds stay
    const living::Place field = living::placeOf("prt_fild08", true, false);
    CHECK(field.insects && field.wildlife);
    const living::Place winter = seasons::withYear(field, seasons::of("prt_fild08", 1, true, field));
    CHECK(!winter.insects && winter.wildlife);
    CHECK(seasons::withYear(field, seasons::of("prt_fild08", 7, true, field)).insects);
    CHECK(!living::placeOf("xmas", true, false).insects);  // Lutie's snow all year: none, as before
    // and no flowers in the grass under the snow (R-NV24QA: yellow and violet among the white)
    CHECK(field.flowers >= 0 && winter.flowers < 0);
    CHECK(seasons::withYear(field, seasons::of("prt_fild08", 7, true, field)).flowers == field.flowers);
}

TEST(seasons_leaves_fall_as_the_crowns_show) {
    // 3.0.25-beta.13 (the owner 9.12 «а чего сакура в пронте постоянно летает даже зимой?»): what falls from the
    // crowns ([effects] leaf_fall) follows the crowns shown - nothing from the winter's rime, sakura petals from the
    // spring's blossom, the rest as the place has it
    const living::Place town = living::placeOf("prontera", true, false);
    CHECK_EQ(town.leaves, 0);
    CHECK_EQ(seasons::withTrees(town, trees::Season::Rime).leaves, -1);
    CHECK_EQ(seasons::withTrees(town, trees::Season::Blossom).leaves, 2);
    CHECK_EQ(seasons::withTrees(town, trees::Season::Green).leaves, 0);
    const living::Place autumn = living::placeOf("prontera", true, true);
    CHECK_EQ(seasons::withTrees(autumn, trees::Season::AutumnFull).leaves, 1);
    CHECK_EQ(seasons::withTrees(living::placeOf("amatsu", true, false), trees::Season::Green).leaves, 2);
}

// 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 3): the year changing in sight - the snow lies down and melts by a
// whole step in the fade's seconds; 0 - at once
TEST(seasons_change_little_by_little) {
    seasons::Look autumn, winter;
    autumn.dry = 0.35f;
    winter.snow = 0.7f, winter.dry = 0.3f;
    seasons::Look shown = seasons::ease(autumn, winter, 5.0f, 20.0f);
    CHECK(std::fabs(shown.snow - 0.25f) < 1e-5f && std::fabs(shown.dry - 0.3f) < 1e-5f);
    shown = seasons::ease(shown, winter, 5.0f, 20.0f);
    CHECK(std::fabs(shown.snow - 0.5f) < 1e-5f);
    shown = seasons::ease(shown, winter, 5.0f, 20.0f);
    CHECK(seasons::same(shown, winter));  // never past it
    shown = seasons::ease(shown, autumn, 2.0f, 20.0f);  // melting the same way
    CHECK(std::fabs(shown.snow - 0.6f) < 1e-5f);
    CHECK(seasons::same(seasons::ease(autumn, winter, 0.016f, 0.0f), winter));  // 0: at once
}

// 3.0.25-beta.7 (the seasons page's 28): how white the map's picture is drawn - the snow lying that month; none where
// the picture is painted snowy already (Lutie), under a roof, in the desert
TEST(seasons_picture_snow_by_the_month_and_the_map) {
    CHECK(seasons::pictureSnow("prt_fild08", 1) > 0.5f);
    CHECK(seasons::pictureSnow("prt_fild08", 7) == 0.0f);
    CHECK(seasons::pictureSnow("ra_fild01", 12) >= seasons::pictureSnow("prt_fild08", 12));
    CHECK(seasons::pictureSnow("xmas_fild01", 1) == 0.0f);
    CHECK(seasons::pictureSnow("xmas", 7) == 0.0f);
    CHECK(seasons::pictureSnow("moc_fild12", 1) == 0.0f);
    CHECK(seasons::pictureSnow("prt_in", 1) == 0.0f);
    CHECK(seasons::pictureSnow("pay_dun00", 1) == 0.0f);
}

// 3.0.25-beta.9 (the desktop check 9.12: «weather: pollen over prontera» in January, the snow lying): no pollen in the
// air while the snow lies on the ground as drawn ([effects] seasons, season_snow); without it the ground is green and
// the pollen as before
TEST(seasons_no_pollen_in_the_snow) {
    seasons::Look winter;
    winter.snow = 0.45f;
    CHECK(!seasons::pollenIn(winter, true));
    CHECK(seasons::pollenIn(winter, false));
    CHECK(seasons::pollenIn(seasons::Look{}, true));
    seasons::Look thaw;
    thaw.snow = 0.05f;  // the last of it melting: still none
    CHECK(!seasons::pollenIn(thaw, true));
}

// 3.0.25-beta.15 (the owner 10.12, the winter page's 6 «сразу»): Lutie's winter light - the shades a little lilac, the
// light a little brighter and cooler - by the snow lying, whole from 0.6 of it
TEST(seasons_winter_light_by_the_snow_lying) {
    CHECK(seasons::winterLightOf(0.0f) == 0.0f);
    CHECK(seasons::winterLightOf(-0.2f) == 0.0f);
    CHECK(seasons::winterLightOf(0.6f) == 1.0f);
    CHECK(seasons::winterLightOf(0.9f) == 1.0f);
    const float patches = seasons::winterLightOf(0.3f);
    CHECK(patches > 0.4f && patches < 0.6f);
}

// 3.0.25-beta.16 (the desktop check of .15 10.12: Geffen's snow bluer than Lutie's own - the region's violet, the
// winter's cool look and its lilac light one over another): the winter's colours give way where the region's own look
// is cold already - whole in a warm or plain region, none from a tenth bluer than red (Lutie, Niflheim)
TEST(seasons_winter_colours_give_way_to_a_cold_region) {
    const float plain[3] = {1.0f, 1.0f, 1.0f}, prontera[3] = {1.02f, 1.0f, 0.98f}, lutie[3] = {0.96f, 1.0f, 1.06f};
    const float geffen[3] = {0.97f, 0.98f, 1.05f}, alberta[3] = {0.98f, 1.01f, 1.03f};
    CHECK(seasons::winterRoomOf(plain) == 1.0f);
    CHECK(seasons::winterRoomOf(prontera) == 1.0f);
    CHECK(seasons::winterRoomOf(lutie) == 0.0f);
    const float g = seasons::winterRoomOf(geffen), a = seasons::winterRoomOf(alberta);
    CHECK(g > 0.1f && g < 0.3f);
    CHECK(a > 0.4f && a < 0.6f);
    // the lilac light and the cool look by it
    CHECK(seasons::winterLightOf(0.9f, 0.0f) == 0.0f);
    CHECK(seasons::winterLightOf(0.9f, 0.25f) == 0.25f);
    CHECK(seasons::winterLightOf(0.9f) == 1.0f);
    const seasons::Cool none = seasons::coolOf(0.9f, 0.0f);
    CHECK(none.tint[0] == 1.0f && none.tint[1] == 1.0f && none.tint[2] == 1.0f && none.saturation == 1.0f);
    CHECK(seasons::coolOf(0.9f, 0.5f).tint[2] < seasons::coolOf(0.9f).tint[2]);
    CHECK(seasons::coolOf(0.9f, 0.5f).tint[2] > 1.0f);
}
