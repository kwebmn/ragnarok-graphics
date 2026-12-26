#include <string>

#include "core/load_parts.hpp"
#include "test.hpp"

using namespace uagfx;
using loadparts::Note;
using loadparts::Part;

// 3.0.27-beta.72 (F176)
TEST(load_parts_a_load_told_by_what_its_time_went_to) {
    loadparts::Load l;
    l.begin("prt_fild08", 1000.0);
    CHECK(l.going());
    l.step(Part::Rest, 1000.2);  // the map's name itself taken in
    l.step(Part::Waiting, 1011.8);
    l.step(Part::Textures, 1012.3);
    l.step(Part::Textures, 1013.0);
    l.step(Part::Records, 1043.4);
    l.step(Part::Records, 1063.4);
    l.step(Part::Waiting, 1064.4);
    l.step(Part::Shown, 1067.4);
    l.step(Part::World, 1069.4);
    l.note(Note::Texels, 12.4, 300);
    l.note(Note::LetGo, 40.2, 500);
    l.note(Note::LetGo, 20.0, 12);
    l.note(Note::Card, 1.4, 1);
    CHECK_EQ(l.end(1142.0),
             std::string("prt_fild08's load on the renderer's thread, 142 ms: 13 ms waiting for the game, 1.2 ms its "
                         "textures made (2, at most 0.7), 50 ms its records played (2, at most 30), 3.0 ms its "
                         "pictures shown (1), 2.0 ms the new world put up (1), 0.2 ms the rest (1), 73 ms the map's "
                         "first picture; inside of that 12 ms its pictures' texels written (300), 60 ms the old map "
                         "let go (512), 1.4 ms waiting for the card (1)"));
    CHECK(!l.going());
}

TEST(load_parts_all_of_its_time_is_told) {
    loadparts::Load l;
    l.begin("payon", 0.0);
    const Part all[] = {Part::Waiting, Part::Textures, Part::Records, Part::Shown, Part::World, Part::Rest};
    double now = 0.0;
    for (int k = 0; k < 6; ++k) l.step(all[k], now += 10.0 * (k + 1));
    l.note(Note::Looks, 1.0, 1);
    l.note(Note::Taken, 2.0, 1);
    CHECK_EQ(l.end(now + 90.0),
             std::string("payon's load on the renderer's thread, 300 ms: 10 ms waiting for the game, 20 ms its "
                         "textures made (1), 30 ms its records played (1), 40 ms its pictures shown (1), 50 ms the "
                         "new world put up (1), 60 ms the rest (1), 90 ms the map's first picture; inside of that "
                         "1.0 ms their looks taken (1), 2.0 ms the new world taken over (1)"));
}

TEST(load_parts_nothing_counted_between_loads) {
    loadparts::Load l;
    l.step(Part::Textures, 100.0);
    l.note(Note::LetGo, 100.0, 3);
    CHECK(!l.going());
    CHECK_EQ(l.end(150.0), std::string());
    l.begin("payon", 200.0);
    const std::string bare = l.end(210.0);
    CHECK_EQ(bare, std::string("payon's load on the renderer's thread, 10 ms: 10 ms the map's first picture"));
    l.step(Part::Textures, 300.0);  // the map is shown: its new sprites are no load's
    l.note(Note::LetGo, 100.0, 3);
    CHECK_EQ(l.end(400.0), std::string());
    l.begin("payon", 500.0);
    CHECK_EQ(l.end(510.0), bare);
}

TEST(load_parts_another_name_begins_anew) {
    loadparts::Load l;
    l.begin("payon", 0.0);
    l.step(Part::Records, 5.0);
    l.note(Note::Card, 5.0, 1);
    l.begin("", 10.0);  // back at the login: no map
    CHECK(!l.going());
    CHECK_EQ(l.end(20.0), std::string());
    l.begin("payon", 20.0);
    l.step(Part::Records, 25.0);
    l.note(Note::Card, 5.0, 1);
    l.begin("geffen", 30.0);
    CHECK_EQ(l.end(42.0), std::string("geffen's load on the renderer's thread, 12 ms: 12 ms the map's first picture"));
}
