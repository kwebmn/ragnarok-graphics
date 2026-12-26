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

// 3.0.27-beta.75 (F180; .73 on TestHD 26.12: at the gates one record of a load 174 and 194 ms, nothing in the log to
// tell what stood in it): the longest record apart, by what was noted inside of it alone
TEST(load_parts_the_longest_record_by_its_own_parts) {
    loadparts::Load l;
    l.begin("prontera", 1000.0);
    l.note(Note::Texels, 9.0, 20);  // (noted with the map's name: no record's)
    l.step(Part::Rest, 1010.0);
    l.note(Note::Draws, 4.0, 83);
    l.step(Part::Records, 1015.0);
    l.step(Part::Waiting, 1020.0);
    l.note(Note::Begun, 0.24, 1);
    l.note(Note::LetGo, 0.1, 600);
    l.note(Note::Geometry, 12.4, 1);
    l.note(Note::Texels, 5.0, 3);
    l.note(Note::Texels, 1.0, 1);
    l.note(Note::Looks, 1.5, 1);
    l.note(Note::Draws, 160.0, 84);
    l.note(Note::Room, 30.0, 2);
    l.note(Note::Given, 2.0, 1);
    l.note(Note::Struck, 3.0, 1594);
    l.step(Part::Records, 1214.0);
    l.note(Note::Card, 90.0, 1);  // a picture shown is no record, however long
    l.step(Part::Shown, 1514.0);
    l.note(Note::Draws, 30.0, 83);
    l.step(Part::Records, 1554.0);
    CHECK_EQ(l.longest(), std::string());  // (told when the load is)
    CHECK_EQ(l.end(1560.0),
             std::string("prontera's load on the renderer's thread, 560 ms: 5.0 ms waiting for the game, 239 ms its "
                         "records played (3, at most 194), 300 ms its pictures shown (1), 10 ms the rest (1), 6.0 ms "
                         "the map's first picture; inside of that 15 ms its pictures' texels written (24), 1.5 ms "
                         "their looks taken (1), 0.1 ms the old map let go (600), 90 ms waiting for the card (1), "
                         "30 ms the room for uploads made larger (2)"));
    CHECK_EQ(l.longest(),
             std::string("prontera's load: its longest record 194 ms, begun 20 ms after the map's name - in it 6.0 ms "
                         "its pictures' texels written (4), 1.5 ms their looks taken (1), 0.1 ms the old map let go "
                         "(600), 30 ms the room for uploads made larger (2), 0.2 ms its list begun (1), 12 ms the "
                         "vertices written (1), 160 ms its draws (84), 2.0 ms given to the card (1), 3.0 ms the "
                         "textures let go struck off (1594)"));
}

TEST(load_parts_short_records_need_no_words) {
    loadparts::Load l;
    l.begin("payon", 0.0);
    l.note(Note::Draws, 19.0, 83);
    l.step(Part::Records, 19.9);
    l.end(30.0);
    CHECK_EQ(l.longest(), std::string());
    l.begin("payon", 100.0);
    l.step(Part::Records, 120.0);  // nothing noted in it
    l.end(130.0);
    CHECK_EQ(l.longest(), std::string("payon's load: its longest record 20 ms, begun 0.0 ms after the map's name"));
    l.begin("payon", 200.0);  // the next load's own
    l.end(230.0);
    CHECK_EQ(l.longest(), std::string());
    l.begin("payon", 300.0);
    l.note(Note::Draws, 40.0, 1);
    l.step(Part::Records, 350.0);
    l.begin("geffen", 360.0);  // another map's name before this one was seen
    l.note(Note::Card, 9.0, 1);  // (in the map's first picture)
    l.end(370.0);
    CHECK_EQ(l.longest(), std::string());
    l.begin("payon", 400.0);
    l.step(Part::Records, 420.0);
    l.end(430.0);
    CHECK_EQ(l.longest(), std::string("payon's load: its longest record 20 ms, begun 0.0 ms after the map's name"));
}
