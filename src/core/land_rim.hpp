// 3.0.27-beta.53 (F107, TestHD 22.12, hu_fild01's north on .52: the grey rock of the map's last rows against the grass
// of the land past them along one straight line; the census of the sheet's 180 rings: 12236 of the 25453 dry cells of
// our edge by the land over 12 of colour apart from it, on 96 of them - 1493 on 17 with the rim, the light of slopes
// and the makers' painted shadows alone): the land takes plain pictures alone (outskirts::plainPicture) - the ground's
// own go on over it a few cells first, each of its cells mirrored over the edge (no seam at it whatever the picture),
// dying out softly, the way wandering
// 3.0.27-beta.64 (F157): where it is told what the ground's makers would lay there (core/as_laid), that instead of the
// mirrored cell's picture, in its light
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
    bool cliff = false;          // in a cliff's picture (cliffPictures)
};
using Shown = std::function<bool(int x, int y, Cell& out)>;  // false: no ground there to go on with
bool cellOf(const gnd::Ground& g, size_t at, Cell& out);     // g's cell's top (its .gnd's number); false: none
// By g's pictures: whether it is a cliff's - most of its cells' tops over kSteep high. 151 fields: the hills' and the
// cliffs' pictures from 46 % of their cells on, the plain ground's under 40. map, maps: the map each cell is of, of how
// many (one lays the other's cliffs flat, Prontera its field's) - told by each alone, `maps` times g's pictures
std::vector<uint8_t> cliffPictures(const gnd::Ground& g, const std::vector<int16_t>& map = {}, int maps = 1);
constexpr float kSteep = 6.0f;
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
    // over the land's cells (`land`) of the square of `side` cells from (ox, oy). opens (core/seam_rim; null: wherever
    // the ground ends): whether it goes on from the ground's cell (x, y) over its side to the land's (nx, ny)
    using Opens = std::function<bool(int x, int y, int nx, int ny)>;
    // the picture at the land's cell (x, y), (ex, ey) the ground's nearest to it: out's texture and its corners' places
    // in it as they lie there (its light not asked); false: not told
    using Laid = std::function<bool(int x, int y, int ex, int ey, Cell& out)>;
    Rim(const Shown& shown, const std::function<bool(int x, int y)>& land, int ox, int oy, int side,
        const Opens& opens = nullptr, const Laid& laid = nullptr);
    std::vector<Quad> quads;
    // how much of it shows at a corner of the square's cells: 1 at the ground's edge, 0 where it ended
    float shows(int cx, int cy) const;

private:
    int ox_ = 0, oy_ = 0, side_ = 0;
    std::vector<float> shows_;  // (side + 1) x (side + 1); empty: none near
};

}  // namespace uagfx::landrim
