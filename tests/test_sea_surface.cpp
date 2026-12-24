// 3.0.27-beta.58 (F119): the sea past the edges - one surface held at the seas it meets (core/sea_surface)
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/sea_surface.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// the corners along x from a to b at y, at that level
void line(std::vector<seasurface::End>& ends, int a, int b, int y, float level, bool sea) {
    for (int x = a; x <= b; ++x) ends.push_back({x, y, level, sea});
}

}  // namespace

TEST(sea_surface_flat_where_one_level_holds_it) {
    const seasurface::Surface none = seasurface::over(40, 40, 64, {}, 12.0f);
    CHECK(none.flat() && none.at(0, 0) == 12.0f && none.at(-500, 900) == 12.0f);
    std::vector<seasurface::End> ends;
    line(ends, 0, 40, 0, 57.0f, true);
    line(ends, -30, 70, 60, 57.0f, true);
    const seasurface::Surface one = seasurface::over(40, 40, 64, ends, 5.0f);
    CHECK(one.flat());
    CHECK(one.at(20, -50) == 57.0f);
    CHECK_EQ(one.held, size_t(142));
}

// two seas 40 apart: each its own at its shore, the way between them even and no steeper than it must be
TEST(sea_surface_goes_over_from_one_sea_to_another) {
    std::vector<seasurface::End> ends;
    line(ends, -64, 104, -40, 10.0f, true);
    line(ends, -64, 104, 60, 50.0f, true);
    const seasurface::Surface s = seasurface::over(40, 40, 64, ends, 0.0f);
    CHECK(!s.flat());
    float steepest = 0.0f, off = 0.0f;
    for (int x = -64; x <= 104; ++x) {
        CHECK(s.at(x, -40) == 10.0f && s.at(x, 60) == 50.0f);
        for (int y = -40; y < 60; ++y) {
            steepest = std::max(steepest, std::fabs(s.at(x, y + 1) - s.at(x, y)));
            off = std::max(off, std::fabs(s.at(x, y) - (10.0f + 0.4f * float(y + 40))));
        }
        CHECK(std::fabs(s.at(x, -64) - 10.0f) < 1.0f && std::fabs(s.at(x, 104) - 50.0f) < 1.0f);  // past them level
    }
    CHECK(steepest < 0.8f);
    CHECK(off < 3.0f);
}

// a river's mouth a little off it: the sea goes up to it; a lake far over it is the land's
TEST(sea_surface_takes_near_mouths_alone) {
    std::vector<seasurface::End> ends;
    line(ends, -64, 104, -64, 120.0f, true);
    line(ends, 0, 8, 40, 130.0f, false);
    line(ends, 60, 80, 40, 20.0f, false);
    const seasurface::Surface s = seasurface::over(40, 40, 64, ends, 0.0f);
    CHECK_EQ(s.held, size_t(169));
    CHECK_EQ(s.mouths, size_t(9));
    CHECK(s.at(4, 40) == 130.0f);
    CHECK(s.at(70, 40) > 119.0f && s.at(70, 40) < 131.0f);
    float least = 1e9f, most = -1e9f;
    for (int y = -64; y <= 104; ++y)
        for (int x = -64; x <= 104; ++x) least = std::min(least, s.at(x, y)), most = std::max(most, s.at(x, y));
    CHECK(least > 119.9f && most < 130.1f);  // a film: never past what holds it
}

// 3.0.27-beta.59 (F140): no river runs up into a sea. ayo_fild01 with Ayothaya as high as its road: the town's sea 133
// over the field's river, a straight bank of grass 130 high across its mouth - the sea comes down to it, however far,
// and is held then where it met another water before
TEST(sea_surface_nowhere_over_a_rivers_mouth) {
    std::vector<seasurface::End> ends;
    line(ends, -64, 104, -64, -123.0f, true);
    line(ends, 0, 26, 0, 10.0f, false);
    line(ends, 60, 80, 60, -110.0f, false);  // met by the town's sea alone; not any more by one gone down to the river
    const seasurface::Surface s = seasurface::over(40, 40, 64, ends, 0.0f);
    CHECK_EQ(s.held, size_t(169));
    CHECK_EQ(s.mouths, size_t(48));
    CHECK(s.at(0, 0) == 10.0f && s.at(13, 0) == 10.0f && s.at(26, 0) == 10.0f);
    CHECK(s.at(70, 60) == -110.0f);
    CHECK(s.at(20, -64) == -123.0f);
    float steepest = 0.0f;
    for (int y = -64; y < 104; ++y)
        for (int x = -64; x < 104; ++x)
            steepest = std::max({steepest, std::fabs(s.at(x + 1, y) - s.at(x, y)),
                                 std::fabs(s.at(x, y + 1) - s.at(x, y))});
    CHECK(steepest < 6.0f);
}

