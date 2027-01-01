// 3.0.29-beta.63 (the owner 31.12: «там в помещениях и данжах не нравится потолок и стены которые дорисуются, надо
// сделать чтобы это нормально смотрелось»): which maps get walls, ceilings and roofs of ours, and the one mesh of them
#include "core/shells.hpp"

#include <algorithm>

#include "core/cave_vault.hpp"
#include "shell_site.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace shells;

namespace {

const terrain::Sun kSun;

// two rooms of a house: 6 by 5 cells, the makers' walls on their far sides
struct House {
    shellsite::Site site{24, 12};
    int wall, floor;
    House() {
        wall = site.picture("wall", shellsite::stoneWall());
        floor = site.picture("floor", shellsite::planks);
        for (const int x0 : {2, 14}) {
            site.floor(x0, 3, x0 + 6, 8, 0.0f, floor);
            for (int x = x0; x < x0 + 6; ++x) site.wall(x, 7, 2, 30.0f, wall, x & 3);
        }
    }
    Shells plan(const char* map) const { return shells::plan(site.g, map, site.gat(), site.pictures()); }
    Built build(const Shells& s) const {
        gnd::Ground g = site.g;
        const int white = shellmesh::addWhite(g);
        const terrain::Atlas atlas = terrain::lightmapAtlas(g);
        return shells::build(g, s, 9, shellmesh::Lights{atlas, white, kSun, {}});
    }
};

rsm::Model boxOf(float half, float tall) {
    rsm::Model m;
    const std::array<std::array<float, 3>, 4> c{
        {{-half, 0, -half}, {half, 0, half}, {half, -tall, half}, {-half, -tall, -half}}};
    for (const auto& k : {std::array<size_t, 3>{0, 1, 2}, std::array<size_t, 3>{0, 2, 3}}) {
        rsm::Face f{};
        for (size_t i = 0; i < 3; ++i)
            for (size_t q = 0; q < 3; ++q) f.pos[i][q] = c[k[i]][q];
        m.faces.push_back(f);
    }
    return m;
}

}  // namespace

TEST(shells_which_maps_get_them) {
    for (const char* map : {"", "prontera", "prt_fild08", "comodo", "pvp_y_1-2", "turbo_e_8", "alde_tt02", "gl_chyard"})
        CHECK(kindOf(map) == Kind::None);
    for (const char* map : {"prt_in", "PRT_IN", "moc_pryd03", "pay_dun00", "gl_church", "c_tower1", "abbey02",
                            "juperos_01", "kh_kiehl01", "thor_v01", "job_thief1", "in_sphinx1"})
        CHECK(kindOf(map) == Kind::Whole);
    // the castles, arenas and job tests: built rooms alone
    for (const char* map : {"aldeg_cas01", "payg_cas02", "arena_room", "pvp_y_room", "sec_pri"})
        CHECK(kindOf(map) == Kind::Rooms);
    // every map with a ceiling or a vault of the shader's has its whole shell
    for (const char* map : {"payon_in01", "yuno_in02", "iz_dun00", "anthell01", "gef_dun01"}) {
        CHECK(cave_vault::forMap(map) || cave_vault::ceilingFor(map, false));
        CHECK(kindOf(map) == Kind::Whole);
    }
}

TEST(shells_a_house_closed_all_over) {
    const House h;
    Shells s = h.plan("prt_in");
    CHECK(s.rooms.known() && !s.cave.known() && !s.open);
    raise(s, 10.0f, {});
    const Built b = h.build(s);
    CHECK(b.parts.closed);
    CHECK(b.faces > 0);
    // walls, ceilings, roofs: the chunks in this order, each by its own switch
    CHECK(b.parts.ceilings > 0 && b.parts.ceilings < b.mesh.chunks.size());
    CHECK_EQ(b.parts.roofs, b.mesh.chunks.size());
    for (size_t i = 0; i < b.mesh.chunks.size(); ++i) {
        const terrain::Chunk& c = b.mesh.chunks[i];
        for (uint32_t k = 0; k < c.batchCount; ++k) {
            const terrain::Batch& batch = b.mesh.batches[c.firstBatch + k];
            for (uint32_t v = 0; v < batch.vertexCount; ++v)
                CHECK_EQ(b.mesh.vertices[batch.firstVertex + v].normal[1] != 0.0f || i >= b.parts.ceilings,
                         i >= b.parts.ceilings);
        }
        CHECK(b.parts.shown(i, 0, true, true));
        CHECK_EQ(b.parts.shown(i, 0, false, true), i < b.parts.ceilings);
        CHECK_EQ(b.parts.shown(i, 0, true, false), true);
    }
}

