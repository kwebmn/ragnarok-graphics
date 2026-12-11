#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::water {

// 0.19, modern water: how uaRO.exe draws a map's water (the decompiled ground renderer 0x4e59d0, the face list it
// submits to and the renderer's flush 0x40e4d0): one quad per ground cell under the water level, a strip of four
// pre-transformed vertices (FVF 0x1C4) blended with SRCALPHA / INVSRCALPHA without Z writes, after the map, the
// models and the characters. Every vertex is white with alpha 0x90, and the texture (one frame of
// water%d%02d.jpg) repeats every four cells: the corners' UVs are the cell's place modulo four times 0.25, a
// quarter apart. Lava (type 4) is opaque and stays the game's.
constexpr uint32_t kDiffuse = 0x90FFFFFF;
constexpr float kStep = 0.25f;  // the UV of one cell (0x748850, set at start)

// Whether four vertices (XYZRHW, diffuse at byte 16, UV at byte 24; `stride` bytes apart) drawn as a strip are one
// such quad.
bool isWaterQuad(const uint8_t* vertices, size_t stride, uint32_t vertexCount, uint32_t indexCount, bool strip);
// 3.0.24-beta.44: such a quad's face on the screen in pixels (its two triangles; XY at bytes 0 and 4); 0 for another
float quadArea(const uint8_t* vertices, size_t stride, uint32_t vertexCount, uint32_t indexCount, bool strip);
// 0.31: a cell of lava (water type 4: mag_dun01, mag_dun02, tak_run in UaRO.grf) - the same quad, opaque, each corner
// in the map's light (one colour), blended alike.
bool isLavaQuad(const uint8_t* vertices, size_t stride, uint32_t vertexCount, uint32_t indexCount, bool strip);
// 3.0.24-beta.78 (gef_fild07 far out: 6065 water draws a frame, 7.1 ms): the game's cells gathered by the driver
// (core/quad_batch: quads in a row, 6 indices each) - water or lava by the first; one alone as above. Their face on the
// screen: the sum of theirs
// 3.0.25-beta.34: a draw of the game's cells' shape - one (a strip of 4 corners) or a run of them the driver gathered
// (core/quad_batch); its corners then tell water or lava (isWaterCells, isLavaCells)
bool cellsShaped(uint32_t vertexCount, uint32_t indexCount);
bool isWaterCells(const uint8_t* vertices, size_t stride, uint32_t vertexCount, uint32_t indexCount, bool strip);
bool isLavaCells(const uint8_t* vertices, size_t stride, uint32_t vertexCount, uint32_t indexCount, bool strip);
float cellsArea(const uint8_t* vertices, size_t stride, uint32_t vertexCount, uint32_t indexCount, bool strip);

// 3.0.4-beta.23 (R-W7A5XC «полоска стала меньше»): the water's waves as uaRO.exe lifts them (0x4e59d0) - a corner of
// the cells (gx, gy) at its level plus the sine of (gx + gy - 1) * pitch + phase whole degrees times the waves' height
// (up along -y; no height: flat). The game's sine (FUN_0040ae60, its table filled by 0x40ad90): whole degrees, past
// +-360 their remainder, below 0 one degree off - its table for them is read a place late
float gameSin(int degrees);
float waveAt(int gx, int gy, int pitch, int phase, float level, float height);
// The phase (whole degrees, -180 to 180) that fits the heights h of n corners (gx, gy) of the game's water best
int wavePhaseOf(const int* gx, const int* gy, const float* h, int n, int pitch, float level, float height);
// The phase `ticks` game ticks (16 ms) on: its speed added each, past 180 a turn back (FUN_004e3b80)
int phaseAfter(int phase, int speed, int ticks);

// 3.0.24-beta.107 (the owner 30.11: «когда двигаешься то трава мигает» - payon's south bridge, the world in the water
// dropping and coming back from frame to frame as the camera moved): the plane the world is mirrored about (mirror.cpp,
// the creatures' water) - the map's still water, its file's level, when the corner `seen` of the frame's first water is
// within the waves' height and a unit of it; else that corner (no file, or water the file does not tell). Until now the
// corner itself: the game draws the cells in another order as the camera moves, and the waves lift each its own way
float mirrorPlane(float seen, bool mapKnown, float mapLevel, float waveHeight);
// 3.0.25-beta.43 (the desktop check 11.12: drops flying up from steps on prt_fild00's dry road, 9 over its water at
// 12): whether a corner `seen` of a water draw is the map's water - with its file read, within the waves' height and a
// unit of the file's level (as mirrorPlane); no file read yet: any. One that is not: nothing noted from its draw
bool ofMapsWater(float seen, bool mapKnown, float mapLevel, float waveHeight);
// 3.0.25-beta.43 (129 of 324 maps' first water in the players' reports noted before the map's file was read): whether
// a level `noted` (and the highest corner, `top`) is dropped once the file is read - either not the map's water
bool staleNote(bool noted, float level, float top, bool mapKnown, float mapLevel, float waveHeight);
// 3.0.25-beta.11 (the desktop check 9.12: Izlude's sea white under the winter's snow): the line the living ground's
// snow stops at (ground_life_ps, sourceRect.y) - the grass's: the highest the map's waves have come (`top`, up is -y)
// and 0.05; none known (no water drawn on the map yet): far below. The game's water writes no depth: under it the pass
// saw the sea's floor, flat and facing up, and laid the snow over the water's colour
float snowWaterLine(bool known, float top);
// the share of the snow kept at a height `y` (the shader's twin): whole a unit and more over the line, none at it and
// under it - the floor seen through the water, the water's own face
float snowOverWater(float y, float line);
// 3.0.24-beta.129 (the owner: «можно ли воду как-то сделать чтобы она была быстрее и не грузила карту и красивее?»,
// «делай 1-5»; water_ps, the same sums): a wave's share by the pixels its length `len` spans where a pixel covers
// `fw` world units - whole from 6, none under 2 (far off the short waves fell between the pixels: a band of stripes)
float keepOfWave(float len, float fw);
// the reflection's march: 28 steps growing 1.22 times at every distance (3.0.24-beta.130: .129's coarser march past 250
// of the water's depth along the look swept the water as the view turned - a rock's reflection jumped at its line); a
// weak card's lean water 10 growing 1.6
void marchOf(bool lean, int& steps, float& grow);
// 3.0.24-beta.130: the reflection's share by the water's own distance `dist` (the way's length: the same as the view
// turns) - in the 3D view (`wide`) whole to 500, none past 700 (no march there); the top view whole
float reflectionFarOff(bool wide, float dist);
// whether the bed comes through `thick` units of water at its clarity (0-1) more than a fiftieth
bool bedShows(float thick, float clarity);
// the share of the water's picture turned and at 0.62 of its size, 0-1, at the world's (x, z): wide soft patches,
// evened out from 300 to 900 of the water's view distance `z` (the one picture every four cells made a grid)
float tileMix(float x, float z, float viewZ);
// 3.0.24-beta.129 («делай 1-5», 3): the sky the water reflects drawn once a frame into a picture kSkyMapW across its
// azimuth and kSkyMapH up its rise - from a tenth under the horizon to the zenith by the square root, more rows by the
// horizon (water_sky_ps, skyFromMap); a way (the world's, y down) to its place on it (0-1 each) and back
constexpr int kSkyMapW = 256, kSkyMapH = 64;
void skyMapUv(const float dir[3], float& u, float& v);
void skyMapWay(float u, float v, float dir[3]);

}  // namespace uagfx::water
