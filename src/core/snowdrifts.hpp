#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/ground_way.hpp"

namespace uagfx::snowdrifts {

// 3.0.25-beta.35 (the owner 11.12 on the drifts page /docs/snow-drifts/: «по умолчанию рандомно надо как-то, где-то
// много, где-то мало», the posts «да», the trees «делаем», the road «опционально», the ripples «надо», the height
// «чтобы менялась»): the winter's snow heaped where the wind leaves it - along the feet of the walls, round the trees,
// the rocks and the cliffs (the cells one cannot walk on), a long tail on their lee side, a short one before them;
// round the posts and the lamps that stand on cells one walks on (their feet from the map's models). ground_life_ps
// shades the snow by the heaps' slopes and lays it up the walls' feet; the ground itself stays where it is. No Windows.

// The one wind a map's drifts lie by: its way along the game's world's ground (x, z; a unit long), by the map's name
// alone - mostly toward -z (the south, the side of the walls the game's camera sees from its usual place), turned up
// to kWindTurn degrees either side
constexpr float kWindTurn = 70.0f;
struct Wind {
    float x = 0.0f, z = -1.0f;
};
Wind windOf(const std::string& map);
// The map's own numbers for its drifts' variety (FNV-1a of its name, lower case)
uint32_t seedOf(const std::string& map);

// How a drift lies by an obstacle, in cells - 3.0.25-beta.38 (the .37 check over the MCP 11.12: narrow but faint, a
// third of the approved mock-up's white by the walls - a heap's share its width and its whiteness at once, cut by the
// cells' softening and the place's variety): by its place, the mock-up's own profile (coverOf) - white at the face of
// whatever reaches it, thinning to none at the reach. The reach a cell: kReachMean (the mock-up's 26 px at some 35 px
// a cell, a little under) by the wind - kLeeLonger on the lee side, kWindwardShorter before it (a smooth turn between
// by the way from the obstacle to the cell) - and by the place, kVarietyLeast to kVarietyMost (the mock-up's 0.45 to
// 1.35); kSteep the profile's power; how far a cell looks for obstacles
constexpr float kReachMean = 0.7f, kLeeLonger = 1.25f, kWindwardShorter = 0.8f;
constexpr float kVarietyLeast = 0.45f, kVarietyMost = 1.35f, kSteep = 1.6f;
constexpr int kReach = 3;
// A cell's drift's place in one float (a whole number under 2^24 - exact in the card's 32-bit texel): its distance
// (cells, from its middle to the nearest heaping obstacle's face; minus on an obstacle's edge cell - the way out to the
// nearest cell one walks on; -2 to 6, a 64th of a cell a step) and its reach there (cells, 0 none; 0 to 2, a 127.5th
// of a cell a step) - ground_life_ps unpacks each of its nine texels before weighing them
float packPlace(float distance, float reach);
void unpackPlace(float packed, float& distance, float& reach);
// ground_life_ps's fresh snow on a drift `distance` from the face of what heaps it, `reach` its reach there (here for
// the tests): 0.75 * min(1, 1.25 p), p = (1 - distance / reach)^kSteep - none with no reach (under 0.02)
float coverOf(float distance, float reach);
// An obstacle lower than the cell by more than this (the world's units; water, a pit, a cliff's foot seen from its
// top) heaps no snow
constexpr float kLowerBy = 2.0f;

// Each cell's drift's place (packPlace), row by row from y 0 (the south), as the .gat's: the distance to the nearest
// obstacle near it that heaps snow (the cells one cannot walk on beside one that one walks on, not lower than it by
// kLowerBy) and the reach there by its side and the map's broad noise (wide in some places and slight in others);
// none on its paths (`tread` as trodden::Mask's, 0-255 a cell, the reach eased off; empty or another size: none known)
// nor kReach and further from an obstacle; the obstacles' edge cells inside their face with the largest reach of the
// cells beside them that one walks on (the walls' and trunks' feet stand on them), their inner cells none. 3.0.27-beta.53
// (F105): none by the map's edge (groundway::awayFromEdge) - the files' last row is walked, the rock before it is not:
// a drift a cell wide lay along the whole edge. Empty with no cells
std::vector<float> field(const groundway::Heights& gat, const std::vector<uint8_t>& tread, Wind wind, uint32_t seed);

// A post's or a trunk's foot - where a model standing on the ground meets it
struct Foot {
    float x = 0.0f, z = 0.0f;
};
// A post: at least kPostTall high, its lowest fifth no more than kPostBase across either way, standing within
// kPostGround of the ground (the world's units)
constexpr float kPostTall = 12.0f, kPostBase = 6.0f, kPostGround = 3.0f;
// A model's placed points (x, y, z each, the file's places, up along -y): whether it stands as a post, and its foot
// (its lowest fifth's middle) and its lowest point's height (the largest y)
bool postOf(const std::vector<float>& xyz, Foot& foot, float& lowest);
// Each post's heap - a mound kPostHeap cells round its foot, a tail kPostTail cells downwind - into `heaps` (0-1 a
// cell, as field's); the feet in cells (x east, y north, a cell's middle at +0.5)
constexpr float kPostHeap = 0.5f, kPostTail = 1.0f;  // 3.0.25-beta.37: 0.9 and 1.8 twice the mock-up's
void addPosts(std::vector<float>& heaps, int w, int h, const std::vector<Foot>& feetInCells, Wind wind);

// The card's cells' texels, 4 floats a cell, row by row from y 0: trodden::texels' two (its first the tread and the
// roads' marks, its second the ground's height), the drift (field's; another size than the cells': none) and the
// posts' heaps (putPosts'; 0 till then). Empty with no cells
std::vector<float> texels(const std::vector<float>& trodden, const std::vector<float>& drifts);
// the posts' heaps (addPosts', a float a cell) into the texels' fourth floats; another number of cells: left as
// they are
void putPosts(std::vector<float>& texels, const std::vector<float>& heaps);

// How high the drifts stand by the snow lying (sourceRect.x, seasons Look snow: a normal winter's December 0.45,
// January 0.7, February 0.8, a snowfall's 0.25 on it): none under 0.2 (March's thaw), half a drift in December, all of
// it in February and in a snowfall - ground_life_ps's own, here for the tests
float heightBySnow(float snowLying);

// [effects] season_road_snow: the roads' snow as now (packed, season_roads), sunk below the snow round it, or with
// banks along its edges
enum RoadSnow { kRoadAsNow = 0, kRoadSunk = 1, kRoadBanks = 2 };
// The least and the most of [effects] season_drift_height, %
constexpr int kHeightLeast = 25, kHeightMost = 200;
// ground_life_ps's numbers for the drifts: the walls' (holeX) and the posts' (holeY) height 0 none - a full drift's
// share by the winter (heightBySnow) times the slider; the wind's ripples (holeH) 0-1; the road's kind (holeZ, a
// RoadSnow; 0 with no snow); `deep` the winter's share by the slider alone (holeF: the sunk road's, the banks'); the
// map's wind (holeG, holeUy). No snow lying (March's thaw): none of them. 3.0.25-beta.44 (the owner 11.12 on the
// ripples a map showed with going a few seconds later, «прикольно» - «1»): `roadRipples` 1 the ripples over the packed
// snow of the roads and the paths too (holeUz; [effects] season_road_ripples) - with the ripples alone
struct Look {
    float walls = 0.0f, posts = 0.0f, ripples = 0.0f, road = 0.0f, deep = 0.0f;
    float windX = 0.0f, windZ = -1.0f;
    float roadRipples = 0.0f;
};
Look lookOf(bool walls, bool posts, bool ripples, int road, int heightPercent, float snowLying, Wind wind,
            bool roadRipples = false);
// 3.0.25-beta.44 (the owner 11.12 «и 2»: nothing showing at a map's start and going): the ripples' share now (holeH) -
// they wait for the map's cells while the ways that leave them out are wanted (the roads, the paths, the drifts: none
// known till the cells come, 2-3 s after the map shows - the ripples lay on the streets and went), eased in with them
// (`waysEase`, the ways' own clock, trodden::WaysClock); none wanted, or the cells failed: whole at once
float ripplesNow(float ripples, bool waysWanted, bool cellsFailed, float waysEase);
// What the log's «snowdrifts: on MAP» line tells, as flags (0 = nothing to tell): told again on the same map when
// they change. `waiting` = the drifts' cells wanted but not on the card yet (the walls, the posts and the roads none
// until they come - 11.12 prt_fild08 told «by the walls 0.00» with all on); the winter's depth is not a change
int toldOf(const Look& look, bool waiting, bool sunKnown);

}  // namespace uagfx::snowdrifts
