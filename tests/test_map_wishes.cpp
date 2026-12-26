// 3.0.27-beta.77 (core/map_wishes, F185): what of a map's own ground is read by the settings, and which of their
// changes ask for the map shown once more
#include "core/map_wishes.hpp"
#include "test.hpp"

using namespace uagfx;
using mapwishes::groundAgain;
using mapwishes::Kind;
using mapwishes::Part;
using mapwishes::partOf;
using mapwishes::Settings;

namespace {

const Kind kField{true, true}, kFieldInTheGame{true, false}, kHouse{false, true};

// the owner's: «Своя земля» and the neighbours on
Settings whole() {
    Settings s;
    s.ownGround = s.nearRing = true;
    return s;
}

}  // namespace

TEST(map_wishes_what_of_the_ground_is_read) {
    Settings s;
    CHECK(partOf(s, kField) == Part::None && partOf(s, kHouse) == Part::None);
    s.nearRing = true;  // the ring alone: outdoors, where the neighbours can be read
    CHECK(partOf(s, kField) == Part::Ring && partOf(s, kHouse) == Part::None);
    CHECK(partOf(s, kFieldInTheGame) == Part::None);
    s.walls = true;  // the walls alone: under a roof, while the rooms' sides are closed
    CHECK(partOf(s, kField) == Part::Ring && partOf(s, kHouse) == Part::Walls);
    s.roomWalls = false;
    CHECK(partOf(s, kHouse) == Part::None);
    s.ownGround = true;
    CHECK(partOf(s, kField) == Part::Whole && partOf(s, kHouse) == Part::Whole);
    CHECK(partOf(s, kFieldInTheGame) == Part::Whole);
}

TEST(map_wishes_the_neighbours_on_and_off_at_once) {
    Settings off = whole();
    off.nearRing = false;
    CHECK(groundAgain(whole(), off, kField));
    CHECK(groundAgain(off, whole(), kField));
    CHECK(!groundAgain(whole(), whole(), kField));
    CHECK(!groundAgain(whole(), off, kFieldInTheGame) && !groundAgain(whole(), off, kHouse));  // none there
    // «Своя земля» off: read for them, let go without them
    Settings alone = whole();
    alone.ownGround = false;
    Settings none = alone;
    none.nearRing = false;
    CHECK(groundAgain(none, alone, kField) && !groundAgain(alone, none, kField));
}

TEST(map_wishes_the_own_ground_on_and_off) {
    Settings alone = whole();
    alone.ownGround = false;
    CHECK(groundAgain(alone, whole(), kField));  // the whole of it in the ring's place
    CHECK(groundAgain(whole(), alone, kField));  // and the ring alone in its
    CHECK(!groundAgain(whole(), alone, kFieldInTheGame) && !groundAgain(whole(), alone, kHouse));
    Settings walls = alone;
    walls.walls = true;
    CHECK(groundAgain(whole(), walls, kHouse) && groundAgain(walls, whole(), kHouse));
    CHECK(groundAgain(alone, walls, kHouse) && !groundAgain(walls, alone, kHouse));  // the 3D view on, off
    CHECK(!groundAgain(alone, walls, kField) && !groundAgain(walls, alone, kField));
}

TEST(map_wishes_the_rings_own_switches) {
    bool Settings::*const kRing[] = {&Settings::easeSeams, &Settings::realTowns, &Settings::seamsByPortals,
                                     &Settings::farMaps,   &Settings::worldSea,  &Settings::farTextures};
    for (bool Settings::*const f : kRing)
        for (const bool own : {true, false}) {  // with the whole ground or for the ring alone
            Settings was = whole();
            was.ownGround = own;
            Settings now = was;
            now.*f = false;
            CHECK(groundAgain(was, now, kField) && groundAgain(now, was, kField));
            CHECK(!groundAgain(was, now, kFieldInTheGame) && !groundAgain(was, now, kHouse));
            was.nearRing = now.nearRing = false;  // no ring to show it
            CHECK(!groundAgain(was, now, kField) && !groundAgain(now, was, kField));
        }
    Settings was = whole(), now = whole();
    was.farMaps = now.farMaps = now.farTextures = false;  // the next maps not drawn: nor their pictures
    CHECK(!groundAgain(was, now, kField) && !groundAgain(now, was, kField));
}

TEST(map_wishes_the_land_past_the_edges_and_the_rooms) {
    Settings hills = whole(), open = whole();
    hills.outskirtsRelief = false;
    open.roomWalls = false;
    CHECK(groundAgain(whole(), hills, kField) && groundAgain(whole(), hills, kFieldInTheGame));
    CHECK(!groundAgain(whole(), hills, kHouse));
    CHECK(groundAgain(whole(), open, kHouse) && groundAgain(open, whole(), kHouse));
    CHECK(!groundAgain(whole(), open, kField));
    hills.ownGround = hills.nearRing = false;  // nothing of the ground read
    Settings none = hills;
    none.outskirtsRelief = true;
    CHECK(!groundAgain(hills, none, kField) && !groundAgain(none, hills, kField));
}

TEST(map_wishes_the_same_but_for_the_shadows) {
    bool Settings::*const kAll[] = {
        &Settings::ownGround,       &Settings::roomWalls, &Settings::walls,          &Settings::flatWalls,
        &Settings::outskirtsRelief, &Settings::nearRing,  &Settings::easeSeams,      &Settings::realTowns,
        &Settings::seamsByPortals,  &Settings::farMaps,   &Settings::worldSea,       &Settings::farTextures};
    for (bool Settings::*const f : kAll) {
        Settings s = whole();
        s.*f = !(s.*f);
        CHECK(!s.same(whole()) && !whole().same(s) && s.same(s));
    }
    Settings s = whole();
    s.sunShadows = true;
    CHECK(s.same(whole()) && !groundAgain(whole(), s, kField));
}
