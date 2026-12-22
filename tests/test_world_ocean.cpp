// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира», idea 2): the world map painting's open sea
// at the sheet's places (worldmap.json's own pixels)
#include "core/world_ocean.hpp"
#include "test.hpp"

#include <algorithm>
#include <cmath>

using namespace uagfx;

TEST(world_ocean_the_open_sea_and_the_towns) {
    CHECK(worldmap::ocean(1200.0f, 300.0f));   // east of the continent
    CHECK(worldmap::ocean(60.0f, 700.0f));     // west
    CHECK(!worldmap::ocean(841.0f, 615.0f));   // Prontera's tile's middle
    CHECK(!worldmap::ocean(605.0f, 557.0f));   // Geffen's
    CHECK(!worldmap::ocean(632.0f, 863.0f));   // Morocc's
    CHECK(!worldmap::ocean(990.0f, 774.0f));   // Payon's
    CHECK(worldmap::ocean(5000.0f, 300.0f));   // past the painting: its nearest edge's (the sea east)
    // 3.0.27-beta.48: its outermost pixels a frame of another colour here and there (east at 8..63 and 288..295, south
    // at 0..27) - land from there on to the east for ever: the cell in from it instead
    for (const float y : {30.0f, 90.0f, 218.0f, 290.0f, 700.0f}) {
        CHECK(worldmap::ocean(1279.0f, y));
        CHECK(worldmap::ocean(1500.0f, y));
    }
    CHECK(worldmap::ocean(10.0f, 1400.0f));
}

// 3.0.27-beta.54 (the land past the map's edge by that sea a stair of upright walls, up to 240 high on 63 maps): the
// painting's cells are four of its pixels wide, 14-17 of the ground's - the sea's share between them goes over
// smoothly, its coast where it was
TEST(world_ocean_its_coast_smooth) {
    for (const float at : {1200.0f, 5000.0f}) CHECK_EQ(worldmap::openSea(at, 300.0f), 1.0f);
    CHECK_EQ(worldmap::openSea(60.0f, 700.0f), 1.0f);
    CHECK_EQ(worldmap::openSea(841.0f, 615.0f), 0.0f);  // Prontera's tile's middle
    CHECK_EQ(worldmap::openSea(632.0f, 863.0f), 0.0f);  // Morocc's
    // no step anywhere, east or south: from the land to the sea more than a cell of the painting
    float east = 0.0f, south = 0.0f;
    for (float y = 40.0f; y < 1000.0f; y += 13.7f)
        for (float x = 4.0f; x < 1276.0f; x += 0.25f) {
            const float here = worldmap::openSea(x, y);
            east = std::max(east, std::fabs(worldmap::openSea(x + 0.25f, y) - here));
            south = std::max(south, std::fabs(worldmap::openSea(x, y + 0.25f) - here));
        }
    CHECK(east > 0.02f && east < 0.05f);
    CHECK(south > 0.02f && south < 0.05f);
    // the coast where the painting has it: the middles of its cells by it on their own sides (but for lone ones)
    int off = 0, coast = 0;
    for (int j = 2; j + 2 < worldmap::kOceanHeight; ++j)
        for (int i = 2; i + 2 < worldmap::kOceanWidth; ++i) {
            const float cell = float(worldmap::kOceanCell);
            const float x = (float(i) + 0.5f) * cell, y = (float(j) + 0.5f) * cell;
            const bool sea = worldmap::ocean(x, y);
            if (worldmap::ocean(x - cell, y) == sea && worldmap::ocean(x + cell, y) == sea &&
                worldmap::ocean(x, y - cell) == sea && worldmap::ocean(x, y + cell) == sea)
                continue;
            ++coast, off += (worldmap::openSea(x, y) > 0.5f) != sea ? 1 : 0;
        }
    CHECK(coast > 1000);
    CHECK(off < coast / 20);
}
