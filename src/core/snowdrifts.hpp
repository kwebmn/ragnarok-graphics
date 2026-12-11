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

// How a drift lies by an obstacle, in cells: its reach on the lee side and before it (from the obstacle's face, a
// cell's half past its cell's middle), its width across the wind at the obstacle and how much it widens a cell
// downwind; how far a cell looks for obstacles. 3.0.25-beta.37 (the .36 check over the MCP 11.12: 3.2 and 1.1 lay
// two or three times the approved mock-up's, flat white): a wedge as the mock-up's, (1 - d / reach)^kSteep
constexpr float kLee = 2.2f, kWindward = 0.9f, kAcross = 0.7f, kWiden = 0.2f, kSteep = 1.6f;
constexpr int kReach = 3;
// The share of a full drift an obstacle heaps at a cell `along` cells downwind of it (before it: below 0) and `across`
// cells to the side - the drift's shape, before the place's variety
float heapOf(float along, float across);
// An obstacle lower than the cell by more than this (the world's units; water, a pit, a cliff's foot seen from its
// top) heaps no snow
constexpr float kLowerBy = 2.0f;
// The drifts' variety by place: the least share of a full drift where the map's broad noise is lowest
constexpr float kLeast = 0.12f;

// Each cell's drift, 0-1, row by row from y 0 (the south), as the .gat's: the highest any obstacle near it heaps there,
// the map's broad noise making it deep in some places and slight in others, lumpier along a wall, none on its paths
// (`tread` as trodden::Mask's, 0-255 a cell; empty or another size: none known) and on the obstacles' cells but those
// on an edge, which carry their highest neighbour's (the walls' and trunks' feet stand on them). Empty with no cells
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
// map's wind (holeG, holeUy). No snow lying (March's thaw): none of them
struct Look {
    float walls = 0.0f, posts = 0.0f, ripples = 0.0f, road = 0.0f, deep = 0.0f;
    float windX = 0.0f, windZ = -1.0f;
};
Look lookOf(bool walls, bool posts, bool ripples, int road, int heightPercent, float snowLying, Wind wind);
// What the log's «snowdrifts: on MAP» line tells, as flags (0 = nothing to tell): told again on the same map when
// they change. `waiting` = the drifts' cells wanted but not on the card yet (the walls, the posts and the roads none
// until they come - 11.12 prt_fild08 told «by the walls 0.00» with all on); the winter's depth is not a change
int toldOf(const Look& look, bool waiting, bool sunKnown);

}  // namespace uagfx::snowdrifts
