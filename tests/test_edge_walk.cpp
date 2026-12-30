#include "core/edge_walk.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/catalogue.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using C = walkpath::Cell;

// 3.0.27-beta.16 (RO Classic+ idea 22: «щелчок за краем — к выходу, потом дальше в ту же точку»): the mouse's ray past
// the map's edge cut at the character's height - the cell there (the game's cells, as its pick counts them)
TEST(edge_walk_the_cell_past_the_edge_by_the_ray) {
    // a 100 x 80 map of 10-unit cells, centred: cell x spans (x - 50) * 10 .. one cell on, cell y (x - 40) * 10
    const float east[6] = {0.0f, -300.0f, 5.0f, 1.0f, 0.5f, 0.0f};  // down 0.5 a unit east: the feet at 600 east
    int x = 0, y = 0;
    CHECK(edgewalk::pastEdge(east, 100, 80, 10.0f, 0.0f, x, y));
    CHECK_EQ(x, 110);
    CHECK_EQ(y, 40);
    const float onMap[6] = {0.0f, -300.0f, 5.0f, 0.5f, 1.0f, 0.0f};  // the feet 150 east: cell 65, the game's own
    CHECK(!edgewalk::pastEdge(onMap, 100, 80, 10.0f, 0.0f, x, y));
    const float up[6] = {0.0f, -300.0f, 5.0f, 1.0f, -0.5f, 0.0f};  // up, never down to the feet
    CHECK(!edgewalk::pastEdge(up, 100, 80, 10.0f, 0.0f, x, y));
    const float flat[6] = {0.0f, -300.0f, 5.0f, 1.0f, 0.0f, 0.0f};
    CHECK(!edgewalk::pastEdge(flat, 100, 80, 10.0f, 0.0f, x, y));
    const float far[6] = {0.0f, -300.0f, 5.0f, 1.0f, 0.05f, 0.0f};  // 600 cells east: farther than any next map
    CHECK(!edgewalk::pastEdge(far, 100, 80, 10.0f, 0.0f, x, y));
    const float west[6] = {-450.0f, -100.0f, 5.0f, -1.0f, 1.0f, 0.0f};  // the feet at -550: cell -5
    CHECK(edgewalk::pastEdge(west, 100, 80, 10.0f, 0.0f, x, y));
    CHECK_EQ(x, -5);
    const float north[6] = {0.0f, -200.0f, 300.0f, 0.0f, 1.0f, 1.0f};  // the feet at z 500: cell 50 + 40 = 90
    CHECK(edgewalk::pastEdge(north, 100, 80, 10.0f, 0.0f, x, y));
    CHECK_EQ(x, 50);
    CHECK_EQ(y, 90);
    CHECK(!edgewalk::pastEdge(east, 0, 80, 10.0f, 0.0f, x, y));  // no ground known
}

// The cut's height: the map's own at its cell nearest the foot - the middle of that cell in the world's places
TEST(edge_walk_the_map_cell_nearest_a_cell_past_the_edge) {
    float x = 0.0f, z = 0.0f;
    edgewalk::placeOf(100, 80, 10.0f, 110, 40, x, z);  // past the east edge: its last column
    CHECK(std::fabs(x - 495.0f) < 1e-3f);
    CHECK(std::fabs(z - 5.0f) < 1e-3f);
    edgewalk::placeOf(100, 80, 10.0f, -5, -9, x, z);  // past the south-west corner: the corner cell
    CHECK(std::fabs(x + 495.0f) < 1e-3f);
    CHECK(std::fabs(z + 395.0f) < 1e-3f);
    edgewalk::placeOf(101, 80, 10.0f, 0, 79, x, z);  // an odd width: cell x from (x - 50) * size
    CHECK(std::fabs(x + 495.0f) < 1e-3f);
    CHECK(std::fabs(z - 395.0f) < 1e-3f);
}

// Which edge a cell off the map lies past: the axis it is farther out on
TEST(edge_walk_the_side_a_cell_lies_past) {
    CHECK(edgewalk::sideOf(110, 40, 100, 80) == edgewalk::Side::East);
    CHECK(edgewalk::sideOf(-3, 40, 100, 80) == edgewalk::Side::West);
    CHECK(edgewalk::sideOf(50, 85, 100, 80) == edgewalk::Side::North);
    CHECK(edgewalk::sideOf(50, -1, 100, 80) == edgewalk::Side::South);
    CHECK(edgewalk::sideOf(50, 40, 100, 80) == edgewalk::Side::None);
    CHECK(edgewalk::sideOf(103, 95, 100, 80) == edgewalk::Side::North);  // 4 east, 16 north
    CHECK(edgewalk::sideOf(120, -2, 100, 80) == edgewalk::Side::East);   // 21 east, 2 south
}