// two rooms and a cave, a court beside them: what is drawn from each, whether anything is open overhead there
TEST(shells_what_is_shown_from_where) {
    using Has = Parts::Has;
    Parts p;
    p.ceilings = 2, p.roofs = 4, p.all = 5;  // the walls of 1 and of 2, their ceilings, the cave's roof
    p.rooms = {1, 2, 1, 2};
    p.has = {Has::Nothing, Has::Shell, Has::Shell, Has::Roof, Has::Nothing};
    const auto from = [&](int room, bool ceiling = true, bool vault = true) {
        std::string s;
        for (size_t k = 0; k < p.all; ++k) s += p.shown(k, room, ceiling, vault) ? '1' : '0';
        return s;
    };
    CHECK_EQ(from(0), std::string("11111"));  // not known, or all the rooms wanted
    CHECK_EQ(from(0, false), std::string("11001"));
    CHECK_EQ(from(0, true, false), std::string("11110"));
    CHECK_EQ(from(1), std::string("10100"));
    CHECK_EQ(from(2), std::string("01010"));
    CHECK_EQ(from(2, false), std::string("01000"));
    CHECK_EQ(from(3), std::string("00001"));  // the cave
    CHECK_EQ(from(3, true, false), std::string("00000"));
    CHECK_EQ(from(4), std::string("00000"));  // the court
    CHECK_EQ(from(77), std::string("00000"));
    // the other rooms left out of it
    using Alone = Parts::Alone;
    CHECK(p.alone(1, 4) == Alone::Yes && p.alone(1, 1) == Alone::No);
    CHECK(p.alone(3, 4) == Alone::No && p.alone(4, 4) == Alone::AsBefore && p.alone(0, 4) == Alone::AsBefore);
    // in a room with its own ceiling the rest of the map may well be open
    CHECK(p.roofed(1, true, false) && !p.roofed(1, false, true));
    CHECK(p.roofed(3, false, true) && !p.roofed(3, true, false));
    CHECK(!p.roofed(4, true, true) && !p.roofed(0, true, true));
    p.closed = true;
    CHECK(p.roofed(0, true, true) && !p.roofed(0, false, true) && !p.roofed(0, true, false));
    CHECK(!p.roofed(4, true, true));
    p.roofs = p.all = 4;  // no caves: their switch changes nothing
    CHECK(p.roofed(0, true, false));
    p.ceilings = 0, p.roofs = 0, p.all = 1;  // a cave alone
    CHECK(p.roofed(0, false, true) && !p.roofed(0, true, false));
}

// the two rooms of the house by their numbers on the map, and everything round each its own
TEST(shells_know_the_rooms_apart) {
    const House h;
    Shells s = h.plan("prt_in");
    raise(s, 10.0f, {});
    const Built b = h.build(s);
    CHECK_EQ(b.rooms.count, 2);
    const int left = rooms::roomAt(b.rooms, -95.0f, -5.0f), right = rooms::roomAt(b.rooms, 45.0f, -5.0f);
    CHECK(left > 0 && right > 0 && left != right);
    CHECK_EQ(rooms::roomAt(b.rooms, -35.0f, -5.0f), left);  // the void beside the left one
    CHECK_EQ(rooms::roomAt(b.rooms, 115.0f, 55.0f), right);
    CHECK(b.parts.of(left) == Parts::Has::Shell && b.parts.of(right) == Parts::Has::Shell);
    CHECK_EQ(b.parts.rooms.size(), b.parts.roofs);
    for (const int room : {left, right}) {
        size_t walls = 0, ceilings = 0;
        for (size_t i = 0; i < b.mesh.chunks.size(); ++i) {
            if (!b.parts.shown(i, room, true, true)) continue;
            (i < b.parts.ceilings ? walls : ceilings) += 1;
            // nothing of it lies past the middle between them
            CHECK(room == left ? b.mesh.chunks[i].hi[0] < 0.0f : b.mesh.chunks[i].lo[0] > 0.0f);
        }
        CHECK(walls > 0 && ceilings > 0);
    }
}

