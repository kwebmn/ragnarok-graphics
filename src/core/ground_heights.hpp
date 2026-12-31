#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/map_axes.hpp"

namespace uagfx::ground_heights {

// 2.6.18: a map's ground as its .gnd shapes it - where its walls stand between a fire and a character (R-QPYCS9: "a
// fire behind the wall, its shadow goes through the wall"). Each cell's four corner heights (up along -y), `zoom`
// units a cell, the map's middle at 0 - the .rsw's places: cell (x, z) = (x / zoom + width / 2, z / zoom + height /
// 2), as the maps' torches stand by their walls.
struct Ground {
    int width = 0, height = 0;
    float zoom = 10.0f;
    std::vector<float> corners;  // 4 a cell, row by row: (x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)
    std::vector<uint8_t> laid;   // 2.7.57: 1 a cell in a patch laid by hand (laidPatches), row by row
    std::vector<uint8_t> inside;  // 3.0.18-beta.252: 1 a cell whose top is a hall's floor (interiorTexture), row by row
    // 3.0.20-beta.46: 1 a cell whose own texture is not green - no grass's ground (ground_cells::grassyCells, set by
    // who has the map's pictures); none: not known
    std::vector<uint8_t> bare;
};

// 2.7.57 (R-8YJSCR: Prontera's mats torn at their edges, «в версии первоначальной там они прямоугольные»; R-NSHM8K:
// straight lines across its paving - squares of 4 x 4 of eight textures): the cells of the patches a map's makers
// laid by hand - one texture filling a whole rectangle of cells (a square of paving, a mat, a bed), and every cell of
// a texture at least half of whose cells lie so - where the ground's seams (core/seams.hpp) keep the game's straight
// edge. texture: each cell's top's texture, row by row, -1 none; the fields' grass and roads lie irregular.
std::vector<uint8_t> laidPatches(int width, int height, const std::vector<int>& texture);
// Whether the cell at the map file's (x, z) is laid by hand; false off the map or none known.
bool laidAt(const Ground& g, float x, float z);
// 3.0.18-beta.252 (R-9UNG8S «в замке трава плоская с отражением»): whether a ground texture (its name as the .gnd
// names it, the game's cp949 bytes) is a hall's floor - of a folder whose name ends «내부» («inside»: 프론테라내부,
// 기타마을내부, 페이욘내부, 게펜내부 ...). A castle's map lays its halls with them (Aldebaran's green carpet, Payon's
// green tiles) beside its courtyards' grass of the fields' folders (필드바닥).
bool interiorTexture(const std::string& name);
// Whether the cell at the map file's (x, z) has a hall's floor on top; false off the map or none known.
bool insideAt(const Ground& g, float x, float z);
// 3.0.20-beta.46 (R-HGTAKK): whether the cell at the map file's (x, z) is a bare one; false off the map or none known
bool bareAt(const Ground& g, float x, float z);

// A .gnd (1.7: textures, lightmaps, surfaces, then 28 bytes a cell) read to its cells' heights; false, with why.
bool parse(const uint8_t* data, size_t size, Ground& out, std::string& error);
// The ground's height at the map file's (x, z) - its cell's top across its corners; false off the map.
bool heightAt(const Ground& g, float x, float z, float& y);
// 3.0.24-beta.156 (R-GHNBP2, malangdo: «если там океан то имеет смысл рисовать воду»): the share of the map's outline
// under the water at `level` - its corners round the map (a corner's height the cell's it begins, the last row's and
// column's far corners theirs) deeper than the level, up along -y; 0 with no ground known
float rimUnderWater(const Ground& g, float level);
// 3.0.25-beta.10 (the desktop check 9.12: Izlude's sea iced over in winter as a lake): the same share inside the frame
// many maps' files ring them with - outlines of flat ground over the water (Izlude 1 cell, Alberta and Prontera 3), at
// most kMostFrame of them passed by; an outline in from the edge read off the cells inside it, their outer corners.
// The seasons' test of a sea (no ice on it, its winter sea)
constexpr int kMostFrame = 8;
float seaRimUnderWater(const Ground& g, float level);
// 3.0.29-beta.34 (the check 31.12, Jawaii by night: a light line all across the sea): how many cells wide the ridge is
// that some makers ring a sea's map with - its last cells raised from the sea's bed to just under the water; 0 none
// (half the outline over a sea at least)
int seaRidge(const Ground& g, float level);
// 3.0.18-beta.191 (R-F7U2Q6 «огонь за стенами не прячится с факлов»): a map torch's place (the file's) out of the wall
// its makers set it into - a place whose cell's top stands more than kSetIn above it moved across to the nearest side
// of that cell whose neighbour's top is not (the face it hangs on), half a unit past it; as it was when that side is
// further than kMostSetIn or there is none. 14 % of the maps' torches stand so, most 4 to 5 units in: the game's flame
// drawn nearer than its torch showed them, their true place would hide them behind their own walls.
constexpr float kSetIn = 3.0f, kMostSetIn = 6.0f;
map::Point outOfWall(const Ground& g, const map::Point& place);
// Whether light from `from` reaches `to` (the file's places): nowhere between them does the ground stand more than
// `slack` above the straight line - but within `skipFrom` of `from` along the ground (a torch hangs on its wall) and
// `skipTo` of `to`; off the map, and with no ground known, nothing stands in the way.
bool clear(const Ground& g, const map::Point& from, const map::Point& to, float skipFrom, float skipTo, float slack);

}  // namespace uagfx::ground_heights