// The warp toward it: of the map's warps to another map near that side's edge (within kExitReach; the fields' exits
// stand up to 35 cells in) whose landing lies by the next map's facing edge (within kLandingReach - a dungeon's or a
// house's door lands deep inside: no way across the edge), the one nearest the cell along the edge and the edge
// itself; the character's part of the map alone when told; past a corner the other side's when that one has none
TEST(edge_walk_the_exit_toward_the_click) {
    const std::vector<refindex::Warp> warps = {
        {290, 60, "east_a", 5, 30},  {280, 180, "east_b", 30, 100}, {150, 230, "north", 140, 5},
        {270, 120, "dungeon", 120, 130},  // 29 cells in, but it lands in the middle of its map
        {200, 120, "barn", 1, 1},         // 99 cells in: no exit of the east edge
        {297, 150, "here", 3, 3},         // to this map itself
    };
    const auto sizes = [](const std::string& map, int& w, int& h) {
        if (map == "unknown") return false;
        w = map == "dungeon" ? 250 : 200;
        h = 200;
        return true;
    };
    auto e = edgewalk::exitToward(warps, "here", 300, 240, 310, 150, {}, sizes);
    CHECK(e && e->warp.dest == "east_b" && e->side == edgewalk::Side::East);
    e = edgewalk::exitToward(warps, "here", 300, 240, 304, 70, {}, sizes);
    CHECK(e && e->warp.dest == "east_a");
    e = edgewalk::exitToward(warps, "here", 300, 240, 120, 250, {}, sizes);
    CHECK(e && e->warp.dest == "north" && e->side == edgewalk::Side::North);
    CHECK(!edgewalk::exitToward(warps, "here", 300, 240, -5, 140, {}, sizes));  // the west edge has none
    CHECK(!edgewalk::exitToward(warps, "here", 300, 240, 150, 140, {}, sizes));  // on the map: none
    e = edgewalk::exitToward(warps, "here", 300, 240, 310, 150, [](int, int wy) { return wy < 100; }, sizes);
    CHECK(e && e->warp.dest == "east_a");  // east_b not walked to from the character's part
    // the dungeon's door the nearest along the edge, its landing deep inside: passed over; not known - taken
    e = edgewalk::exitToward(warps, "here", 300, 240, 305, 135, {}, sizes);
    CHECK(e && e->warp.dest == "east_b");
    e = edgewalk::exitToward(warps, "here", 300, 240, 305, 135);
    CHECK(e && e->warp.dest == "dungeon");
    // past a corner: the other side's when the farther one has none
    e = edgewalk::exitToward(warps, "here", 300, 240, 304, -20, {}, sizes);
    CHECK(e && e->warp.dest == "east_a" && e->side == edgewalk::Side::East);
    // the barn 99 cells in is no exit, even when it alone is walked to
    CHECK(!edgewalk::exitToward(warps, "here", 300, 240, 310, 120, [](int wx, int) { return wx == 200; }, sizes));
    // as near along the edge: the one nearer the edge
    const std::vector<refindex::Warp> row = {{270, 150, "deep", 5, 150}, {290, 150, "edge", 5, 150}};
    e = edgewalk::exitToward(row, "here", 300, 240, 310, 150, {}, sizes);
    CHECK(e && e->warp.dest == "edge");
}

