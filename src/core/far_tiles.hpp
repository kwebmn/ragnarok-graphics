#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/gnd.hpp"

// 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»; the owner's «делать»): the land past the near
// ring over the next maps in their own pictures, not in their means (3.0.24-beta.92: one colour a corner - mountains
// with no texture on them). A chunk of the outskirts (outskirts::kChunkCells a side) its own picture baked from the
// next maps' surfaces: each texel the surface's picture at its place (between its cell's corners' UVs, at the level of
// the texels a tile's texel takes in) times the surface's tint; where none of theirs lies, or their picture is the
// makers' black, the far ground's own colour as before. The light stays the vertices' (their corners', smooth).
namespace uagfx::fartiles {

// a cell's texels in its chunk's picture: kNearTexels within kNearCells of the map's edge, kFarTexels past it
constexpr int kNearTexels = 4, kFarTexels = 2;
constexpr float kNearCells = 192.0f;
int texelsOfCell(float dmin);
// their pictures read at most this a side: a chunk's texel takes in a cell's quarter of a 256 one's 64 at most
constexpr int kTheirTexels = 64;
// past their edge their picture mirrored across it this far (cells): a quad over them reaches out half its 16
constexpr int kReachOut = 16;

// u (or v) of a place `in` cells into its chunk of `cells` on a picture of `side` texels: the chunk's edges on its edge
// texels' centres - the next chunk's edge texels baked at the same place (no seam; the picture drawn clamped)
float uvOf(float in, int cells, int side);

// 3.0.27-beta.58 (TestHD 23.12 by Ayothaya: purple patches on the hills over the sea; the census of the 180 rings:
// 176835 texels of the next maps' land on 59 of them with the makers' see-through colour in them - Gonryun's 93792,
// Yuno's 39899, its guild ground's 26160 -, their pictures read with it for a colour): what a picture shows, its
// see-through texels (alpha under a half) nothing of it - in no mean, and a cell of them alone no ground
constexpr int kLookSide = 32;
struct Look {
    Look() { shows.fill(0xFFFFFFFFu); }
    std::array<float, 3> mean{-1.0f, -1.0f, -1.0f};  // what shows, red, green, blue, 0-1; < 0: not read, nothing does
    // kLookSide rows of kLookSide parts of it, a bit each (the first the lowest): something shows there
    std::array<uint32_t, kLookSide> shows;
};
Look lookOf(const std::vector<uint32_t>& argb, int width, int height);
// the cells of a next map whose top shows nothing at all (g's, 1 each; none: empty) - the makers' unseen edge 1-3
// cells wide round their islands in the sky: a look for each of g's textures. Given to the land as any other with no
// ground (nearring::Piece::left): it lies there at its own height in its own pictures, or closes a narrow gap with
// theirs
std::vector<uint8_t> clearCells(const gnd::Ground& g, const std::vector<Look>& looks);

struct Texture {  // a picture's levels, ARGB (the whole first, then each half); none: levels null
    int width = 0, height = 0;
    const std::vector<std::vector<uint32_t>>* levels = nullptr;
};
struct Source {  // a next map on our grid
    const gnd::Ground* g = nullptr;
    int x0 = 0, y0 = 0;             // its first cell in our grid (nearring::firstCellOf)
    std::vector<Texture> textures;  // by its own texture index
    // prepare's: each cell of its grid grown by kReachOut a side - its nearest cell with a picture not the makers'
    // black (its index in g's cells; -1 none within kReachOut)
    std::vector<int32_t> nearest;
    // 3.0.27-beta.58: its cells that are no ground of its own (nearring::Piece::left's), 1 each; null: none
    const std::vector<uint8_t>* left = nullptr;
    // prepare's too (3.0.27-beta.44): the makers' border of its cells (outskirts::makersBorderOf), its picture untinted
    std::vector<uint8_t> border;
};
// its nearest cells (Source::nearest) - after its textures are set; bake without them takes its own cells alone
void prepare(Source& s);
// a place's colour (our grid, in cells; ARGB) where no next map's picture is - the far ground's own
using Fallback = std::function<uint32_t(float x, float y)>;

// the picture of the chunk whose first corner is (cx, cy) on our grid, `cells` a side: side x side texels, ARGB, row
// by row; texel (i, j) at (cx + i cells / (side - 1), cy + j cells / (side - 1)) - the first source covering it
std::vector<uint32_t> bake(const std::vector<Source>& sources, int cx, int cy, int cells, int side,
                           const Fallback& fallback);
// a square picture's levels: the whole, then each half (the mean of the 2 x 2 under a texel) down to 1 x 1
std::vector<std::vector<uint32_t>> levelsOf(std::vector<uint32_t> whole, int side);
// a picture's colour at (u, v), its texels repeated, between the four nearest at `level`
uint32_t sample(const Texture& t, float u, float v, int level);

}  // namespace uagfx::fartiles
