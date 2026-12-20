#pragma once
// 3.0.27-beta.19 (the owner 17.12: «по поводу склееных карт, похоже там какаято проблема с высотами и склейкой. проверь
// еще раз, и посмотри склейку по мсп, там проблемы»; from gef_fild07 in 3D Geffen's west gate a cliff over the field):
// a town by a field in the near ring placed onto the field's painted copy of it. The makers drew the town's edge into
// the field (gef_fild07: 46 of Geffen's walls, towers and houses; the census /root/uagfx-tools/work/ring-census REG:
// Geffen's three fields, glast_01's, Morocc's, Prontera's, Alberta's) - each copy's model a twin of the town's of its
// file, all at one offset and one height. The landing rule (core/world_place) put Geffen 10 cells short of its copy
// and the dry medians (nearring::liftOf) 48 over it: its walls stood in the field, its floor a cliff over the copy's.
// No Windows here.
#include <cstddef>
#include <string>
#include <vector>

#include "core/gnd.hpp"

namespace uagfx::twinfit {

struct Model {
    std::string key;            // its file's, as nearring::fileKey makes it
    float x = 0, y = 0, z = 0;  // its place in its own map's world (the .rsw's; up is -y)
    float turn[3] = {0, 0, 0};  // 3.0.27-beta.42: its turn (the .rsw's, degrees) - bridgeFit's twins turned alike
};

constexpr float kReach = 400.0f;      // the copy looked for this far round the town's place now (units, each way)
constexpr float kBin = 5.0f;          // the offsets' votes by such squares (one game cell), a 3x3 of them together
constexpr float kNear = 7.5f;         // a twin within this of the best offset (each way)
constexpr size_t kTwins = 12;         // the field's models with a twin there, at the least
constexpr float kLevel = 2.0f;        // a twin's height within this of their median
constexpr float kLevelShare = 0.75f;  // so many of them, at the least
// of kFiles files and more the copy within kMost of the town's place now (units, each way); of fewer - a wall of one or
// two pieces again and again (Prontera's: its copies 18.5 and 36.7 cells along prt_fild05's and prt_fild08's walls, a
// piece's length or two off) - of kFewFiles at the least, within kMostFew
constexpr size_t kFiles = 4, kFewFiles = 2;
constexpr float kMost = 150.0f, kMostFew = 60.0f;

struct Fit {
    bool found = false;
    float dx = 0, dz = 0;  // the copy's offset from the town where it is now (units): the town moved by it onto it
    float dy = 0;          // the copy's height over the town's twins' (+y down): the town's lift onto it
    size_t twins = 0;      // the field's models with a twin at the offset
    size_t files = 0;      // their files
    size_t level = 0;      // of them within kLevel of the height
};

// The field's copy of the town: `field`'s models, `town`'s, each in its own world; the town's middle from the field's
// where it is placed now (townX, townZ - units, +x east, +z north as the .rsw's). The offset with the most twins (the
// same file, their places apart by it - within kNear), the medians of their offsets and heights; found when there are
// kTwins, kLevelShare of them at one height, and of kFiles within kMost (of kFewFiles within kMostFew)
Fit fit(const std::vector<Model>& field, const std::vector<Model>& town, float townX, float townZ);

// 3.0.27-beta.42 (R-B5FYPU, the owner on pay_fild01 20.12 «мост порезаный»: the field's bridge ended over the river at
// its edge, Payon's bank 4-5 cells past it; the warps pay_fild01 (333,360) -> payon (122,31) and back land on the two
// ends of the bridge, so the landing rule put Payon 32 GAT cells south of the field's copy of its bridge - two spans
// of 다리.rsm, exact twins of Payon's, too few for fit): a town by a field placed by its bridge - the field's models
// standing over its water (overWater) with twins in the town: the same file, turned alike (each axis within
// kBridgeTurn, a whole round aside; the scale aside - the field's spans narrower, one of Payon's mirrored). The
// offset with the most of them (each of the field's models once, within kBridgeNear of it), kBridgeTwins at the
// least, no other as many (a guess: a row of posts), within kReach; their heights within kLevel of their median.
// The census over the world sheet's 181 maps (956 pairs, the landing rule and fit as the game): pay_fild01 and Payon
// alone, both ways (Payon 0, +160 from the field)
constexpr size_t kBridgeTwins = 2;
constexpr float kBridgeNear = 2.0f;  // units, each way
constexpr float kBridgeTurn = 1.0f;  // degrees
Fit bridgeFit(const std::vector<Model>& fieldOverWater, const std::vector<Model>& town, float townX, float townZ);
// whether (x, z) of a map's world (units, +z north, its middle at 0) lies over its water: the ground's cell there
// (with a top) deeper than `level` on average (+y down)
bool overWater(const gnd::Ground& g, float level, float x, float z);

}  // namespace uagfx::twinfit