// 3.0.27-beta.17 (the owner's check on gef_fild07: Geffen the ring draws past the exit stands on the field's own
// cells - its painted copy - the game's pick finds one there): a cell of the map's own past an exit - nearer the edge
// than the warp on the side whose edge is nearest it - as a click past that edge
TEST(edge_walk_the_exit_beyond_a_cell_of_the_map) {
    const std::vector<refindex::Warp> warps = {
        {290, 60, "east_a", 5, 30},  {280, 180, "east_b", 30, 100}, {150, 230, "north", 140, 5},
        {270, 120, "dungeon", 120, 130}, {200, 120, "barn", 1, 1}, {297, 150, "here", 3, 3},
    };
    const auto sizes = [](const std::string& map, int& w, int& h) {
        w = map == "dungeon" ? 250 : 200;
        h = 200;
        return true;
    };
    auto e = edgewalk::exitBeyond(warps, "here", 300, 240, 295, 62, {}, sizes);  // 4 from the east edge
    CHECK(e && e->warp.dest == "east_a" && e->side == edgewalk::Side::East);
    e = edgewalk::exitBeyond(warps, "here", 300, 240, 285, 62, {}, sizes);  // short of east_a, past east_b
    CHECK(e && e->warp.dest == "east_b");
    e = edgewalk::exitBeyond(warps, "here", 300, 240, 150, 236, {}, sizes);
    CHECK(e && e->warp.dest == "north" && e->side == edgewalk::Side::North);
    CHECK(!edgewalk::exitBeyond(warps, "here", 300, 240, 150, 225, {}, sizes));  // short of the north warp
    CHECK(!edgewalk::exitBeyond(warps, "here", 300, 240, 150, 120, {}, sizes));  // in the middle
    CHECK(!edgewalk::exitBeyond(warps, "here", 300, 240, 5, 140, {}, sizes));    // the west edge has none
    CHECK(!edgewalk::exitBeyond(warps, "here", 300, 240, 310, 150, {}, sizes));  // off the map: exitToward's
    const std::vector<refindex::Warp> eastA = {{290, 60, "east_a", 5, 30}};
    CHECK(!edgewalk::exitBeyond(eastA, "here", 300, 240, 290, 64, {}, sizes));  // level with the warp: not past it
    e = edgewalk::exitBeyond(warps, "here", 300, 240, 295, 62, [](int, int wy) { return wy > 100; }, sizes);
    CHECK(e && e->warp.dest == "east_b");  // east_a not walked to from the character's part
    // by a corner: the side nearer it first, the other when that one has none past the cell
    e = edgewalk::exitBeyond(warps, "here", 300, 240, 296, 237, {}, sizes);  // 3 east, 2 north
    CHECK(e && e->warp.dest == "north" && e->side == edgewalk::Side::North);
    const std::vector<refindex::Warp> eastOnly = {{280, 180, "east_b", 30, 100}};
    e = edgewalk::exitBeyond(eastOnly, "here", 300, 240, 296, 237, {}, sizes);
    CHECK(e && e->warp.dest == "east_b" && e->side == edgewalk::Side::East);
}

// Deep in the walls: the cell and every one within kWallDepth not walked on (off the map not walked) - a click on the
// rock beside the path stays the game's (it walks to the nearest walked cell)
TEST(edge_walk_a_cell_deep_in_the_walls) {
    const auto walked = [](int x, int y) { return x >= 0 && y >= 0 && x < 10 && y < 30; };
    CHECK(edgewalk::deepInWall(12, 5, walked));
    CHECK(!edgewalk::deepInWall(11, 5, walked));  // 2 from the walked column 9
    CHECK(!edgewalk::deepInWall(5, 5, walked));   // walked on itself
    CHECK(edgewalk::deepInWall(5, 32, walked));   // 3 past the last walked row
    CHECK(!edgewalk::deepInWall(11, 31, walked)); // 2 apart on both axes: the corner (9, 29) within reach
    CHECK(edgewalk::deepInWall(-3, 5, walked));   // off the map: no walked cell near
    CHECK(edgewalk::kWallDepth == 2);
}

// The same spot on the next map, as the near ring lays it there: the landing rule (the warp's landing on the warp,
// 3.0.27-beta.8) or the edges touching (the warp beside its landing along the edge)
TEST(edge_walk_the_same_spot_on_the_next_map) {
    const refindex::Warp east{96, 60, "next", 4, 30};
    CHECK(edgewalk::onNext(east, edgewalk::Side::East, 100, 80, 110, 55, 200, 150, true) == C(18, 25));
    CHECK(edgewalk::onNext(east, edgewalk::Side::East, 100, 80, 110, 55, 200, 150, false) == C(10, 25));
    const refindex::Warp west{3, 40, "w", 195, 70};
    CHECK(edgewalk::onNext(west, edgewalk::Side::West, 100, 80, -6, 44, 200, 150, false) == C(194, 74));
    // the edges touching past the west edge want the next map's width: not known - the landing's way
    CHECK(edgewalk::onNext(west, edgewalk::Side::West, 100, 80, -6, 44, 0, 0, false) == C(186, 74));
    const refindex::Warp north{50, 77, "n", 40, 5};
    CHECK(edgewalk::onNext(north, edgewalk::Side::North, 100, 80, 52, 90, 120, 100, false) == C(42, 10));
    const refindex::Warp south{50, 2, "s", 60, 95};
    CHECK(edgewalk::onNext(south, edgewalk::Side::South, 100, 80, 47, -8, 120, 100, false) == C(57, 92));
    CHECK(edgewalk::onNext(east, edgewalk::Side::East, 100, 80, 400, 55, 200, 150, false) == C(199, 25));  // kept on
    CHECK(edgewalk::onNext(east, edgewalk::Side::East, 100, 80, 400, 55, 0, 0, false) == C(300, 25));  // size unknown
    // 3.0.27-beta.17: a cell of the map's own past the warp - the landing rule lays the next map there; the edges
    // touching lay it past the edge alone (the map's own land there): the landing itself
    CHECK(edgewalk::onNext(east, edgewalk::Side::East, 100, 80, 98, 62, 200, 150, true) == C(6, 32));
    CHECK(edgewalk::onNext(east, edgewalk::Side::East, 100, 80, 98, 62, 200, 150, false) == C(4, 30));
    CHECK(edgewalk::onNext(west, edgewalk::Side::West, 100, 80, 1, 44, 200, 150, false) == C(195, 70));
}

