#pragma once
#include <cstdint>
#include <vector>

#include "core/config_choices.hpp"
#include "core/ground_way.hpp"
#include "core/walk_path.hpp"

namespace uagfx::trodden {

// 3.0.29-beta.66 (the live check of .65, 1.01: the snow an even sheet on prt_fild08 - no roads, drifts, ripples nor
// waves in it): which of the effects are laid by a map's cells. One rule for the driver, which sends the map's warps
// without which no cells are made, and for both renderers, which ask for them. Of the effects as they are drawn
// (effect_groups::effective's), never as the file has them: under a set for the card the file's own are not looked at,
// and the driver asked by them - for everyone on the automatic set the winter's roads never came
struct CellUse {
    bool paths = false;   // the trodden paths and the grass thinned on them (a map where grass grows)
    bool drifts = false;  // the winter's drifts by the walls and round the posts, its roads' kind
    bool winter = false;  // the winter's ways: its roads, paths, roofs, drifts, the snow's waves
    bool meadow = false;  // the winter's 3D grass (the cells tell a map's grass from its roads)
    bool any() const { return paths || winter || meadow; }
};
CellUse cellUse(const EffectSettings& drawn);

// 3.0.25-beta.3 (Reddit 9.12 - a player's remake: «created paths connecting the map portals ... whenever there's a
// Y-shaped intersection, I make the paths more subtle by blending them with the grass»; the owner «бери все»): the
// paths players tread between a map's warps. Each warp walked to from the others over the walked cells, the farthest
// apart first; a cell some way crossed before costs 0.7 of a fresh one to cross again (people keep to a path that is
// there), so the later ways join the earlier ones into trunks that fork toward their warps. A cell's tread grows with
// the ways over it, each by its length against the longest's (a short way between two near warps a little) - a
// fork's branches fainter than its trunk -, then widened to its sides and softened. No Windows here.

constexpr int kJoin = 4;       // warps within this many cells of one before: one end (a map's exit is often two)
constexpr int kMostEnds = 16;  // the ends a map's paths join at the most
constexpr int kAllPairs = 6;   // up to this many ends each joined to each; more: each to its kNearest nearest
constexpr int kNearest = 3;

struct Mask {
    int w = 0, h = 0;
    std::vector<uint8_t> tread;  // a cell's, row by row from y 0 (south): 0 none .. 255 a road
    uint8_t at(int x, int y) const {
        return x >= 0 && y >= 0 && x < w && y < h && tread.size() >= size_t(w) * size_t(h)
                   ? tread[size_t(y) * size_t(w) + size_t(x)]
                   : 0;
    }
};

// The map's paths: `cells` its walked cells (walkpath::cellsOf), `warps` its warps' cells (x east, y north) - each on
// its nearest walked cell within 3; none left out of the mask's size, all 0 with fewer than two ends. `road`: 1 a
// cell of a road the map's makers painted (its ground's own texture not green: sand, paving - MapWorld's bare cells),
// row by row as the cells; empty: none known
Mask build(const walkpath::Cells& cells, const std::vector<walkpath::Cell>& warps, const std::vector<uint8_t>& road = {});

// A .gat cell's side in the game's world: cell (x, y)'s middle at ((x + 0.5) - w / 2) * kCellSide on the world's x,
// ((y + 0.5) - h / 2) * kCellSide on its z (the game's own, as the walk arrow finds the player's cell)
constexpr float kCellSide = 5.0f;

// 3.0.25-beta.15 (the owner 10.12 «при загрузке кстати более белее и потом становится серее»): the map's cells reach
// the card 2-3.5 s after its world shows (the renderers' TroddenWorker waits for MapWorld's bare cells) - till then
// ground_life_ps has no ways: the paved town under the whole white snow, then its roads packed at once. The ways
// they bring (the winter's roads, the roofs, the paths) eased in over kWaysEase from the first frame they are
// there: how much of them `seconds` after it (0-1, smooth)
constexpr float kWaysEase = 3.0f;  // 3.0.25-beta.16: was 1.5 s (Geffen's paving all road: greyer at once)
float waysIn(double seconds);
// A renderer's: the moment its map's cells came (`cellsUp` this frame, `now` its clock in seconds) - gone with
// them (a map loaded anew), eased in again from their coming
struct WaysClock {
    double since = -1.0;     // when the cells came (-1: not here)
    double without = -1.0;   // when the frames without them began - a map's first
    double cameAfter = 0.0;  // how long after that they came (the log's)
    bool cameNow = false;    // in this frame
    float at(bool cellsUp, double now);
};
// The tread at the game's world x and z, between the cells' middles (bilinear), 0-1; 0 off the mask
float treadAt(const Mask& m, float worldX, float worldZ);
// [effects] trodden_grass: whether the grass about the game's world x and z is trodden away - its tread over a
// threshold between kThinFrom and kThinFrom + kThinSpread by its place (the same place the same each time), so the
// grass at a path's edge thins unevenly, none on its middle
constexpr float kThinFrom = 0.35f, kThinSpread = 0.35f;
bool thinned(const Mask& m, float worldX, float worldZ);
// [effects] trodden_paths: the card's texels - 2 floats a cell, row by row from y 0: its tread 0-1 and its ground's
// height (the world's y, up is -y: the mean of the .gat's corners, the game's own height there); empty when the
// heights are another map's (another size). 3.0.25-beta.4: `road` as build's (1 a road the map's makers painted) -
// such a cell's tread + 2 (the winter's roads under trodden snow); another size than the mask's: none marked.
// 3.0.25-beta.17: past each 4 the painted roads' soft edge there, a 255th of it each. The shaders take them apart:
// waysAt, roadSoftAt, the 3D grass's roadRest
// 3.0.27-beta.51: `soft` - the roads the soft edge is made of (paintedRoads); null: `road` itself
std::vector<float> texels(const Mask& m, const groundway::Heights& heights, const std::vector<uint8_t>& road = {},
                          const std::vector<uint8_t>* soft = nullptr);

// 3.0.27-beta.51 (F95, the winter check of 22.12: El Mes Plateau, Einbroch's and Rachel's fields under a grey packed
// snow with the rock through it in dark specks, cut straight along the map's edge - 0.7 to 1.0 of their walked ground
// is not green, a road's all of it; of prt_fild08's a quarter): the roads people tread of the cells whose own texture
// is not green (`bare`, MapWorld's). In a town as they are, its streets. In the wild the walked ones, with the small
// things standing on them (kOnRoad of a cell's eight neighbours the road's) - none where more than kLandBare of the
// walked ground is bare: that is the land, not a road. Another size than the cells': empty, none known
// 3.0.27-beta.53 (F105: a road's side along every edge of Alberta, Geffen, Umbala, Amatsu): nor is the files' frame a
// town's street - the cells not green nobody walks from the map's edge in to its land, kFrameDeep of them at most;
// before a street that ends at it the street goes on; a town's bare land out to the edge as it was
constexpr float kLandBare = 0.5f;
constexpr int kOnRoad = 5, kFrameDeep = 8;
std::vector<uint8_t> paintedRoads(const std::vector<uint8_t>& bare, const walkpath::Cells& cells, bool town);

// 3.0.25-beta.17 (the desktop check of .16, 10.12: the field road's edge still in its tiles' steps): the painted roads'
// cells blurred kRoadSoft cells about (a Gaussian's sigma; the map's edge carried on outward), 8 bits a cell - the
// shaders pack the winter's snow where the blend of the four cells round a point passes kRoadLevel (ground_life_ps:
// its edge as smooth as the blur, whatever the tiles' steps; a road a tile wide whole along its length)
constexpr float kRoadSoft = 1.2f, kRoadLevel = 0.38f;
// 3.0.27-beta.53 (F105): the files' frame by a map's edge, walked and black on most fields - no road of its own; the
// soft edge runs on over it as it is there, the roads' look fades out (groundway::awayFromEdge; .51 faded the share
// itself, a road's side drawn along the whole edge of the towns)
constexpr int kRoadFrame = 3;

}  // namespace uagfx::trodden
