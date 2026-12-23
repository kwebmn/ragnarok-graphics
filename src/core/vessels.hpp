#pragma once
// 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки. что думаешь?», then «делай» on
// the proposal - ships far out at sea, never into the map's own water; a boat a lake or river with room; 3D view):
// the game's own ships and boats under way. Ships sail straight voyages over the open sea round a map (where the sea's
// frame lies over land sunk under the water, outskirts::seaFrame), coming out of the haze and going into it; boats
// keep to the map's own lakes and rivers, off their shores, the cells players walk and the map's models, going from
// one spot to another and resting between. Both sway on the water.
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

namespace uagfx::vessels {

// A model of the game's as the .rsw names it (CP949, under data\model\), how it lies at no turn and how it goes
struct Kind {
    const char* file;
    float bow;    // its bow's way at no turn: degrees, atan2(z, x) of the file's places
    float draft;  // its bottom under the water at scale 1 (as the maps moor it: alberta's galleon 7, amatsu's 15)
    float scale;
    float speed;  // units a second
    float length;  // its length at `scale`
};
constexpr int kShipKinds = 3, kBoatKinds = 3;
extern const Kind kShips[kShipKinds];  // Alberta's galleon, Izlude's ship, Moscovia's oared ship
extern const Kind kBoats[kBoatKinds];  // Ayothaya's rowboat, the lighthouse island's twin canoe, Comodo's catamaran
// the turn (rsw rot[1], degrees) that puts the kind's bow along the way (x, z)
float yawFor(const Kind& k, float wayX, float wayZ);

// The open sea round a map: squares of kSeaStep cells from the cell (x0, y0) of the map's grid (past its edges too) -
// 1 where the sea's frame lies (a square's middle in one of its triangles) over land wholly kSeaDepth or more under the
// water (every triangle of `land` - the map's outskirts and the near ring's neighbours - touching the square), off the
// map's own rectangle. No triangle of the land there: not open (a neighbour's real ground, or nothing known)
constexpr int kSeaStep = 8;
constexpr float kSeaDepth = 4.0f;
struct SeaGrid {
    int x0 = 0, y0 = 0, width = 0, height = 0;  // the first square's first cell; squares across and down
    int mapW = 0, mapH = 0;
    float zoom = 10.0f;
    std::vector<uint8_t> open;
    // 3.0.24-beta.132: each open square's distance to the nearest one not (land, the map, past the frame) - chamfer
    // 3-4 in thirds of a square
    std::vector<uint16_t> room;
    // 3.0.27-beta.58 (F119: the sea past the edges goes from one sea's level to another's): the frame's level at each
    // square's middle (up along -y), NaN none
    std::vector<float> level;
    bool openAt(float x, float z) const;   // the file's places (x, z; the map's middle 0)
    float levelAt(float x, float z) const;  // between the middles of the four squares round it that know it; NaN none
    bool clearAt(float x, float z) const;  // its square and the eight round it open
    float roomAt(float x, float z) const;  // units of open sea round it (to the nearest edge of a square not), 0 none
    size_t openCount() const;
};
// 3.0.24-beta.132 (the owner: «и учти чтобы корабли не врезались»): `models` (the map's and the near ring's, may be
// null) - every square a model's triangle touches that reaches within kMastHeight over the water no sea (a neighbour's
// pier, a rock, a moored ship); one higher up (a cliff's top, a bridge's deck) none
constexpr float kMastHeight = 300.0f;  // the galleon's masts 229 and some
SeaGrid seaOf(const terrain::Mesh& land, const std::vector<float>& frame, int mapW, int mapH, float zoom,
              const terrain::Mesh* models = nullptr);

// A ship's voyage: from where it comes out of sight to where it goes out of it, in a straight line kOffLand or more
// off any land all the way (SeaGrid::roomAt every kSample), passing the eye kNearest-kFarthest off (that point as
// open); `reach` the sight's end (the 3D view's sight and some). kVariants ways tried for a voyage by the seed, the
// slot and its number; the first that comes out of and goes into sight at both ends and meets no voyage of `others`
// (kGapAcross apart while both sail). 3.0.24-beta.132 (the owner on .131, R-PJA97A: «горы возле корабля смотрятся не
// очень. сам корабль возможно имеет смысл где-то дальше в море нарисовать» - .131's way clear by one square of 80 and
// 300 off the eye took Izlude's ship into a strait between two cliffs of the land past the edge): out at sea - 300 off
// every land, 600-1200 off the eye; 48 ways a voyage (the real maps offline: cmd_fild02's beach 7 of 20 voyages found,
// 1144 off the eye; alberta's piers 20 of 20, 1045; the strait of the report none)
constexpr float kNearest = 600.0f, kFarthest = 1200.0f;
constexpr float kOffLand = 300.0f;
constexpr float kSample = 40.0f;
constexpr int kVariants = 48;
constexpr float kGapAcross = 450.0f;
constexpr float kShipFade = 0.06f;  // of a voyage at each end it comes out of the haze and goes into it
struct Voyage {
    int kind = 0;
    float from[2] = {0, 0}, to[2] = {0, 0};  // x, z of the file's places
    double begun = 0.0;                       // the clock's seconds at its start
    double hold = 0.0;  // 3.0.24-beta.132: seconds it lies at `to` once there - at anchor, its way on not clear yet
    double seconds() const;  // its sailing's at its kind's speed
    double end() const;      // begun, its sailing and its hold
};
bool voyageOf(const SeaGrid& sea, uint32_t seed, int slot, int64_t number, float eyeX, float eyeZ, float reach,
              double begun, const std::vector<Voyage>& others, Voyage& out);
// 3.0.24-beta.132 (the owner: «и не пропадали близко к игроку»): a ship at (x, z) sailing `heading` (atan2(z, x))
// whose voyage ends in sight (the eye went toward it) sails on - from there, the least turn (kTurnStep at a time,
// either way, kTurnsMost of them at most) whose way goes out of sight kOffLand or more off any land, clear of
// `others`
constexpr float kTurnStep = 0.2617994f;  // 15 degrees
constexpr int kTurnsMost = 6;
bool voyageOn(const SeaGrid& sea, int kind, float x, float z, float heading, float eyeX, float eyeZ, float reach,
              double begun, const std::vector<Voyage>& others, Voyage& out);
struct Placed {
    float pos[2] = {0, 0};  // x, z of the file's places
    float heading = 0.0f;   // radians, atan2(z, x) of its way
    float fade = 0.0f;      // 0 at its ends, 1 between
};
bool shipAt(const Voyage& v, double seconds, Placed& out);  // false before it and after it (its hold at `to`)
bool clear(const Voyage& a, const Voyage& b);

// The map's lakes and rivers a boat may keep to: its water's bodies (terrain::waterFlat's wet cells, four ways joined)
// with room - cells kRoom or more from anything else (dry land, a cell of `keepOff`, the map's edge); not one within
// kSeaBand of an edge where `sea`'s open sea lies just past it (kSeaStep and a half cells out: the ships' -
// 3.0.24-beta.133: .131 gave every body at the edge of a map with a sea's frame to the ships, and payon, prt_fild08 and
// umbala, the sea drawn in the world sheet's gaps round them, had their rivers left with no boat). The kLakesMost
// biggest, at least kLeastRoom cells of room each (the real maps 1.12: prt_fild08's river in four pieces of 24-229,
// payon's 1184, prt_fild04's lake 13530 - a puddle of a few cells no boat's). `keepOff` (width x height, may be empty): cells no boat goes - players
// walk there, a model of the map's stands over them
constexpr float kRoom = 5.0f;  // cells: half the longest boat (86) and some
constexpr int kSeaBand = 4, kLakesMost = 4, kLeastRoom = 40;
struct Lake {
    int x0 = 0, y0 = 0, width = 0, height = 0;  // its water's box (cells of the map's grid)
    std::vector<uint8_t> room;                   // width x height: 1 a cell of room
    std::vector<uint32_t> roomCells;             // their indices into the map's grid (y * mapW + x)
    int mapW = 0;
    int cells = 0;                               // its water's
    float deepest[2] = {0, 0};                   // its roomiest cell's middle (cells)
    bool inRoom(float cx, float cy) const;       // cells of the map's grid, fractional
};
std::vector<Lake> lakesOf(const gnd::Ground& g, float level, float waveHeight, const SeaGrid& sea,
                          const std::vector<uint8_t>& keepOff);

// A boat on a lake: it turns to a spot of room it sees straight (every point of the way in room), goes there - eased at
// both ends -, rests kRestLeast-kRestMost seconds (now and then kLongRest), and again; its places in cells of the map's
// grid. The way is the straight line itself: the bow turns toward it at kTurn while the boat sets off
constexpr float kTurn = 0.6f;  // radians a second
constexpr float kLegLeast = 3.0f, kLegMost = 30.0f;  // cells a leg
constexpr float kRestLeast = 3.0f, kRestMost = 12.0f, kLongRest = 30.0f;
struct Boat {
    float at[2] = {0, 0};      // cells
    float heading = 0.0f;      // radians, atan2(y, x) of the cells' grid (= of the file's places)
    float from[2] = {0, 0}, target[2] = {0, 0};
    float rest = 0.0f;         // seconds left at rest
    uint32_t seed = 0, leg = 0;
    bool going = false;
};
Boat boatOn(const Lake& lake, uint32_t seed);
void stepBoat(const Lake& lake, float speedCells, float dt, Boat& b);

// How a vessel sways on the water: lifted (units, up along -y: + down) and tipped about its length and its beam
// (degrees), slower and less for a ship
struct Sway {
    float heave = 0.0f, pitch = 0.0f, roll = 0.0f;
};
Sway swayOf(bool ship, double seconds, uint32_t seed);

}  // namespace uagfx::vessels
