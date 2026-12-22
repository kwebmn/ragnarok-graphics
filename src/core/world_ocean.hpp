#pragma once

namespace uagfx::worldmap {

// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть мир», idea 2 «вода как
// на карте мира»): the open sea of the world map's painting at the sheet's place (x, y) - its pixels, the sheet's
// tiles' own (worldmap.json); off the painting its nearest edge's. The inner seas of its warm middle are not in it
constexpr int kOceanWidth = 320, kOceanHeight = 256, kOceanCell = 4;
bool ocean(float x, float y);
// 3.0.27-beta.54 (the land past the map's edge by that sea a stair of upright walls, 40-240 high on 63 of the 180
// rings: a cell of it is 14-17 of the ground's, the land fell to the sea's bed from one of the ground's cells to the
// next): the sea's share there, 0-1 - the cells round the place weighed (a B-spline of the fourth degree: their stair
// comes out a line), the coast midway, from the land to the sea over some three of them
float openSea(float x, float y);

}  // namespace uagfx::worldmap
