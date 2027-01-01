#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

namespace uagfx::shellmesh {

// 3.0.29-beta.63 (the owner 31.12: «там в помещениях и данжах не нравится потолок и стены которые дорисуются, надо
// сделать чтобы это нормально смотрелось как в обычном так и аниме режимах»): what the walls and the ceilings we give
// a room (core/room_shell.hpp) and the roof we give a cave (core/cave_shell.hpp) are made of alike - the makers'
// pictures measured, the light the makers laid on a floor, and the faces of a mesh drawn as the map's own ground is
// (the own ground's third mesh: terrain::Vertex, its pictures, its lightmaps' atlas).

struct Pixels {
    int width = 0, height = 0;
    const uint32_t* argb = nullptr;  // rows top down
};
using PictureOf = std::function<bool(int texture, Pixels& out)>;

enum Way : uint8_t { East, West, North, South, Down };  // a face looks along x +, x -, z +, z -, down

// a side of a cell: the way to its neighbour, the cell's two corners on it (gnd::Surface's order), the neighbour's two
struct Side {
    int dx, dy, a, b, na, nb;
    Way way;  // a wall there faces the cell
};
constexpr Side kSides[4] = {{1, 0, 1, 3, 0, 2, West},
                            {-1, 0, 0, 2, 1, 3, East},
                            {0, 1, 2, 3, 0, 1, South},
                            {0, -1, 0, 1, 2, 3, North}};

bool picturedBy(const gnd::Ground& g, int surface);  // it has a picture, none of the makers' black fillers
float upOf(const gnd::Cell& c);                      // the middle of its top, up positive

// ---- what a picture is like

struct Like {
    float mean[3] = {0.5f, 0.5f, 0.5f};
    float spread = 1.0f;     // of its texels round their mean
    float lines = 1.0f;      // how much more it changes one way than the other
    bool linesDown = false;  // its lines run down the picture (v)
};
constexpr int kSmall = 48;
// a part of a picture made small: kSmall a side, 3 floats each, 0 to 1
std::vector<float> smallOf(const Pixels& p, float u0, float v0, float u1, float v1);
Like likeOf(const std::vector<float>& small, int x0 = 0, int y0 = 0, int x1 = kSmall, int y1 = kSmall);
float lumaOf(const float rgb[3]);
// how much is drawn on it between two of its rows: its grain, and its parts against each other - a window or an
// ornament differs from the wall round it, bricks and their joints are alike from part to part
float drawnOn(const std::vector<float>& small, int y0 = 0, int y1 = kSmall);

// ---- the cells a shell stands over, and the light on them

struct Cells {
    int width = 0, height = 0;
    std::vector<uint16_t> of;  // a cell's room, 0 none
    std::vector<float> light;  // 3 a cell: the light on its room's floor there, spread
    std::vector<float> glow;   // 3 a cell: the light the makers added to it, spread - where the two are kept apart
    int at(int x, int y) const {
        return x >= 0 && y >= 0 && x < width && y < height ? int(of[size_t(y) * size_t(width) + size_t(x)]) : 0;
    }
};
constexpr float kGlow = 1.6f;  // a light the makers added, as light on a picture (they add it past the picture)
float lightOn(const gnd::Ground& g, uint32_t lightmap, float glow[3]);  // its brightness, its added light
// `apart`: the added light by itself (glow), else within `light`, little of its colour
void findLight(const gnd::Ground& g, Cells& c, bool apart = false);

// What a shell is lit and drawn by: the ground's lightmaps side by side and the number of the white one among them
// (addWhite's: a shell's colours are its whole light), the map's sun, the ground's corners as the game lights them
// ((width + 1) * (height + 1)); none: white
struct Lights {
    const terrain::Atlas& atlas;
    int white;
    const terrain::Sun& sun;
    const std::vector<uint32_t>& corners;
};
int addWhite(gnd::Ground& g);  // a lightmap of plain light after the ground's own, its number: BEFORE their atlas

// ---- what stands on them

struct Thing {  // a model
    float x = 0.0f, z = 0.0f;  // its middle, the file's places
    float radius = 0.0f;       // its half width
    float top = 0.0f;          // up positive
    bool holds = false;        // a pillar or a stalactite: a cave's roof comes down to it
    bool outer = false;        // a castle's building as seen from without: it stands under the sky
};

// ---- its faces: batches of terrain::kShell, seen from the room's side alone - each triangle runs so that
// (b - a) x (c - a) points to that side (own_ground::behindOf), in whatever order its corners are told

class Maker {
public:
    Maker(const gnd::Ground& g, const Cells& cells, const Lights& lights);
    Maker(const Maker&) = delete;
    float placeX(float cell) const { return (cell - halfW_) * zoom_; }
    float placeZ(float cell) const { return (cell - halfH_) * zoom_; }
    float slope(Way way) const { return slope_[way]; }  // the sun on a wall that faces so, against a floor's
    // the light at a corner of the grid: of its room's cells round it, less by its walls
    void lightAt(int x, int y, int room, float out[3], bool byWalls = true) const;
    void sunAt(float x, float y, float out[3]) const;  // the ground's own colour there, between its lit corners
    // four corners: 0 and 1 its one edge, 2 and 3 the other; (x, y) the cell it is over, `corner` the grid's corners
    // its light is taken at - rgb on the ground's colour there; `drawnTo`: the heights (the file's) its corners go to
    // as the eye comes up to them (own_ground::card::beamDrawn), none: it stays where it is
    void face(int texture, int x, int y, Way way, const float pos[4][3], const float uv[4][2], const float rgb[4][3],
              const int corner[4][2], const float* drawnTo = nullptr);
    // ---- a bent sheet's: its corners shared within a chunk
    int chunkOf(int x, int y) const { return (y / terrain::kChunk) * chunksWide_ + x / terrain::kChunk; }
    // between the cells' middles: the light on the floor there, the makers' added one by itself
    void lightOver(float x, float y, float light[3], float glow[3]) const;
    uint32_t vertex(int texture, int x, int y, const float pos[3], const float normal[3], const float uv[2],
                    const float rgb[3]);
    void triangle(int texture, int x, int y, uint32_t a, uint32_t b, uint32_t c);  // seen from its normals' side
    // `rooms`: whose faces each of its chunks holds - a room's chunks are its own, whatever its neighbours; 0 a sheet's
    terrain::Mesh mesh(std::vector<uint16_t>* rooms = nullptr) const;

private:
    struct Part {
        std::vector<terrain::Vertex> vertices;
        std::vector<uint32_t> indices;
    };
    Part& partOf(int room, int x, int y, int texture);
    const Cells& cells_;
    std::vector<uint32_t> sun_;  // the grid's corners' colours, each its own or the nearest lit one's
    float halfW_, halfH_, zoom_;
    int chunksWide_;
    std::map<std::pair<int, int>, std::map<int, Part>> chunks_;  // by the room, then the chunk
    std::array<int, 3> lastOf_{-1, -1, -1};  // the part asked for last: its room, its chunk, its texture
    Part* last_ = nullptr;
    float white_[2] = {0, 0};
    float slope_[5] = {1, 1, 1, 1, 1};
};

}  // namespace uagfx::shellmesh