// a castle's building in one of them: that one is a court under the sky - and the shader's ceiling must stay over the
// rest
TEST(shells_a_court_leaves_the_map_open) {
    const House h;
    Shells s = h.plan("aldeg_cas01");
    CHECK(s.rooms.known());
    raise(s, 10.0f, {{-70.0f, -5.0f, 5.0f, 60.0f, false, true}});
    CHECK(!s.open);  // 30 cells: no more than an alcove's
    const Built b = h.build(s);
    CHECK(b.parts.closed);
    // the court is known as a place of its own still - with nothing of ours over it
    const int court = rooms::roomAt(b.rooms, -95.0f, -5.0f), hall = rooms::roomAt(b.rooms, 45.0f, -5.0f);
    CHECK(court > 0 && hall > 0 && court != hall);
    CHECK(b.parts.of(court) == Parts::Has::Nothing && b.parts.of(hall) == Parts::Has::Shell);
    CHECK(!b.parts.roofed(court, true, true) && b.parts.roofed(hall, true, true));
    Shells two = h.plan("aldeg_cas01");
    raise(two, 10.0f, {{-70.0f, -5.0f, 5.0f, 60.0f, false, true}, {50.0f, -5.0f, 5.0f, 60.0f, false, true}});
    CHECK(two.open);
    const Built none = h.build(two);
    CHECK(!none.parts.closed && none.mesh.chunks.empty());
}

// 3.0.29-beta.64: a court no rule tells - a lawn with trees in a Payon castle, its buildings models of another folder -
// is known by its place; the halls about it keep theirs, and the map is not closed all over
TEST(shells_a_court_known_by_its_place) {
    shellsite::Site site(40, 140);
    const int wall = site.picture("wall", shellsite::stoneWall()), floor = site.picture("floor", shellsite::planks);
    for (const int y0 : {20, 130}) {
        site.floor(18, y0, 30, y0 + 8, 0.0f, floor);
        for (int x = 18; x < 30; ++x) site.wall(x, y0 + 7, 2, 30.0f, wall, x & 3);
    }
    for (const char* map : {"payg_cas02", "PayG_Cas02", "payg_cas01"}) {
        Shells s = shells::plan(site.g, map, site.gat(), site.pictures());
        raise(s, 10.0f, {});
        const bool court = std::string(map) != "payg_cas01";
        CHECK(s.rooms.at(24, 24) != 0);
        CHECK((s.rooms.at(24, 135) == 0) == court);
        CHECK(s.open == court);
    }
}

// a model as it stands: by its faces' own places, its file's folder telling the castles' buildings from their railings
TEST(shells_what_stands_in_a_room) {
    rsw::Model at;
    at.pos[0] = 30.0f, at.pos[1] = -10.0f, at.pos[2] = -20.0f;
    at.scale[0] = at.scale[1] = at.scale[2] = 2.0f;
    at.file = "x\\y.rsm";
    const rsm::Model box = boxOf(5.0f, 40.0f);
    const shellmesh::Thing t = thingOf(at, box, false);
    CHECK(std::fabs(t.x - 30.0f) < 0.01f && std::fabs(t.z + 20.0f) < 0.01f);
    CHECK(std::fabs(t.radius - 10.0f) < 0.01f && std::fabs(t.top - 90.0f) < 0.01f);
    CHECK(!t.holds && !t.outer);
    at.file = "\xB1\xE6\xB5\xE5\xC0\xFC\\\xB0\xC7\xB9\xB0" "1.rsm";  // 길드전\건물1
    CHECK(thingOf(at, box, false).outer);
    at.file = "\xB1\xE6\xB5\xE5\xC0\xFC\\\xB3\xAD\xB0\xA3.rsm";  // 길드전\난간: a railing
    CHECK(!thingOf(at, box, false).outer);
    CHECK_EQ(thingOf(at, rsm::Model{}, false).top, shellmesh::Thing{}.top);
}
