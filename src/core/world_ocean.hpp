#pragma once

namespace uagfx::worldmap {

// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть мир», idea 2 «вода как
// на карте мира»): the open sea of the world map's painting at the sheet's place (x, y) - its pixels, the sheet's
// tiles' own (worldmap.json); off the painting its nearest edge's. The inner seas of its warm middle are not in it
constexpr int kOceanWidth = 320, kOceanHeight = 256, kOceanCell = 4;
bool ocean(float x, float y);

}  // namespace uagfx::worldmap
