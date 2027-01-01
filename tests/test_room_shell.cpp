// 3.0.29-beta.63 (the owner 31.12: «там в помещениях и данжах не нравится потолок и стены которые дорисуются»): a built
// room's walls and ceiling (core/room_shell). Until now the walls were the map's commonest side picture from the floor
// up - in prt_castle the floor's tile - and the ceiling the shader's even tone
#include "core/room_shell.hpp"

#include <algorithm>

#include "shell_site.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace roomshell;
using shellmesh::kSides;

namespace {

const terrain::Sun kSun;
using Where = roomshell::Site;

struct Room1 {  // a room's place, its pictures
    shellsite::Site site;
    int wall, floor;
    Room1(int w, int h, bool wood, bool mark = false) : site(w, h) {
        wall = site.picture("wall", shellsite::stoneWall(mark));
        floor = site.picture("floor", wood ? shellsite::Paint(shellsite::planks)
                                           : shellsite::Paint(shellsite::flagstones));
    }
    Plan plan(Where where = Where::Houses, const std::vector<uint8_t>& decks = {}) const {
        return roomshell::plan(site.g, site.walk, decks, site.pictures(), where);
    }
    Built build(const Plan& p) const {
        gnd::Ground g = site.g;
        const int white = shellmesh::addWhite(g);
        const terrain::Atlas atlas = terrain::lightmapAtlas(g);
        return roomshell::build(g, p, shellmesh::Lights{atlas, white, kSun, {}});
    }
};

// 6 by 5 cells in a field of 12 by 10, the makers' walls (30 high) on its far side and on its right, nothing on the two
// sides it is looked at from
Room1 openRoom(bool wood, bool mark = false) {
    Room1 r(12, 10, wood, mark);
    r.site.floor(3, 3, 9, 8, 0.0f, r.floor);
    for (int x = 3; x < 9; ++x) r.site.wall(x, 7, 2, 30.0f, r.wall, x & 3);
    for (int y = 3; y < 8; ++y) r.site.wall(8, y, 0, 30.0f, r.wall, y & 3);
    return r;
}

// how much of the upright strip over a cell's side k, from `low` to `high`, the made walls that face the cell cover
float coveredOf(const terrain::Mesh& m, const gnd::Ground& g, int x, int y, int k, float low, float high) {
    const shellmesh::Side& s = kSides[k];
    // the side's middle, in the file's places
    const float cx = (float(x) + 0.5f + 0.5f * float(s.dx) - 0.5f * float(g.width)) * g.zoom;
    const float cz = (float(y) + 0.5f + 0.5f * float(s.dy) - 0.5f * float(g.height)) * g.zoom;
    float all = 0;
    for (const auto& t : shellsite::trianglesOf(m)) {
        if (t.normal[0] * float(-s.dx) + t.normal[2] * float(-s.dy) < 2.9f) continue;  // (three corners' normals)
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (const auto& p : t.at)
            for (size_t q = 0; q < 3; ++q) lo[q] = std::min(lo[q], p[q]), hi[q] = std::max(hi[q], p[q]);
        if (cx < lo[0] - 0.3f || cx > hi[0] + 0.3f || cz < lo[2] - 0.3f || cz > hi[2] + 0.3f) continue;
        const float from = std::max(low, -hi[1]), to = std::min(high, -lo[1]);
        if (to > from) all += (to - from) / 2.0f;  // two triangles a face
    }
    return all / (high - low);
}

}  // namespace

