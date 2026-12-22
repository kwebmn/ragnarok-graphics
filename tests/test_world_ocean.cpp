// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира», idea 2): the world map painting's open sea
// at the sheet's places (worldmap.json's own pixels)
#include "core/world_ocean.hpp"
#include "test.hpp"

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
