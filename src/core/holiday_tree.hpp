#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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

// the holiday's music ([effects] holiday_music, RO Classic+ 9's second part): Prontera's tune (bgm\08.mp3 - Prontera
// and its houses by the game's mp3nametable.txt) as the game opens it - the name of Lutie's (bgm\59.mp3) to open
// instead, the folder as given; empty: another tune
std::string lutieTune(const char* streamName);

}  // namespace uagfx::holiday