// each side its makers left open gets a wall from the floor to the ceiling, theirs stay as they are; a ceiling lies
// over every cell of the floor and over nothing else
TEST(room_shell_closes_the_sides_left_open) {
    const Room1 r = openRoom(false);
    const Plan p = r.plan();
    CHECK_EQ(p.rooms.size(), size_t(2));
    const Room& room = p.rooms[1];
    CHECK(room.cells == 30 && room.x0 == 3 && room.x1 == 9 && room.y0 == 3 && room.y1 == 8);
    CHECK_EQ(room.wall.texture, r.wall);
    CHECK_EQ(room.top, 30.0f);  // as high as the makers' walls
    CHECK_EQ(p.bare, size_t(0));
    const Built b = r.build(p);
    for (int x = 3; x < 9; ++x) {
        CHECK(std::fabs(coveredOf(b.walls, r.site.g, x, 3, 3, 0.0f, 30.0f) - 1.0f) < 0.01f);  // the near side
        CHECK_EQ(coveredOf(b.walls, r.site.g, x, 7, 2, 0.0f, 30.0f), 0.0f);                   // the makers' own
    }
    for (int y = 3; y < 8; ++y) {
        CHECK(std::fabs(coveredOf(b.walls, r.site.g, 3, y, 1, 0.0f, 30.0f) - 1.0f) < 0.01f);
        CHECK_EQ(coveredOf(b.walls, r.site.g, 8, y, 0, 0.0f, 30.0f), 0.0f);
    }
    CHECK_EQ(b.own, size_t(11));
    CHECK_EQ(b.panels, size_t(30));
    float area = 0;
    for (const auto& t : shellsite::trianglesOf(b.ceilings)) {
        CHECK(shellsite::along(t) > 0.0f);
        if (t.normal[1] > 2.9f && t.at[0][1] == -30.0f) area += shellsite::along(t) / 2.0f;
    }
    CHECK(std::fabs(area - 3000.0f) < 1.0f);  // 30 cells of 10 by 10
    for (const auto& t : shellsite::trianglesOf(b.walls)) CHECK(shellsite::along(t) > 0.0f);
}

// a step in the room lifts its ceiling over the makers' walls: theirs are gone on with up to it, under a cornice
TEST(room_shell_goes_on_over_the_makers_walls) {
    Room1 r = openRoom(false);
    r.site.floor(3, 6, 9, 8, 12.0f, r.floor);
    for (int x = 3; x < 9; ++x) r.site.wall(x, 7, 2, 18.0f, r.wall, x & 3);
    const Plan p = r.plan();
    CHECK_EQ(p.rooms.size(), size_t(2));
    CHECK_EQ(p.rooms[1].high, 12.0f);
    CHECK_EQ(p.rooms[1].top, 40.0f);  // room over the step's head
    const Built b = r.build(p);
    for (int x = 3; x < 9; ++x) {
        CHECK(std::fabs(coveredOf(b.walls, r.site.g, x, 7, 2, 30.0f, 40.0f) - 1.0f) < 0.01f);
        CHECK_EQ(coveredOf(b.walls, r.site.g, x, 7, 2, 12.0f, 30.0f), 0.0f);
    }
    CHECK(b.over >= 6);
    // the step's own side the makers left open: closed in the picture of what lies on it
    CHECK_EQ(b.risers, size_t(6));
    for (int x = 3; x < 9; ++x) CHECK(std::fabs(coveredOf(b.walls, r.site.g, x, 5, 2, 0.0f, 12.0f) - 1.0f) < 0.01f);
}

// however high the wall is, its picture's cornice is drawn under the ceiling and as high as on the makers' walls beside
// it, its plinth on the floor alone; the rest is wall
TEST(room_shell_its_cornice_and_its_plinth) {
    const Room1 r = openRoom(false);
    Plan p = r.plan();
    const Wall& wall = p.rooms[1].wall;
    CHECK(wall.neck >= 0.125f && wall.neck <= 0.25f);
    CHECK(wall.skirt <= 0.875f && wall.skirt >= 0.75f);
    rise(p, 10.0f, {{-5.0f, 0.0f, 3.0f, 94.0f, false, false}});
    CHECK(p.rooms[1].top == 50.0f && wall.tall == 30.0f);
    const Built b = r.build(p);
    // by height: where the picture's cornice (v under the neck) and its plinth (v over the skirt) are drawn
    for (const terrain::Batch& batch : b.walls.batches)
        for (uint32_t i = 0; i < batch.vertexCount; ++i) {
            const terrain::Vertex& v = b.walls.vertices[batch.firstVertex + i];
            const float up = -v.pos[1];
            if (v.uv[1] < wall.neck - 0.01f) CHECK(std::fabs(up - 50.0f) < 0.1f || std::fabs(up - 30.0f) < 0.1f);
            if (v.uv[1] > wall.skirt + 0.01f) CHECK(up < 1.0f);
        }
}

