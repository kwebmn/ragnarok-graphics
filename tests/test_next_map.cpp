// 3.0.27-beta.69 (core/next_map): the map the player is likely to go to next, by the ways off this one - its world is
// read before they come there
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/next_map.hpp"
#include "core/settings/catalogue.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using nextmap::Chooser;
using nextmap::Door;

// the field south of Prontera: its gate in the north, two fields, a house's door by the gate
static const std::vector<Door> kDoors = {
    {170, 378, "prontera"}, {20, 200, "prt_fild05"}, {380, 200, "prt_fild06"}, {150, 340, "prt_in"}};

TEST(next_map_the_nearest_door_within_reach) {
    Chooser c;
    CHECK(c.at("prt_fild08", kDoors, 200, 200).empty());               // 178 cells and more to any
    CHECK(c.at("prt_fild08", kDoors, 109, 200) == "prt_fild05");      // 89 cells
    CHECK(Chooser().at("prt_fild08", kDoors, 111, 200).empty());      // 91
    CHECK(Chooser().at("prt_fild08", kDoors, 291, 200) == "prt_fild06");
    // a step aslant takes as long as 1.4 along: 60 and 60 are 84 cells, 66 and 66 more than 90
    CHECK(Chooser().at("prt_fild08", kDoors, 80, 140) == "prt_fild05");
    CHECK(Chooser().at("prt_fild08", kDoors, 86, 134).empty());
    CHECK(Chooser().at("prt_fild08", {}, 109, 200).empty());
}

// the one expected stays until another is clearly nearer: between two doors 60 cells apart no turning to and fro
TEST(next_map_kept_until_another_is_clearly_nearer) {
    const std::vector<Door> two = {{100, 100, "gef_fild00"}, {160, 100, "gef_fild04"}};
    Chooser c;
    CHECK(c.at("geffen", two, 120, 100) == "gef_fild00");
    CHECK(c.at("geffen", two, 131, 100) == "gef_fild00");  // 31 to it, 29 to the other
    CHECK(c.at("geffen", two, 135, 100) == "gef_fild00");  // 35 and 25
    CHECK(c.at("geffen", two, 138, 100) == "gef_fild04");  // 38 and 22
    CHECK(c.at("geffen", two, 129, 100) == "gef_fild04");  // and back likewise
    CHECK(c.at("geffen", two, 125, 100) == "gef_fild04");
    CHECK(c.at("geffen", two, 122, 100) == "gef_fild00");
}

// out of reach of all of them it is kept a little farther, then none is expected
TEST(next_map_kept_a_little_past_the_reach) {
    Chooser c;
    CHECK(c.at("prt_fild08", kDoors, 105, 200) == "prt_fild05");
    CHECK(c.at("prt_fild08", kDoors, 125, 200) == "prt_fild05");  // 105 cells
    CHECK(c.at("prt_fild08", kDoors, 135, 200).empty());          // 115
    CHECK(c.at("prt_fild08", kDoors, 125, 200).empty());
}

// a map under the sky, its neighbours round it, takes seconds to make, a house a moment: the gate before the houses'
// doors on the way to it; a house where nothing else is near
TEST(next_map_the_fields_before_the_houses) {
    Chooser c;
    CHECK(c.at("prt_fild08", kDoors, 151, 330) == "prontera");  // 10 to the house, 56 to the gate
    CHECK(c.at("prt_fild08", kDoors, 150, 275) == "prt_in");    // 65 to the house, 111 to the gate
    CHECK(c.at("prt_fild08", kDoors, 150, 300) == "prontera");  // the gate within reach: 86; the house 40
    CHECK(c.at("prt_fild08", kDoors, 150, 285) == "prontera");  // 101 to the gate, kept: the house 55
    CHECK(c.at("prt_fild08", kDoors, 150, 274) == "prt_in");    // 112 and 66
    // whichever of the two the reference names first
    CHECK(Chooser().at("prt_fild08", {{150, 340, "prt_in"}, {170, 378, "prontera"}}, 151, 330) == "prontera");
}

// come to another map: nothing kept of the last one's, even if that map can be gone to from here too
TEST(next_map_another_map_anew) {
    Chooser c;
    CHECK(c.at("prt_fild08", kDoors, 109, 200) == "prt_fild05");
    const std::vector<Door> beyond = {{260, 200, "prt_fild05"}};
    CHECK(c.at("prt_fild01", beyond, 365, 200).empty());  // 105 to it
    CHECK(c.at("prt_fild01", beyond, 345, 200) == "prt_fild05");
    CHECK(c.at("prt_fild01", beyond, 365, 200) == "prt_fild05");
}

