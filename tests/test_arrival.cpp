// core/arrival: out of a portal with one's back to it
#include <cmath>

#include "core/arrival.hpp"
#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/view3d.hpp"
#include "test.hpp"

using namespace uagfx;
using arrival::Trip;
using arrival::Way;
using refindex::How;
using refindex::Move;

namespace {

Move portal(int x, int y, const char* to, int dx, int dy, How how = How::Warp) {
    Move m;
    m.x = x, m.y = y, m.to = to, m.dx = dx, m.dy = dy, m.how = how, m.portal = how == How::Warp;
    return m;
}
const auto kOpen = [](int, int) { return true; };
bool is(Way w, int east, int north) { return w.east == east && w.north == north; }

}  // namespace

// Alberta's house (the server's own numbers): in by its door to 180, 30, the way back 4 cells north of there
TEST(arrival_the_way_back_is_behind) {
    const std::vector<Move> alberta = {portal(117, 38, "alberta_in", 180, 30), portal(50, 50, "alberta_in", 20, 20)};
    const std::vector<Move> house = {portal(180, 34, "alberta", 117, 34), portal(185, 30, "alberta_in", 70, 70)};
    const Trip in{"alberta", "alberta_in", 180, 30};
    const Move* back = arrival::portalAt(in, alberta, house);
    CHECK(back == &house[0]);
    if (!back) return;
    CHECK(is(arrival::wayOut(in, *back, kOpen), 0, -1));  // south, where the game stands it north
    // a cell off the landing (the server's when that one is taken) as well
    const Trip near{"alberta", "alberta_in", 181, 29};
    CHECK(arrival::portalAt(near, alberta, house) == &house[0]);
}

// a script's that looks a portal (the Clock Tower's) is one; an NPC's word (the culvert's guard) - the way back alone
TEST(arrival_by_a_scripts_portal_and_by_an_npcs_word) {
    std::vector<Move> left = {portal(267, 41, "c_tower3", 168, 252, How::Npc)};
    std::vector<Move> there = {portal(168, 249, "alde_dun02", 268, 44, How::Npc), portal(170, 252, "c_tower4", 5, 5)};
    const Trip up{"alde_dun02", "c_tower3", 168, 252};
    CHECK(!arrival::portalAt(up, left, there));  // both an NPC's word: no portal back to the dungeon
    left[0].portal = there[0].portal = true;
    CHECK(arrival::portalAt(up, left, there) == &there[0]);
    there[0].portal = false;
    CHECK(arrival::portalAt(up, left, there) == &there[1]);
    left[0].portal = false;
    there[0].portal = true;
    CHECK(arrival::portalAt(up, left, there) == &there[0]);
    there.erase(there.begin());
    CHECK(!arrival::portalAt(up, left, there));
}

TEST(arrival_by_a_portal_alone) {
    const std::vector<Move> left = {portal(117, 38, "alberta_in", 180, 30),
                                    portal(30, 30, "alberta_in", 100, 100, How::Kafra)};
    const std::vector<Move> there = {portal(180, 34, "alberta", 117, 34), portal(100, 104, "geffen", 50, 50),
                                     portal(150, 34, "alberta", 60, 60)};
    // a wing, a command, a Warp Portal to a cell no move leads to; a Kafra's service by a door that leads elsewhere:
    // as the game does
    CHECK(!arrival::portalAt({"alberta", "alberta_in", 150, 30}, left, there));
    CHECK(!arrival::portalAt({"alberta", "alberta_in", 100, 100}, left, there));
    // the way back far off, or none
    CHECK(!arrival::portalAt({"alberta", "alberta_in", 180, 30}, left, {portal(180, 43, "alberta", 1, 1)}));
    CHECK(!arrival::portalAt({"alberta", "alberta_in", 180, 30}, left, {}));
    CHECK(!arrival::portalAt({"alberta", "alberta_in", 180, 30}, {}, there));
}

