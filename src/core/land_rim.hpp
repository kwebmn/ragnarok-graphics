// 3.0.27-beta.53 (F107, TestHD 22.12, hu_fild01's north on .52: the grey rock of the map's last rows against the grass
// of the land past them along one straight line; the census of the sheet's 180 rings: 18439 of the 25646 dry cells of our
// edge by the land over 12 of colour apart from it, on 112 of them - 1694 with the rim, the light of slopes alone): the
// land takes plain pictures alone (outskirts::plainPicture) - the ground's own go on over it a few cells first, each of
// its cells mirrored over the edge (no seam at it whatever the picture), dying out softly, the way wandering
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/gnd.hpp"

namespace uagfx::landrim {

struct Cell {  // the top of a cell of the ground as it is drawn: its picture, its corners' places in it, its lightmap
    int texture = -1;
    float u[4] = {}, v[4] = {};  // (x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)
    int lightmap = -1;           // its number in the ground it is of (none: -1)
};
using Shown = std::function<bool(int x, int y, Cell& out)>;  // false: no ground there to go on with
bool cellOf(const gnd::Ground& g, size_t at, Cell& out);     // g's cell's top (its .gnd's number); false: none
constexpr float kCells = 6.0f;   // how far it goes on, cells: from kLeast of it to kMost of it
constexpr float kLeast = 0.65f, kMost = 1.35f;
constexpr int kReach = 9;        // none past it

class Rim {
public:
    struct Quad {
        int x = 0, y = 0;  // a cell of the land
        Cell cell;         // what is drawn over it: its corners' places in the picture as they lie here
        int turned = 0;    // its corner k the ground's cell's k ^ turned (1 across, 2 down): so its lightmap's
    };
    // over the land's cells (`land`) of the square of `side` cells from (ox, oy)
    Rim(const Shown& shown, const std::function<bool(int x, int y)>& land, int ox, int oy, int side);
    std::vector<Quad> quads;
    // how much of it shows at a corner of the square's cells: 1 at the ground's edge, 0 where it ended
    float shows(int cx, int cy) const;

private:
    int ox_ = 0, oy_ = 0, side_ = 0;
    std::vector<float> shows_;  // (side + 1) x (side + 1); empty: none near
};

}  // namespace uagfx::landrim