// planks over planks, with beams of the same wood; over stone plaster of the wall's calmest patch
TEST(room_shell_a_ceiling_as_the_floor_is) {
    const Room1 wood = openRoom(true), stone = openRoom(false);
    const Plan a = wood.plan(), b = stone.plan();
    CHECK(a.rooms[1].panel.planks && a.rooms[1].panel.texture == wood.floor);
    CHECK(a.rooms[1].panel.across == 4 && a.rooms[1].panel.cells.size() == 16);
    CHECK(!b.rooms[1].panel.planks && b.rooms[1].panel.texture == stone.wall);
    CHECK(b.rooms[1].panel.drawn < 0.05f);
    // plaster mirrored from cell to cell: no edge of its patch is seen
    const auto& cells = b.rooms[1].panel.cells;
    CHECK(cells[0][2] == cells[1][0] && cells[0][3] == cells[1][1] && cells[0][5] == cells[2][1]);
    // 6 cells long: a beam across its middle, three faces a cell of its 5
    const Built built = wood.build(a);
    CHECK_EQ(built.beams, size_t(15));
    float low = -100.0f;
    for (const terrain::Vertex& v : built.ceilings.vertices) low = std::max(low, v.pos[1]);
    CHECK(std::fabs(low + 27.0f) < 0.01f);  // three under the ceiling
}

// 3.0.29-beta.64: with the eye at the ceiling and over it a beam is gone (own_ground::card::beamDrawn puts its corners
// where they say here): its sides of no height, its foot behind the planks. The walls and the ceiling stay
TEST(room_shell_where_its_beams_are_drawn_to) {
    for (const bool planks : {true, false}) {
        const Room1 r = openRoom(planks);
        const Plan p = r.plan();
        const Built b = r.build(p);
        const float top = p.rooms[1].top;
        for (const terrain::Vertex& v : b.walls.vertices) CHECK(v.plain == v.pos[1]);
        int ceiling = 0, sides = 0, feet = 0;
        for (const terrain::Vertex& v : b.ceilings.vertices) {
            if (v.normal[1] < 0.5f) {
                CHECK(v.plain == -top);
                ++sides;
            } else if (v.pos[1] > -top + 0.5f) {  // hangs under the ceiling
                CHECK(v.plain < -top && v.plain > -top - 0.5f);
                ++feet;
            } else {
                CHECK(v.plain == v.pos[1]);
                ++ceiling;
            }
        }
        CHECK(ceiling == 30 * 4 && sides == 5 * 8 && feet == 5 * 4);
    }
}

// a wall with signs on it reads the same way on all four sides of a room
TEST(room_shell_its_pictures_read_from_left_to_right) {
    Room1 r(12, 10, false, true);
    r.site.floor(3, 3, 9, 8, 0.0f, r.floor);
    for (int x = 3; x < 9; ++x) r.site.wall(x, 7, 2, 30.0f, r.wall, x & 3);
    Plan p = r.plan();
    CHECK(p.rooms[1].wall.joins);
    r.site.wall(3, 3, 2, 0.0f, r.wall);  // (nothing: the floor beside it)
    rise(p, 10.0f, {{-5.0f, 0.0f, 3.0f, 70.0f, false, false}});
    const Built b = r.build(p);
    int ways[4] = {0, 0, 0, 0};
    for (const terrain::Batch& batch : b.walls.batches)
        for (uint32_t i = 0; i + 3 < batch.vertexCount; i += 4) {
            const terrain::Vertex &v = b.walls.vertices[batch.firstVertex + i], &next = (&v)[1];
            // looking at it (along -normal; x to the right, y down, z on), to the right is down x on
            const float right = (next.pos[0] - v.pos[0]) * -v.normal[2] + (next.pos[2] - v.pos[2]) * v.normal[0];
            CHECK((next.uv[0] - v.uv[0]) * right > 0.0f);
            ++ways[v.normal[0] > 0 ? 0 : v.normal[0] < 0 ? 1 : v.normal[2] > 0 ? 2 : 3];
        }
    CHECK(ways[0] > 0 && ways[1] > 0 && ways[2] > 0 && ways[3] > 0);
}

