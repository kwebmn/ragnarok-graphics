#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/map_axes.hpp"

namespace uagfx::holiday {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 22; my call on its question 7: in
// Prontera alone): Lutie's tree on Prontera's square during the holiday ([effects] holiday_tree) - the game's own
// models of it from xmas.rsw (its three tiers, the garland round it, the ornaments at its top, the gifts under it) and
// its twinkles (effect 165, banjjakii), at 0.4 of Lutie's size in the north-west flowerbed by the fountain (the
// flowerbed 40 units across, 3 high; Lutie's tree 120 high, 100 across) - added to prontera.rsw as the game reads it
// (win/updates_hook), the next time Prontera is entered
constexpr int kTreeModels = 29, kTreeTwinkles = 13;

// 3.0.25-beta.21 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 9; «нужно сделать так чтобы эту функцию можно
// было включать и выключать»): the snowmen round the tree ([effects] holiday_snowmen, a box of its own) - Lutie's own
// snowmen (눈사람 1, 2, 4), gifts (박스 4-6) and Santa porings (산타포링2), four on each of the fountain's three other
// flowerbeds (north-east, south-west, south-east) on their flowers, at Lutie's sizes, the snowmen's faces to the
// camera (south, as Lutie turns most of them)
constexpr int kSnowmenModels = 12;

// what goes into the map: the tree (as before), the snowmen
struct Decor {
    bool tree = true;
    bool snowmen = false;
};

// the map file the tree goes into: data\prontera.rsw (any case, either slash)
bool treeMap(const char* fileName);

// the map file with the tree's (and the snowmen's) objects added after its own (their count raised; RSW 2.1 alone,
// Prontera's) and the quadtree's boxes over them raised to their tops - the game culls by them; empty: a file they are
// not added to, or nothing asked
std::vector<uint8_t> withTree(const uint8_t* rsw, size_t size, Decor decor = {});

// 3.0.25-beta.41 (the owner 11.12 «да, ёлку оставь зелёной»): Lutie's tree where it stands - its own in xmas, the copy
// on Prontera's square (`shown`: the holiday puts it there - [effects] holiday_tree on its days) - its trunk's foot
// (the file's place: x, z along the ground, y its height, up along -y) and its size (Lutie's 1, the copy kSize's 0.4);
// size 0: none on the map. The winter's snow on what faces up leaves its cone alone (crownAt) - its branches' own
// painted snow as the game draws it
struct Tree {
    float x = 0, y = 0, z = 0;
    float size = 0;
};
Tree treeOn(const std::string& map, bool shown);

// How far a point lies in the tree's cone, 0-1 (its place the tree's own frame: the file's, or the game's world with
// the tree's place turned the same way): from 6-10 units over its foot to 122-126 up, 57 from the trunk at 10 up
// narrowing to 12, a soft edge 4 wide - in Lutie's units (times size). Its models as they stand: the lowest tier 51.8
// from the trunk at 14-18 up, the middle one 36.6 from 45 up (42 over the foot), the top one 20.7 from 74 up, the
// garland 51 at 10 up to 14 at 84-91, the tip some 120 up; the gifts round its foot under 8 up
float crownAt(const Tree& t, float x, float y, float z);
// The renderers' constants for it: the trunk's foot along the ground in the game's world (the maps' axes turn the
// file's x and z), its height and its size - x, z, y, size; false with no tree or the axes not found yet
bool treeInWorld(const Tree& t, const map::Axes& axes, float out[4]);

// the holiday's music ([effects] holiday_music, RO Classic+ 9's second part): Prontera's tune (bgm\08.mp3 - Prontera
// and its houses by the game's mp3nametable.txt) as the game opens it - the name of Lutie's (bgm\59.mp3) to open
// instead, the folder as given; empty: another tune
std::string lutieTune(const char* streamName);

}  // namespace uagfx::holiday
