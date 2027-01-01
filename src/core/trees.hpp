#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "core/game_camera.hpp"

namespace uagfx::trees {

// 1.7, the trees of the living world: a draw of leaves (core/foliage.hpp) is lit as a round crown (tree_volume), lit
// through on its sunward edge (leaf_light) and given a shade of its own and the season's colours (tree_tints) -
// shaders.cpp leafLight(), from these numbers.
// 3.0.25-beta.7 (the seasons page's 10, 11): Blossom - spring's, some crowns whole white to pink; AutumnFull - the
// bright autumn's (shown alone: seasonOf never gives it), most crowns turned whole, each its own colour
enum class Season { Green, Autumn, Rime, Blossom, AutumnFull };

// The map's trees by the month (1-12): rime in Lutie all year, autumn colours from September to November where the
// trees are of the kind that turns (not the desert's palms, the jungle, the dead woods of Niflheim).
Season seasonOf(const std::string& map, int month);
// 3.0.25-beta.4: the season the crowns show - the winter's rime beyond Lutie's a part of the seasons on the map
// ([effects] seasons, off by default as new looks are; the crowns' own tree_seasons is on for most), Lutie's all-year
// rime and autumn's crowns as before
// 3.0.25-beta.7: the blossom with the seasons and its box ([effects] season_blossom) alone, autumn bright with its own
// ([effects] season_autumn)
Season shown(Season season, const std::string& map, bool seasonsOn, bool blossom = false, bool brightAutumn = false);
int monthNow();  // the computer's calendar, 1-12
// 1.20: a map whose land has no seasons - the desert's, the jungle's, the dead woods', the tropics'
bool evergreen(const std::string& map);

struct Shade {
    float tint[3] = {1.0f, 1.0f, 1.0f};    // multiplies the leaves' colour: each tree its own
    float autumn[3] = {1.0f, 1.0f, 1.0f};  // the colour the leaves turn to (times their brightness) ...
    float autumnAmount = 0.0f;             // ... and how much, 0-1
    float rime = 0.0f;                     // white on the crown's top, 0-1
    // 3.0.25-beta.7: the turned colour over the whole crown (the bright autumn's, the blossom's), not in patches; the
    // blossom's lit paler
    bool whole = false, blossom = false;
};

// The shade of the tree whose crown is about (x, z) of the world: smooth over the world (value noise about every 14
// units), so a crown keeps it as the camera turns, and trees apart differ.
Shade shadeAt(float x, float z, Season season);
// 3.0.25-beta.7: leafLight's r3 - how much turned (0-1) in patches; a whole crown's 1 over it, the blossom's 2 over
float packTurn(const Shade& s);
// 3.0.25-beta.7: the season's word for the log ("green", "autumn", "rime", "blossom", "bright autumn")
const char* word(Season s);

// 3.0.25-beta.4 (the owner 9.12 «делай все» - the seasons page's 7, [effects] season_tree_snow): the snow on the pines'
// tiers and the crowns' tops (leafLight) by the snow lying on the ground (seasons::Look snow, 0-1) - none under 0.2 (a
// frost, a light winter's first patches), whole from 0.6
float snowCapsOf(float snow);
// leafLight's r5: the rime (0-1, kept under 1 - its fraction) and the tiers' snow in kCapsSteps steps, twice their
// count (the shader: steps = floor(r5 / 2), rime = r5 - 2 steps); 3.0.29-beta.65: with such a snow its tone in 128s
// (seasons::snowTone)
constexpr int kCapsSteps = 32;
float packRimeAndCaps(float rime, float caps, uint32_t tone = 0);

// 3.0.4-beta.18 (the user: «когда кручу камеру деревья меняют текст[уру]»): where a draw of leaves lies in the world -
// its vertices (x, y, z, rhw first, `stride` bytes apart) turned back by the camera (view -> world, row vectors) and
// their mean taken: the same from every side. Before, its box on the screen, the middle at the mean depth, went round
// the crown as the camera turned, up to 6 units - and its shade with it. False: no vertex in front.
bool crownPlace(const uint8_t* vertices, size_t stride, uint32_t count, const float viewToWorld[12],
                const camera::Projection& p, float& x, float& z);

// How strongly the leaves are lit through: low sun (long shadows) the most; none in the night (night 0-1).
float throughLight(float shadowLength, float night);

}  // namespace uagfx::trees