// of several the one back to the map left, though another is nearer; none of them: the nearest
TEST(arrival_the_portal_back_before_a_nearer_one) {
    const std::vector<Move> left = {portal(10, 10, "b", 50, 50)};
    std::vector<Move> there = {portal(52, 50, "c", 1, 1), portal(50, 44, "a", 1, 1), portal(50, 42, "a", 2, 2)};
    CHECK(arrival::portalAt({"a", "b", 50, 50}, left, there) == &there[1]);
    there = {portal(50, 44, "c", 1, 1), portal(52, 50, "d", 1, 1)};
    CHECK(arrival::portalAt({"a", "b", 50, 50}, left, there) == &there[1]);
    // the stairs of one map
    const std::vector<Move> tower = {portal(10, 10, "t", 80, 80), portal(80, 77, "t", 10, 13)};
    const Move* stairs = arrival::portalAt({"t", "t", 80, 80}, tower, tower);
    CHECK(stairs == &tower[1]);
}

// one of the eight ways; a slant counts from 22.5 degrees
TEST(arrival_one_of_the_eight_ways) {
    const Trip at{"a", "b", 50, 50};
    const auto out = [&](int px, int py) { return arrival::wayOut(at, portal(px, py, "a", 0, 0), kOpen); };
    CHECK(is(out(50, 54), 0, -1) && is(out(50, 46), 0, 1) && is(out(54, 50), -1, 0) && is(out(46, 50), 1, 0));
    CHECK(is(out(51, 54), 0, -1) && is(out(53, 54), -1, -1) && is(out(47, 47), 1, 1) && is(out(52, 48), -1, 1));
}

// aslant of it in a corridor: along the corridor; no longer there - aslant
TEST(arrival_along_the_corridor) {
    const Trip at{"a", "b", 50, 50};
    const Move slant = portal(45, 45, "a", 0, 0);
    CHECK(is(arrival::wayOut(at, slant, [](int x, int) { return x >= 47 && x <= 54; }), 0, 1));
    CHECK(is(arrival::wayOut(at, slant, [](int, int y) { return y >= 47 && y <= 54; }), 1, 0));
    CHECK(is(arrival::wayOut(at, slant, [](int x, int y) { return x <= 54 && y <= 56; }), 1, 1));
    CHECK(is(arrival::wayOut(at, slant, [](int x, int y) { return x <= 54 && y <= 57; }), 0, 1));
    // straight of it: as it is, a wall some cells on or not
    CHECK(is(arrival::wayOut(at, portal(45, 50, "a", 0, 0), [](int x, int) { return x <= 54; }), 1, 0));
}

// a wall right there: the nearest free way beside, never toward the portal; no free one: the freest; all walled:
// straight away
TEST(arrival_not_into_a_wall) {
    const Trip at{"a", "b", 50, 50};
    const Move north = portal(50, 54, "a", 0, 0);
    // a hall from west to east, its south wall under one's feet: along its longer side
    CHECK(is(arrival::wayOut(at, north, [](int x, int y) { return y >= 50 && x >= 45; }), 1, 0));
    CHECK(is(arrival::wayOut(at, north, [](int x, int y) { return y >= 50 && x <= 55; }), -1, 0));
    // the south open but for a post two cells on: aslant past it
    CHECK(is(arrival::wayOut(at, north, [](int x, int y) { return !(x == 50 && y == 48) && x < 58; }), -1, -1));
    CHECK(is(arrival::wayOut(at, north, [](int x, int y) { return !(x == 50 && y == 48) && x > 42; }), 1, -1));
    // three cells are enough
    CHECK(is(arrival::wayOut(at, north, [](int, int y) { return y >= 47; }), 0, -1));
    CHECK(is(arrival::wayOut(at, north, [](int x, int y) { return y >= 50 && x >= 48 && x <= 51; }), -1, 0));
    CHECK(is(arrival::wayOut(at, north, [](int, int) { return false; }), 0, -1));
}