// the ceiling over what stands under it; in a great hall not for one thing of it; where a castle's building stands it
// is a court under the sky
TEST(room_shell_rises_over_what_stands_in_it) {
    const Room1 r = openRoom(false);
    const Plan flat = r.plan();
    Plan p = flat;
    rise(p, 10.0f, {{-5.0f, 0.0f, 3.0f, 44.0f, false, false}, {400.0f, 0.0f, 3.0f, 90.0f, false, false}});
    CHECK_EQ(p.rooms[1].top, 44.5f);
    p = flat;
    rise(p, 10.0f, {{-5.0f, 0.0f, 3.0f, 400.0f, false, false}});
    CHECK_EQ(p.rooms[1].top, 50.0f);  // no higher than the room is wide
    p = flat;
    rise(p, 10.0f, {{-5.0f, 0.0f, 3.0f, 44.0f, false, true}});
    CHECK(p.rooms[1].cells == 0 && p.at(5, 5) == 0);
    CHECK_EQ(p.bare, size_t(30));
    const Built none = r.build(p);
    CHECK(none.walls.chunks.empty() && none.ceilings.chunks.empty());
    p = flat;
    p.rooms[1].cells = 2000;
    rise(p, 10.0f, {{-5.0f, 0.0f, 3.0f, 44.0f, false, false}});
    CHECK_EQ(p.rooms[1].top, 30.0f);
}

// a room or a cave: by how level its floor is, its makers' walls and the rock about in it
TEST(room_shell_which_rooms_are_natural_caves) {
    const auto made = [](float flat, float walled, float steep = 0.0f, float sloped = 0.0f, float drawn = 0.0f) {
        Room r;
        r.flat = flat, r.walled = walled, r.steep = steep, r.sloped = sloped, r.panel.drawn = drawn;
        return r;
    };
    CHECK(natural(made(0.60f, 0.05f), Where::Dungeon) && natural(made(0.90f, 0.09f), Where::Dungeon));
    CHECK(!natural(made(0.97f, 0.05f), Where::Dungeon) && !natural(made(0.60f, 0.76f), Where::Dungeon));
    CHECK(!natural(made(0.80f, 0.05f), Where::Houses) && natural(made(0.60f, 0.05f), Where::Houses));
    // Einbech's mine, the clock tower's cellar: walls in it, and rock all about
    CHECK(natural(made(0.57f, 0.69f, 0.21f, 0.19f), Where::Dungeon));
    CHECK(natural(made(0.88f, 0.49f, 0.34f, 0.33f), Where::Dungeon));
    CHECK(!natural(made(0.57f, 0.69f, 0.21f, 0.19f), Where::Houses));
    // the Kamidal tunnels: a skirt of rock along built walls, level all over
    CHECK(!natural(made(0.98f, 0.85f, 0.20f, 0.70f), Where::Dungeon));
}

// what gets nothing: a castle's great court (the same floor in a house is a hall), a hall whose floor is models high
// over its ground, a floor no wall is known of
TEST(room_shell_what_gets_nothing) {
    Room1 court(84, 60, true);
    court.site.floor(2, 2, 82, 58, 0.0f, court.floor);
    CHECK(court.plan(Where::Houses).known());
    const Plan open = court.plan(Where::Grounds);
    CHECK(!open.known() && open.bare == 80 * 56 && open.caves.empty());
    // where it lies is known all the same
    CHECK(open.regions.size() == open.of.size() && open.regions[size_t(30) * 84 + 40] == 1 && open.regions[0] == 0);
    const Room1 r = openRoom(false);
    const Plan decks = r.plan(Where::Houses, std::vector<uint8_t>(r.site.g.cells.size(), 1));
    CHECK(!decks.known() && decks.bare == 30);
    Room1 bare(12, 10, false);
    bare.site.floor(3, 3, 9, 8, 0.0f, bare.floor);
    CHECK(!bare.plan().known() && bare.plan().bare == 30);
}

// two rooms apart are two, each with its own walls; a block between them is no floor of either
TEST(room_shell_rooms_apart) {
    Room1 r(20, 10, false);
    r.site.floor(2, 3, 8, 8, 0.0f, r.floor);
    r.site.floor(11, 3, 17, 8, 5.0f, r.floor);
    for (int x = 2; x < 8; ++x) r.site.wall(x, 7, 2, 30.0f, r.wall);
    for (int x = 11; x < 17; ++x) r.site.wall(x, 7, 2, 40.0f, r.wall);
    r.site.floor(8, 3, 11, 8, 45.0f, r.floor, false);
    const Plan p = r.plan();
    CHECK_EQ(p.rooms.size(), size_t(3));
    CHECK(p.at(4, 5) != 0 && p.at(13, 5) != 0 && p.at(4, 5) != p.at(13, 5));
    CHECK(p.at(9, 5) == 0);
    CHECK_EQ(p.rooms[size_t(p.at(13, 5))].top, 45.0f);
}
