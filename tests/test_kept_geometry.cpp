// 3.0.28-beta.22 (core/kept_geometry): the game's record's vertices found again in the list's memory after a pass of
// ours - only the same record's, whole, and only while that list is open
#include "core/kept_geometry.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(kept_geometry_only_the_same_records_in_the_same_list) {
    int game = 0, other = 0;
    geometry::Kept k;
    CHECK(!k.holds(0, nullptr, 0, 0));  // nothing kept yet
    k.list = 7, k.record = &game, k.vertices = 0x1000, k.vertexBytes = 640, k.indexBytes = 12;
    CHECK(k.holds(7, &game, 640, 12));
    CHECK(!k.holds(8, &game, 640, 12));   // a list begun since: that memory is written over
    CHECK(!k.holds(7, &other, 640, 12));  // a pass's own record
    CHECK(!k.holds(7, &game, 680, 12));   // it grew
    CHECK(!k.holds(7, &game, 640, 0));
    k.vertices = 0;  // no memory for them then
    CHECK(!k.holds(7, &game, 640, 12));
}