// the keys held through it: not back in, until let go once or some cells on
TEST(arrival_the_keys_held_do_not_walk_back_in) {
    const Trip in{"a", "b", 50, 50};
    arrival::Held held;
    CHECK(!held.watching() && !held.stops(true, 0, 1, 50, 50));
    held.came(in, portal(50, 54, "a", 0, 0));
    CHECK(held.watching());
    CHECK(held.stops(true, 0, 1, 50, 50) && held.stops(true, 0.7071, 0.7071, 50, 50));  // north, north-east
    CHECK(!held.stops(true, 1, 0, 50, 50) && !held.stops(true, 0, -1, 50, 50));         // east, south
    CHECK(held.stops(true, 0, 1, 50, 48));  // two cells on the keys turned back to it
    CHECK(!held.stops(true, 0, 1, 50, 47) && !held.watching());
    held.came(in, portal(50, 54, "a", 0, 0));
    CHECK(!held.stops(false, 0, 0, 50, 50));  // let go: pressed anew they walk where one wants
    CHECK(!held.stops(true, 0, 1, 50, 50));
    held.came(in, portal(47, 47, "a", 0, 0));
    CHECK(held.stops(true, -1, 0, 50, 50) && held.stops(true, 0, -1, 50, 50) && !held.stops(true, 1, 0, 50, 50));
    held.forget();
    CHECK(!held.stops(true, -1, 0, 50, 50));
}

// 3.0.29-beta.68: the mouse's button held through it - by the very cell the game is about to walk to
TEST(arrival_the_button_held_does_not_walk_back_in) {
    arrival::Held held;
    CHECK(!held.stopsAt(true, 50, 54, 50, 50));
    held.came(Trip{"a", "b", 50, 50}, portal(50, 54, "a", 0, 0));
    CHECK(held.stopsAt(true, 50, 54, 50, 50) && held.stopsAt(true, 50, 51, 50, 50));  // it, a step towards it
    CHECK(held.stopsAt(true, 50, 75, 50, 50) && held.stopsAt(true, 55, 54, 50, 50));  // past it, beside it
    CHECK(!held.stopsAt(true, 54, 52, 50, 50) && !held.stopsAt(true, 42, 50, 50, 50));  // well aside
    CHECK(!held.stopsAt(true, 50, 30, 50, 50) && !held.stopsAt(true, 50, 50, 50, 50));  // away; where one stands
    CHECK(held.stopsAt(true, 53, 54, 51, 49) && held.watching());  // the character a step on: from its own cell
    CHECK(!held.stopsAt(true, 50, 54, 47, 50) && !held.watching());
    held.came(Trip{"a", "b", 50, 50}, portal(50, 54, "a", 0, 0));
    CHECK(!held.stopsAt(false, 50, 54, 50, 50) && !held.stopsAt(true, 50, 54, 50, 50));  // let go: pressed anew
}

TEST(arrival_a_switch_of_the_camera) {
    CHECK(parseConfig("").portalBehind);
    CHECK(!parseConfig("[camera]\nportal_behind = 0\n").portalBehind);
    CHECK(appliesNow("camera.portal_behind"));
    CHECK(!classicLook(parseConfig("")).portalBehind);  // the old client's look: north, as the game does
}

// the camera's turn and the character's, as the 3D view has them (view3d::faceToward: a look and the facing with it)
TEST(arrival_the_look_and_the_facing_are_one) {
    const int dirs[8] = {0, 7, 6, 5, 4, 3, 2, 1};  // the server's, clockwise from north
    const Way ways[8] = {{0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}};
    for (int k = 0; k < 8; ++k) {
        CHECK(std::fabs(arrival::lookOf(ways[k]) - float(k) * 45.0f) < 0.01f);
        view3d::Facing f;
        const float facing = arrival::facingOf(ways[k]);
        CHECK(view3d::faceToward(float(ways[k].east), float(ways[k].north), facing + 180.0f, f));
        CHECK(std::fabs(f.angle - facing) < 0.01f);
        CHECK_EQ(view3d::serverDir(facing), dirs[k]);
    }
}
