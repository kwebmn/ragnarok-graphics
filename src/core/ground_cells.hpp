#pragma once
#include <cstddef>
#include <functional>
#include <vector>

#include "core/seams.hpp"
#include "core/terrain.hpp"

namespace uagfx::ground_cells {

// 2.2.1: where the map's own ground is - for each cell of it, from the last frame's ground triangles
// (core/seams.hpp's), the heights its own faces span (the cliffs' walls left out). The grass grows on a green pixel
// only when it lies on that ground: umbala's wooden decks and bridges, green as they are, stand above it and grew
// grass and flowers.
struct Grid {
    float originX = 0.0f, originZ = 0.0f;  // the world's place of cell (0, 0)'s corner
    float side = 0.0f;                     // a cell's side (world units); 0: no grid
    int width = 0, height = 0;             // cells
    std::vector<float> span;               // width * height pairs, row by row: the lowest and the highest y, or
                                           // lowest > highest: no ground there
    // 3.0.24-beta.120 (the owner: «трава когда ходишь блымает» - the 3D grass found its height on the frame's picture,
    // a pixel up or down each frame): each cell's corners' heights (y) from its own faces - 4 a cell, row by row: x0 z0,
    // x1 z0, x0 z1, x1 z1 - kNoCorner where not known (no ground, a bed, a corner no face names)
    std::vector<float> corners;
};
constexpr float kNoCorner = 1e30f;
bool cornersKnown(const Grid& g, int x, int z);
// 3.0.27-beta.79 (F188: after a change of map tufts hung in the air for good): what a root over a cell is to do. The
// ground there; ground where no grass grows (dropWhere's: paving, a hall's floor, a trodden path) - none stands, one
// that stood withers; none of its ground noted (the game draws its far ground one frame in eight, a cell off the
// grid) - not known: as it was. Both of the last two have the lowest over the highest, told apart by the lowest: over
// kBareFrom bare (meadow_roots_ps has the same number)
constexpr float kNotNoted = 1e30f, kBareFrom = 1.5e30f, kBare = 2e30f;
enum class Stands { Ground, Bare, NotNoted };
Stands standsOn(const Grid& g, int x, int z);
// Any cells at all: a new map has none until its ground is noted or read (the last map's go with it), and the 3D
// view's grass waits for them - its roots would stand on what the picture happens to show there
bool known(const Grid& g);
// For the card, row by row 4 floats a cell: the lowest and the highest y (the span's - the readers of .rg as before),
// then the corners over the lowest as two halves each (x0 z0 | x1 z0, x0 z1 | x1 z1: low 16 bits the first) - or both
// all ones (a NaN) when the corners are not known
std::vector<float> packed(const Grid& g);
// The card's twin of the decode (meadow_roots_ps): the corners' heights from the lowest and the two packed floats
void unpackCorners(float lowest, float b, float a, float out[4]);

constexpr int kMostSide = 256;  // cells a side at most: the texture's

// The grid about the triangles' middle, at most kMostSide a side.
Grid build(const std::vector<seams::Triangle>& ground);
// 3.0.20-beta.41 (the audit of the 3D view's grass): the whole map's cells from the own ground's meshes (the smooth
// ground and the game's own cells far off; terrain::Mesh, the file's places) - a cell's heights those its ground's
// triangles span, their vertices' own and the plain ground's they ease onto; the walls and the strips between
// textures left out; none where a cell has no ground. width, height: the map's cells, `zoom` a side; signX, signY,
// signZ the map's axes (the world's places the file's times them). Over the own ground in the 3D view the game's
// ground is not noted (build's triangles): the grass's cells were those of the frames before - a part of the map
Grid ofMeshes(const std::vector<const terrain::Mesh*>& meshes, int width, int height, float zoom, int signX, int signY,
              int signZ);
// 3.0.18-beta.252 (R-9UNG8S «в замке трава плоская с отражением»): the cells with ground whose middle (the world's x,
// z) `off` names - a hall's floor, its texture of a folder «...내부» (ground_heights::interiorTexture) - left with no
// ground: no grass there (a castle's green carpet, Payon's green tiles). The number of cells so taken out.
size_t dropWhere(Grid& g, const std::function<bool(float x, float z)>& off);
// 3.0.20-beta.46 (R-HGTAKK «в пронте мигает трава, но по идее ее на асфальте быть не должно»): whether each cell of
// the map (row by row) grows grass by its own texture - the part of its top's picture the cell shows (its surface's
// corners), green by kGrassy of the grass's own measure at least on the whole (the shaders' bladeGreen); 1 too for a
// cell whose picture is not known or that has no top (the land past the ground's edge may lie there). Measured on the
// HD client's own pictures (/root/uagfx-tools/audit/grassy): Prontera's paving 0.01-0.10 (its joints greenish - the
// tufts stood in them), Payon's and Geffen's at most 0.10 and 0.08; the lawns from 0.53, a forest floor's thin grass
// from 0.10 (13 cells of Payon's 27000 under kGrassy). The picture the game's own, unlit: the 3D view's grass asked
// the pixel of the picture shown alone - a root on a joint one frame, on a stone the next
struct Picture {
    int width = 0, height = 0;
    const uint32_t* argb = nullptr;  // row by row, as the ground's coordinates read it
};
constexpr float kGrassy = 0.12f;
// a cell's picture's part's mean green by that measure, 0-1; under 0: not known (no top, no picture)
float greenOfCell(const gnd::Ground& g, size_t cell, const std::vector<Picture>& pictures);
// 3.0.22-beta.19 (the owner's R-9J8RH5, hugel «трава на брусчатке и немножко мигает»): Hugel's cobbles - pale stones,
// green moss in their joints - green by 0.13-0.25 of the measure, over kGrassy (Prontera's paving 0.10 at most; a
// forest floor's thin grass as green, 0.10-0.42). Told apart by the stone: the share of the part light and grey
// (luma 0.55 up, saturation 0.22 down) - Hugel's cobbles 0.84-0.93 of it, a forest floor's 0.001, Prontera's paving
// with lawn borders 0.42-0.58 (/root/uagfx-tools/audit/grassy). Paving (kPaving of it stone) grows grass only where
// the part is as green as a lawn's edge (kLawn)
constexpr float kPaving = 0.45f, kLawn = 0.40f;
struct CellLook {
    float green = -1.0f;  // as greenOfCell's
    float stone = 0.0f;   // the share of it pale stone, 0-1
};
CellLook lookOfCell(const gnd::Ground& g, size_t cell, const std::vector<Picture>& pictures);
bool grassyLook(const CellLook& l);  // not known: true (as before)
std::vector<uint8_t> grassyCells(const gnd::Ground& g, const std::vector<Picture>& pictures);
// 3.0.20-beta.53 (the owner's «делай 1-9», 8): the same with one picture in memory at a time - where there is no own
// ground to hold them all (it is off, there is no room for it, Direct3D 11). pictureOf gives a texture's picture,
// good until its next call (false: not known - its cells as before); asked once for each texture a top wears, in the
// textures' order
using PictureOf = std::function<bool(size_t texture, Picture& out)>;
std::vector<uint8_t> grassyCells(const gnd::Ground& g, const PictureOf& pictureOf);

}  // namespace uagfx::ground_cells
