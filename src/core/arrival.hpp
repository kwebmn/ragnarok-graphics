#pragma once
// 3.0.29-beta.67 (the owner 1.01: «иногда когда выхожу с порталов то появляюсь передом к порталу и получается еффект
// что сново захожу в портал, можно ли так сделать чтобы я спиной от портала появлялся»): out of a portal with one's
// back to it. The server's word of another map (0x0091, 0x0092) has its cell alone; uaRO.exe keeps the cell and leaves
// the way the character stood as it came into the game (FUN_0057e9b0; FUN_005b71a0 stands it so): north on every map,
// its camera too - of the server's 3244 portals (1.01.2027) 731 have the way back right there, 1270 beside it. No
// Windows.
#include <functional>
#include <string>
#include <vector>

#include "core/reference_index.hpp"

namespace uagfx::arrival {

struct Trip {  // from a map to the cell of another, or of the same one (a tower's stairs)
    std::string from, to;
    int x = 0, y = 0;
};
struct Way {  // along the ground, one of the eight: east and north -1, 0 or 1; both 0: none
    int east = 0, north = 0;
    bool known() const { return east != 0 || north != 0; }
};

constexpr int kLands = 2;  // cells: a portal's landing and where one came by it
constexpr int kNear = 12;  // and the way back from there (2963 of the 3244 have one: 9 in 10 within 4 cells)
constexpr int kFree = 3;   // the way out lets one walk on so far, or another beside it is looked for
constexpr int kAhead = 12;  // of two alike the one free farther, as far as this
constexpr int kLonger = 3;  // aslant of the portal a straight way beside it free so much farther is taken
constexpr int kGone = 3;    // cells from where one came out: the keys held through the portal free again

// The portal one stands by there: the nearest one back to the map left, else the nearest at all - by an NPC's word (a
// dungeon's guard) the way back alone. None when the trip is no move of the map left's (a wing, a command, a Warp
// Portal's), or none stands near
const refindex::Move* portalAt(const Trip& trip, const std::vector<refindex::Move>& left,
                               const std::vector<refindex::Move>& there);

// The way out from it: straight away from the portal (aslant of it - a straight one beside that when it is free kLonger
// cells farther: a corridor's); where a wall is nearer than kFree cells (one landing in fourteen), the nearest to that
// of the ways up to a right angle aside that is free so far (of two as near the one free farther), else the freest of
// them. walks: whether a cell of that map is walked on
Way wayOut(const Trip& trip, const refindex::Move& portal, const std::function<bool(int x, int y)>& walks);

float lookOf(Way w);    // the camera's turn that way: degrees, 0 north, 90 east (the game's own)
float facingOf(Way w);  // the character's: 180 north, 90 east (its +0x38)

// What one walks by held through the portal - the keys or the stick, the mouse's button: backing into it, or north of
// one on the map's own view from above too. It does not walk one straight back in, till let go once or kGone cells away
class Held {
public:
    void came(const Trip& trip, const refindex::Move& portal);
    void forget() { on_ = false; }
    bool watching() const { return on_; }
    // Whether this moment's walk is left out. pushed: it is held; its way, a unit; the character's cell
    bool stops(bool pushed, double east, double north, int x, int y);
    // ... the walk to a cell, the one under the mouse
    bool stopsAt(bool pushed, int toX, int toY, int x, int y);

private:
    bool on_ = false;
    int x_ = 0, y_ = 0;
    double east_ = 0, north_ = 0;  // to the portal, a unit
};

}  // namespace uagfx::arrival