// 3.0.27-beta.59: a dry shore the sea is laid down to (outskirts) after the waters it meets - held first, one 40 under
// the sea by mjolnir_12's own lake drew it out of the lake's reach: a straight dam of earth across the water
TEST(sea_surface_a_shore_after_the_waters) {
    std::vector<seasurface::End> ends;
    line(ends, -64, 104, -64, 49.0f, true);
    line(ends, 0, 8, 30, 30.0f, false);   // met by the sea,
    line(ends, 20, 28, 30, 15.0f, false);  // and then this one
    const seasurface::Surface before = seasurface::over(40, 40, 64, ends, 15.0f);
    CHECK_EQ(before.mouths, size_t(18));
    CHECK(before.at(24, 30) == 15.0f);
    const size_t waters = ends.size();
    line(ends, 10, 18, 34, 70.0f, false);
    line(ends, 8, 28, 36, 70.0f, false);
    for (size_t k = waters; k < ends.size(); ++k) ends[k].shore = true;
    const seasurface::Surface s = seasurface::over(40, 40, 64, ends, 15.0f);
    CHECK_EQ(s.held, size_t(169));
    CHECK_EQ(s.mouths, size_t(18));
    CHECK_EQ(s.shores, size_t(30));
    CHECK(s.at(4, 30) == 30.0f && s.at(24, 30) == 15.0f);
    CHECK(s.at(14, 34) == 70.0f);
}

// a river's water along a shore the seas' surface comes within kMeets of at one end alone (Izlude's south:
// pay_fild04's at 70, the sea at 45 by six of its corners and at 46 by the rest): one water - met whole
TEST(sea_surface_meets_the_whole_of_a_rivers_shore) {
    std::vector<seasurface::End> ends;
    for (int y = -64; y <= 104; ++y) ends.push_back({-64, y, 20.0f, true}), ends.push_back({104, y, 40.0f, true});
    line(ends, 0, 60, 20, 54.0f, false);
    const seasurface::Surface s = seasurface::over(40, 40, 64, ends, 0.0f);
    CHECK_EQ(s.mouths, size_t(61));
    CHECK(s.at(0, 20) == 54.0f && s.at(60, 20) == 54.0f);
}

// no sea round the map, the next one's lake alone by the sheet: the whole of it at the lake's level, not at ours beside
// it with a step; a second lake is met by its height against that one's
TEST(sea_surface_by_a_lakes_level_where_no_sea_is) {
    std::vector<seasurface::End> ends;
    line(ends, 0, 8, 40, 30.0f, false);
    const seasurface::Surface one = seasurface::over(40, 40, 64, ends, 20.0f);
    CHECK_EQ(one.held, size_t(0));
    CHECK_EQ(one.mouths, size_t(9));
    CHECK(one.flat() && one.at(4, 40) == 30.0f && one.at(-64, -64) == 30.0f);
    line(ends, 60, 70, 40, 50.0f, false);
    const seasurface::Surface two = seasurface::over(40, 40, 64, ends, 20.0f);
    CHECK_EQ(two.mouths, size_t(20));
    CHECK(two.at(4, 40) == 30.0f && two.at(65, 40) == 50.0f);
    line(ends, 20, 30, 0, -60.0f, false);  // a lake far over all of them: the land's
    const seasurface::Surface three = seasurface::over(40, 40, 64, ends, 20.0f);
    CHECK_EQ(three.mouths, size_t(20));
}

// a sea's end and a river's at one corner (a neighbour's lake beside the next one's sea): the sea's very level there,
// not the two of them added up (Alberta's east: 86 of 43 and 43, a dark hump of its bed out of the water)
TEST(sea_surface_where_a_river_ends_at_a_seas_corner) {
    std::vector<seasurface::End> ends;
    line(ends, -64, 104, -64, 20.0f, true);
    line(ends, 10, 30, 40, 43.0f, true);
    line(ends, 30, 50, 40, 43.0f, false);
    line(ends, 30, 34, 40, 45.0f, false);
    const seasurface::Surface s = seasurface::over(40, 40, 64, ends, 0.0f);
    CHECK_EQ(s.held, size_t(190));
    CHECK_EQ(s.mouths, size_t(20));
    CHECK(s.at(30, 40) == 43.0f);
    CHECK(std::fabs(s.at(31, 40) - 44.0f) < 0.01f && std::fabs(s.at(40, 40) - 43.0f) < 0.01f);
    float most = -1e9f;
    for (int y = -64; y <= 104; ++y)
        for (int x = -64; x <= 104; ++x) most = std::max(most, s.at(x, y));
    CHECK(most < 44.01f);
}

// two waters told at one corner (two neighbours meeting there): between them; a corner off the box: the nearest's
TEST(sea_surface_where_two_ends_meet) {
    std::vector<seasurface::End> ends;
    line(ends, -64, 20, 0, 10.0f, true);
    line(ends, 20, 104, 0, 30.0f, true);
    const seasurface::Surface s = seasurface::over(40, 40, 64, ends, 0.0f);
    CHECK(std::fabs(s.at(20, 0) - 20.0f) < 0.01f);
    CHECK(s.at(19, 0) == 10.0f && s.at(21, 0) == 30.0f);
    CHECK(s.at(-900, 30) == s.at(-64, 30));
    CHECK(s.at(-64, 60) < s.at(104, 60));
}
