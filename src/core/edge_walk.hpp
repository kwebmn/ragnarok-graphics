#pragma once
// 3.0.27-beta.16 (RO Classic+ idea 22: «щелчок за краем — к выходу, потом дальше в ту же точку»; the owner 16.12:
// «идеи хорошие, можно сделать все»): a click past the map's edge - on the neighbouring maps' land the near ring draws
// there, or on the black - walks the character to the warp on that side and, once over it, on to the same spot on the
// next map, as RO Classic+'s seamless maps walk on across the seam (theirs with their server's help; ours the game's
// own walking, a leg at a time). [interface] edge_walk, off. No Windows here.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "core/reference_index.hpp"
#include "core/walk_path.hpp"

namespace uagfx::edgewalk {

enum class Side : uint8_t { None, West, East, South, North };

constexpr int kMostOff = 400;    // cells past the edge a click may lie (a next map's far side at most)
// A warp this near a side's edge leads across it (uAthena's warps 17.12: the fields' exits stand up to 35 cells in),
// its landing this near the next map's facing edge (a dungeon's or a house's door lands deep inside its map; of the
// 1005 warps by an edge 3 field-to-field links land farther, none of them across the edge)
constexpr int kExitReach = 40;
constexpr int kLandingReach = 80;
constexpr int kStep = 14;        // cells asked of the server at a time: its path search goes 32 steps at most
constexpr int kAskAgain = 4;     // the next leg asked this near the cell asked last
constexpr uint64_t kStillMs = 800;    // standing this long after an ask: asked again (refused, or ended short)
constexpr uint64_t kStuckMs = 6000;   // no nearer to the goal this long: given up
// 3.0.27-beta.17: a wall cell with none walked on this near - the land past the path (a click on the rock beside it
// stays the game's: it walks to the nearest walked cell)
constexpr int kWallDepth = 2;

// The cell the mouse's ray points at past the map's edge: the ray as the game's pick has it (core/ground_pick:
// origin x, y, z, then direction; y the height, up along -y), the ground's cells across (w) and down (h), a cell's
// side, the height the ray is cut at (the character's feet) - the cell there in the game's cells (x as the pick's, y
// its z index); false: the ray does not come down to that height in front of the eye, the cell is on the map (the
// game's own pick's), farther than kMostOff past it, or no ground known
bool pastEdge(const float ray[6], int w, int h, float size, float ground, int& x, int& y);
// The middle of the map's cell nearest the cell (x, y) - itself when on the map - in the world's places (x, z), as the
// pick lays the cells: where the cut's height is read (the ground's at the map's edge by the foot)
void placeOf(int w, int h, float size, int x, int y, float& wx, float& wz);

// Which edge a cell off the map lies past: the axis it is farther out on (a corner's); None on the map
Side sideOf(int x, int y, int w, int h);

// The warp to take toward a cell past the edge: of the map's warps to another map those within kExitReach cells of
// that side's edge whose landing lies within kLandingReach of the next map's facing edge (`sizeOf` gives a map's
// cells across and down; not known - not looked at) - `reachable` (when given) those the character walks to from
// where it is - the one nearest the cell along the edge and to the edge itself; past a corner the other side's when
// the farther one has none
struct Exit {
    refindex::Warp warp;
    Side side = Side::None;
};
using SizeOf = std::function<bool(const std::string& map, int& w, int& h)>;
std::optional<Exit> exitToward(const std::vector<refindex::Warp>& warps, const std::string& map, int w, int h, int x,
                               int y, const std::function<bool(int, int)>& reachable = {},
                               const SizeOf& sizeOf = {});

// 3.0.27-beta.17 (the owner's check on gef_fild07 17.12: Geffen the ring draws past the exit stands on the field's own
// cells, its painted copy - the game's pick finds one there): the warp to take toward a cell of the map's own past an
// exit - of the sides whose edge lies within kExitReach of it, the nearest first (the other by a corner when that one
// has none), the exit of exitToward's rules standing farther from that edge than the cell; none off the map
std::optional<Exit> exitBeyond(const std::vector<refindex::Warp>& warps, const std::string& map, int w, int h, int x,
                               int y, const std::function<bool(int, int)>& reachable = {},
                               const SizeOf& sizeOf = {});
// Whether the cell lies deep in the walls: neither it nor any cell within kWallDepth walked on (`walked`: the map's
// cells; off the map none)
bool deepInWall(int x, int y, const std::function<bool(int, int)>& walked);

// The same spot on the next map (its cells tw x th; 0 not known: not kept on it), the cell (x, y) of ours past
// `side` - as the near ring lays the next map there: `landing` (3.0.27-beta.8, [view3d] seams_by_portals) the warp's
// landing on the warp; else their edges touching, the warp beside its landing along the edge (3.0.24-beta.63) - a
// cell of the map's own then (3.0.27-beta.17, the map's own land drawn there) the landing itself
walkpath::Cell onNext(const refindex::Warp& warp, Side side, int w, int h, int x, int y, int tw, int th, bool landing);

// The cell to ask the server for along `path` (the character's cell first, the goal last): kStep cells on, the goal
// when nearer; {-1, -1}: no path
walkpath::Cell nextAsk(const std::vector<walkpath::Cell>& path);
// Whether to ask now: none asked yet; the character within kAskAgain cells of the cell asked, it not the goal (the next
// leg before this one ends); standing kStillMs after the ask
bool askNow(walkpath::Cell asked, walkpath::Cell goal, walkpath::Cell player, bool walking, uint64_t sinceAsk);

// How near to the goal the character has come: stuck once no nearer for kStuckMs
struct Progress {
    int best = -1;
    uint64_t at = 0;
    bool stuck(int distance, uint64_t now);
};

}  // namespace uagfx::edgewalk
