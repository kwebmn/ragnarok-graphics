#include "core/load_pace.hpp"
#include "test.hpp"

using uagfx::loadpace::kApartMs;
using uagfx::loadpace::Pace;

// uaRO.exe asks before it draws a per cent of a map's models: ten pictures a second, the first at once
TEST(load_pace_ten_loading_pictures_a_second) {
    Pace p;
    p.begin();
    int drawn = 0;
    for (int percent = 1; percent <= 100; ++percent)  // a load of half a second, a per cent every 5 ms
        if (p.draws(1000.0 + percent * 5.0)) ++drawn;
    CHECK_EQ(drawn, 5);  // at 5, 105, 205, 305 and 405 ms
    CHECK_EQ(p.left(), 95u);
}

TEST(load_pace_the_first_one_at_once) {
    Pace p;
    p.begin();
    CHECK(p.draws(70.0));  // (a clock may begin near nought)
    CHECK(!p.draws(70.0 + kApartMs - 1.0));
    CHECK(p.draws(70.0 + kApartMs));
    CHECK(!p.draws(70.0 + kApartMs + 1.0));  // from the last one drawn on
    CHECK_EQ(p.left(), 2u);
}

// The map start's first picture, shown before its models are read: the per cents after it no sooner than another one
TEST(load_pace_the_map_starts_own_picture_counts) {
    Pace p;
    p.begin();
    CHECK(p.shows(500.0));
    CHECK(!p.draws(560.0));
    CHECK(p.draws(600.0));
}

// Drawn - then shown, though the present's clock was read a moment before the hook's
TEST(load_pace_what_the_game_drew_is_shown) {
    Pace p;
    p.begin();
    CHECK(p.draws(1000.0));
    CHECK(p.shows(1000.4));
    CHECK(p.draws(1100.0));
    CHECK(p.shows(1099.9));
    CHECK(!p.draws(1150.0));
    CHECK(!p.shows(1150.1));  // (none was drawn: a frame of the game's own, by the time)
}

// Another build of the game, its per cents not asked for: as before, the pictures paced as they are shown
TEST(load_pace_without_the_games_asking) {
    Pace p;
    p.begin();
    int shown = 0;
    for (int percent = 1; percent <= 100; ++percent)
        if (p.shows(1000.0 + percent * 5.0)) ++shown;
    CHECK_EQ(shown, 5);
    CHECK_EQ(p.left(), 0u);  // all of them drawn
}

TEST(load_pace_another_map_begins_anew) {
    Pace p;
    p.begin();
    CHECK(p.draws(1000.0));
    CHECK(!p.draws(1050.0));
    p.begin();
    CHECK_EQ(p.left(), 0u);
    CHECK(p.draws(1060.0));  // its first at once
}

// The game's map starts are counted: another one begun, its first per cent asked before any present was made in it
TEST(load_pace_by_the_games_map_starts) {
    Pace p;
    p.of(3);
    CHECK(p.draws(1000.0));
    p.of(3);  // the same one: nothing changed
    CHECK(!p.draws(1050.0));
    CHECK_EQ(p.left(), 1u);
    p.of(4);
    CHECK_EQ(p.left(), 0u);
    CHECK(p.draws(1060.0));
}

// One let through whose picture never came (a scene the game could not begin) is not owed to another map's
TEST(load_pace_nothing_owed_to_another_map) {
    Pace p;
    p.begin();
    CHECK(p.draws(1000.0));
    p.begin();
    CHECK(p.shows(1010.0));
    CHECK(!p.shows(1020.0));
}

// What the game wrote into its textures meanwhile goes to the renderer in pieces, not with the next picture drawn
TEST(load_pace_the_textures_go_on) {
    CHECK(!uagfx::loadpace::sends(0));
    CHECK(!uagfx::loadpace::sends(uagfx::loadpace::kSentBytes - 1));
    CHECK(uagfx::loadpace::sends(uagfx::loadpace::kSentBytes));
}