// a tower's stairs and the like lead to the map itself: no next map; doors of no name neither
TEST(next_map_not_the_map_itself) {
    const std::vector<Door> stairs = {{50, 50, "c_tower2"}, {52, 52, ""}, {90, 50, "c_tower3"}};
    Chooser c;
    CHECK(c.at("c_tower2", stairs, 50, 51) == "c_tower3");
    CHECK(Chooser().at("c_tower2", stairs, 5, 51) == "c_tower3");  // 85
    CHECK(Chooser().at("c_tower2", stairs, 0, 60).empty());        // 94: the stairs within reach are none
}

// a wide gate is several doors, a map may be gone to on two sides: the nearest of them counts, for the one kept too
TEST(next_map_several_doors_to_one_map) {
    const std::vector<Door> doors = {
        {10, 100, "yuno_fild01"}, {80, 100, "yuno_fild02"}, {110, 100, "yuno_fild01"}, {112, 101, "yuno_fild01"}};
    Chooser c;
    CHECK(c.at("aldebaran", doors, 20, 100) == "yuno_fild01");
    CHECK(c.at("aldebaran", doors, 100, 100) == "yuno_fild01");  // 10 to its other side, 20 to the other map
    CHECK(c.at("aldebaran", doors, 82, 100) == "yuno_fild02");
}

// 3.0.27-beta.69: no map read ahead on a computer it would slow - and one begun is not given up for the memory it took
// itself: free again, it would be begun again, and so on
TEST(next_map_not_on_every_computer) {
    using nextmap::Machine;
    using nextmap::WhyNot;
    const Machine good{8, 8000, false};
    CHECK(nextmap::whyNot(good, false) == WhyNot::None && nextmap::whyNot(good, true) == WhyNot::None);
    Machine m = good;
    m.threads = 4;
    CHECK(nextmap::whyNot(m, false) == WhyNot::None);
    m.threads = 3;
    CHECK(nextmap::whyNot(m, false) == WhyNot::Threads && nextmap::whyNot(m, true) == WhyNot::Threads);
    m = good, m.battery = true;
    CHECK(nextmap::whyNot(m, false) == WhyNot::Battery && nextmap::whyNot(m, true) == WhyNot::Battery);
    m = good, m.freeMb = 2048;
    CHECK(nextmap::whyNot(m, false) == WhyNot::None);
    m.freeMb = 2047;
    CHECK(nextmap::whyNot(m, false) == WhyNot::Memory && nextmap::whyNot(m, true) == WhyNot::None);
    m.freeMb = 2048 - 720;  // the read's own at its height
    CHECK(nextmap::whyNot(m, true) == WhyNot::None);
    m.freeMb = 767;
    CHECK(nextmap::whyNot(m, true) == WhyNot::Memory);
    // the reason that stays is told before those that pass; each has its word in the log
    m = nextmap::Machine{2, 100, true};
    CHECK(nextmap::whyNot(m, false) == WhyNot::Threads);
    m.threads = 8;
    CHECK(nextmap::whyNot(m, false) == WhyNot::Battery);
    CHECK(std::string(nextmap::word(WhyNot::None)).empty());
    for (const WhyNot w : {WhyNot::Threads, WhyNot::Battery, WhyNot::Memory}) CHECK(*nextmap::word(w) != 0);
}

// 3.0.27-beta.69: [view3d] next_map_ahead - on for everyone, taken at once; a row of the horizon's group in Alt+O that
// says what it needs (the neighbouring maps, Direct3D 12, the 3D view) and when it works
TEST(next_map_ahead_row) {
    const Config c = parseConfig("");
    CHECK(c.effects.nextMapAhead);
    CHECK(!effectsOff().nextMapAhead && !effectsHeld().nextMapAhead);
    const Config off = parseConfig("[view3d]\nnext_map_ahead = 0\n");
    CHECK(!off.effects.nextMapAhead);
    const LiveUpdate u = liveUpdate(c, off);
    CHECK(!u.next.effects.nextMapAhead && u.waiting.empty());
    const settings::catalogue::Row* row = settings::catalogue::find("view3d.next_map_ahead");
    CHECK(row != nullptr);
    if (!row) return;
    bool ring = false, d3d12 = false, view3d = false;
    for (const settings::catalogue::Need& n : row->needs) {
        ring = ring || (n.kind == settings::catalogue::NeedKind::Row && n.key &&
                        std::string(n.key) == "view3d.near_maps");
        d3d12 = d3d12 || n.kind == settings::catalogue::NeedKind::Direct3D12;
        view3d = view3d || n.kind == settings::catalogue::NeedKind::View3d;
    }
    CHECK(ring && d3d12 && view3d);
    CHECK_EQ(settings::catalogue::whyNot(*row, c, true, true, settings::Lang::En),
             std::string("Works near a portal, on mains power, with 2 GB of memory free and a processor of 4 threads "
                         "or more"));
}