// The server walks a path of 32 steps at most: a leg of kStep cells at a time, the next asked near its end or when
// the character stands
TEST(edge_walk_a_leg_at_a_time) {
    std::vector<C> path;
    for (int i = 0; i <= 40; ++i) path.push_back(C(10 + i, 20));
    CHECK(edgewalk::nextAsk(path) == C(10 + edgewalk::kStep, 20));
    CHECK(edgewalk::kStep > 4 && edgewalk::kStep < 32);
    path.resize(6);
    CHECK(edgewalk::nextAsk(path) == C(15, 20));  // the goal within reach
    CHECK(edgewalk::nextAsk({}) == C(-1, -1));
    CHECK(edgewalk::askNow(C(-1, -1), C(50, 50), C(10, 10), false, 0));    // none asked yet
    CHECK(!edgewalk::askNow(C(24, 10), C(50, 50), C(12, 10), true, 500));  // on its way
    CHECK(edgewalk::askNow(C(24, 10), C(50, 50), C(21, 10), true, 500));   // near the cell asked: the next leg
    CHECK(!edgewalk::askNow(C(50, 50), C(50, 50), C(48, 50), true, 500));  // the goal itself asked: on its way
    CHECK(edgewalk::askNow(C(24, 10), C(50, 50), C(12, 10), false, 900));  // standing: asked again
    CHECK(!edgewalk::askNow(C(24, 10), C(50, 50), C(12, 10), false, 300));  // just asked
}

// No nearer to the goal a while: the walk given up (a wall the server knows, a dialog, death)
TEST(edge_walk_gives_up_when_no_nearer) {
    edgewalk::Progress p;
    CHECK(!p.stuck(30, 1000));
    CHECK(!p.stuck(28, 3000));
    CHECK(!p.stuck(28, 3000 + edgewalk::kStuckMs - 1));
    CHECK(p.stuck(29, 3000 + edgewalk::kStuckMs + 1));
    edgewalk::Progress q;
    CHECK(!q.stuck(10, 0));
    CHECK(!q.stuck(9, edgewalk::kStuckMs - 10));
    CHECK(!q.stuck(8, 2 * edgewalk::kStuckMs - 20));  // nearer each time: never
}

// Their switches: off as shipped, at once; idea 21's needs the near ring
TEST(edge_walk_and_near_maps_normal_rows) {
    const Config c = parseConfig("");
    CHECK(!c.edgeWalk && !c.effects.nearMapsNormal);
    const Config on = parseConfig("[interface]\nedge_walk = 1\n[view3d]\nnear_maps_normal = 1\n");
    CHECK(on.edgeWalk && on.effects.nearMapsNormal);
    const LiveUpdate u = liveUpdate(c, on);
    CHECK(u.next.edgeWalk && u.next.effects.nearMapsNormal);
    CHECK(u.waiting.empty());
    const settings::IniSetting* walk = settings::findSetting("interface.edge_walk");
    CHECK(walk && walk->page == settings::Page::Interface);
    const settings::IniSetting* normal = settings::findSetting("view3d.near_maps_normal");
    CHECK(normal != nullptr);
    CHECK(appliesNow("interface.edge_walk") && appliesNow("view3d.near_maps_normal"));
    const settings::catalogue::Row* row = settings::catalogue::find("view3d.near_maps_normal");
    CHECK(row != nullptr);
    if (!row) return;
    bool ring = false, d3d12 = false, view3d = false;
    for (const settings::catalogue::Need& n : row->needs) {
        ring = ring || (n.kind == settings::catalogue::NeedKind::Row && n.key &&
                        std::string(n.key) == "view3d.near_maps");
        d3d12 = d3d12 || n.kind == settings::catalogue::NeedKind::Direct3D12;
        view3d = view3d || n.kind == settings::catalogue::NeedKind::View3d;
    }
    CHECK(ring && !d3d12);  // 3.0.29-beta.27: Direct3D 11's too
    CHECK(!view3d);  // the game's own view's: no 3D view needed
    CHECK(settings::catalogue::find("interface.edge_walk") != nullptr);
}
