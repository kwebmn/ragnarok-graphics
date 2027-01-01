#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/gnd.hpp"
#include "core/parallel.hpp"
#include "core/raw_memory.hpp"

namespace uagfx::terrain {

// 3.0.4-beta.9 (the user: «сделай 1» - the own world's prototype on prt_fild08): the ground as the driver draws it
// itself from the map's .gnd (core/gnd.hpp) in place of the game's cells. Its places are the world's (the maps' axes
// x +1, z +1): cell (x, y)'s corner at ((x - width / 2) * zoom, height, (y - height / 2) * zoom), up along -y.
// Smooth where the ground is whole - each cell cut into `subdivide` x `subdivide` with a Catmull-Rom patch over the
// corners around it, through the game's own corner heights - its steps (a wall, a cliff) kept as the game has them.
struct Vertex {
    float pos[3];
    float normal[3];  // up is -y
    float uv[2];      // its texture's
    float lm[2];      // the lightmap atlas'
    uint32_t color;   // ARGB, the surface's; a neighbour's strip: alpha how much the place is the neighbour's
    uint32_t blend;   // 3.0.4-beta.12, a strip's: as the ground seams' specular (shade() bit 31) - red 255 a cell's own
                      // band, green 255 on the side whose noise counts up, blue the way across (0 at the edge)
    float plain;      // 3.0.4-beta.29: the plain ground's height here (its cell's two triangles, from (x + 1, y) to
                      // (x, y + 1)) - the smooth ground eased onto it before a chunk changes to the plain one
};
// 3.0.4-beta.12 (the user chose «Мягкие переходы»): the layers of a chunk, drawn in this order - the ground; along each
// edge between two cells that look different (another texture, or one whose coordinates jump there) and no step,
// inside each: its own band (its texture again over the edge, kept off the texture's outer texels, whole at the edge,
// fading - the rim's dark line covered), then the neighbour's strip (its texture mirrored across the edge over the
// cell's own rows up to the middle, on its vertices exactly, shown where the noise over the world says - one wandering
// line both sides agree on), as the game's ground seams (core/seams.hpp) on the game's cells
constexpr uint8_t kGround = 0, kOwnBand = 1, kNeighbour = 2;
// 3.0.27-beta.46 (cmd_fild08's north slope, Hugel's north plain: hard steps where one of the land's pictures gave way
// to another): on the land past the edges alone (core/outskirts) - a picture laid softly over another of its quad's,
// its vertices' colours' alpha how much of it shows there; drawn whatever the strips are
constexpr uint8_t kSoft = 3;
// 3.0.27-beta.53 (F107): over them the ground's own cells mirrored over its edge, dying out (core/land_rim)
constexpr uint8_t kRim = 4;
// 3.0.29-beta.63: the walls and the ceilings we give a room or a cave (core/shells) - whole as the ground is, but seen
// from the room's side alone: from behind they are not there (own_ground::behindOf)
constexpr uint8_t kShell = 5;
constexpr int kLayers = 6;
constexpr bool soft(uint8_t layer) { return layer == kSoft || layer == kRim; }  // as much as its corners' alpha says
// 3.0.4-beta.10: a batch's vertices lie together and its indices count from its first - one draw of 16-bit indices
struct Batch {
    int texture = -1;  // the .gnd's texture
    uint8_t layer = kGround;
    uint32_t firstVertex = 0, vertexCount = 0;
    uint32_t firstIndex = 0, indexCount = 0;
};
// kChunk x kChunk cells with their own vertices and batches - the renderer projects those in view alone (3.0.4-beta.10:
// 8, not 16 - prt_fild08 at the game's zoom 300 had 1481 of the 40096 vertices of the chunks in view on the screen)
constexpr int kChunk = 8;
struct Chunk {
    int cellX = 0, cellY = 0;  // 3.0.4-beta.12: its first cell
    float lo[3], hi[3];  // its box in the world
    uint32_t firstVertex = 0, vertexCount = 0;
    uint32_t firstBatch = 0, batchCount = 0;
};
struct Mesh {
    std::vector<Vertex, RawMemory<Vertex>> vertices;
    std::vector<uint32_t, RawMemory<uint32_t>> indices;  // each its batch's
    std::vector<Batch> batches;  // a chunk's, one a texture
    std::vector<Chunk> chunks;
};

// The lightmaps side by side, 8 x 8 each, as the game packs them (FUN_004e32e5): brightness in alpha, colour in RGB;
// a lightmap's 6 x 6 middle sampled, its edge texels around it
constexpr int kAtlasWidth = 2048;
struct Atlas {
    int width = 0, height = 0;
    std::vector<uint32_t> argb;
    int ramp = -1;  // the first of its cells of light alone (lightRampUv); -1: none
};
// 3.0.20-beta.30: after them one cell more, meanLightCell - the mean of the lightmaps of the cells' tops (the
// outskirts' light, core/outskirts.hpp)
Atlas lightmapAtlas(const gnd::Ground& g);
inline int meanLightCell(const gnd::Ground& g) { return int(g.lightmaps.size()); }
// 3.0.27-beta.62 (F150): and past it kRampCells cells of a row with every level of the painted light along them, none
// to the whole, the mean's coloured light on each: a place of that land in the light of the ground beside it. Down
// them all alike here; without the painted shadows (sun_shadows::sunlessRows) as they are to ours', no darker than
// lit
constexpr int kRampCells = 8;
// level, ours 0-1; an atlas with none of them: its first texel
void lightRampUv(const Atlas& atlas, float level, float ours, float out[2]);
// where a lightmap's place (fu, fv: 0-1 over its 6 x 6 middle) lies in the atlas, 0-1
void lightmapUv(const Atlas& atlas, int lightmap, float fu, float fv, float out[2]);

// 3.0.7-beta.3 (R-YXZM7Y «посмотри насчет освещения стен»): the map's light as uaRO.exe lights its ground's vertices
// (FUN_004e4190) - a surface's colour times min(1, ambient + diffuse * max(0, N . way)) a channel, cut, alpha 255. The
// way its light goes from the .rsw's longitude and latitude (FUN_0043a200: turned about x by the latitude, then about y
// by the longitude - (sin lat sin lon, cos lat, sin lat cos lon), +y down); N the game's - into the ground for a top,
// across a wall into its higher side
struct Sun {
    float way[3] = {0.5f, 0.70710677f, 0.5f};  // the game's when a map has none: longitude and latitude 45
    float diffuse[3] = {1.0f, 1.0f, 1.0f}, ambient[3] = {0.3f, 0.3f, 0.3f};
};
Sun sunOf(int longitude, int latitude, const float diffuse[3], const float ambient[3]);
uint32_t lit(uint32_t surface, const Sun& sun, const float normal[3]);  // ARGB
void lightOf(const Sun& sun, const float normal[3], float rgb[3]);  // 3.0.27-beta.47: that light alone, 1 at most
// The light the game gives a cell's right side (right) or its far side: lit by its normal into the higher side (the
// next cell's first corner against this one's (x, y + 1), as FUN_004e4190 has it); 0 when it has none
// 3.0.20-beta.80 (the owner: «засветление стен»): the colour of a wall's corner (0-3, gnd::Surface's order) as uaRO.exe
// gives it (FUN_004E4190, its jump tables 0x4E5990, 0x4E59A0) - the TOP's colour of the cell at that corner of the
// grid, not the wall's own surface's: a right side's 0 and 2 by cell (x + 1, y + 1), 1 and 3 by (x + 1, y); a far
// side's 0 and 2 by (x, y + 1), 1 and 3 by (x + 1, y + 1); no such cell or top - black (0xFF000000). In the wall's
// own light (lit, its way across by which cell stands higher). 0: no wall there
uint32_t wallLight(const gnd::Ground& g, int x, int y, bool right, const Sun& sun, int corner = 0);
// 3.0.27-beta.47 (core/ring_colour): a cell's faces - its top, its right side, its far side - and where a corner (0-3,
// gnd::Surface's order) of one lies: its point of the grid and its height; a side's 0 and 1 on its own cell's edge, 2
// and 3 on the next cell's. placeOf: a side's of a cell with the next one there
enum class Face : uint8_t { Top, Right, Far };
struct Place {
    int x = 0, y = 0;
    float h = 0.0f;
};
Place placeOf(const gnd::Ground& g, int x, int y, Face face, int corner);
// a face's corner's colour (ARGB) told by the caller
using Colours = std::function<uint32_t(int x, int y, Face face, int corner)>;
// A wall's vertex - upright, its normal across: its colour the game's light on it (lit, by build), where a top's is
// the game's own as the renderer learns it
bool isWall(const Vertex& v);

constexpr float kJoin = 0.5f;  // corners closer than this are one: whole ground
// laid: a cell row by row 1 in a patch the map's makers laid by hand (core/ground_heights.hpp laidPatches) - no strips
// round it, its edges as straight as the game draws them; the strips with `subdivide` 2 and more alone (none far off).
// 3.0.6-beta.3 (R-RSK2JR «дирка на сходах в комодо»): resting, a cell row by row 1 where a model rests on it
// (restingOn) - the smooth ground there no higher than the game's plain cells (the patch rose over the steps of
// cmd_fild02's fortress stairs, 0.1 over their slope's cells); a point a cell shares takes it from either cell.
// 3.0.7-beta.3: sun, the map's light on its walls (none: the game's own)
// 3.0.27-beta.47: colours - when given, a plain ground's (subdivide 1) vertices' whole colours, tops' and walls'
// 3.0.27-beta.54: others, a cell row by row 1 where another mesh draws the ground (the near ring's lids, the land past
// the edges over the makers' filler) - straight by it as that one is, no slit between the two
// 3.0.27-beta.70 (F167): run - the helpers its chunks are made with (colours then asked for by several threads at once)
Mesh build(const gnd::Ground& g, int subdivide, const Atlas& atlas, const std::vector<uint8_t>* laid = nullptr,
           const std::vector<uint8_t>* resting = nullptr, const Sun* sun = nullptr, const Colours& colours = {},
           const std::vector<uint8_t>* others = nullptr, const parallel::For& run = nullptr);
// 3.0.6-beta.3: the cells a model's face lies on - from kRestReach over its plain cells to kRestUnder under them (the
// patch rises at most a few units over them) - the models placed in the ground's places (own_models::place)
constexpr float kRestReach = 4.0f, kRestUnder = 1.0f;
std::vector<uint8_t> restingOn(const gnd::Ground& g, const Mesh& models);

// 3.0.4-beta.20 (the own ground on every map): the map's water as uaRO.exe lays it (0x4e59d0, core/water.hpp) - a
// quad over each cell with a top a corner of which lies under the water's highest (its level less the waves' height;
// up along -y), flat at the level (the waves' rise and fall, a unit or so, left out), its corners' texture coordinates
// the cell's place modulo four a quarter each; by the ground's chunks, one batch each (the water's one texture)
Mesh water(const gnd::Ground& g, float level, float waveHeight);
// 3.0.24-beta.129 (the owner's «делай 1-5», 1 - one sea in the 3D view): the same water, its cells joined into
// rectangles within each chunk (greedy: along the row, then down), flat at the level, its picture by the world's place
// - a quarter a cell from the map's corner, repeated by the sampler's wrap (a quad a cell drawn each frame before)
Mesh waterFlat(const gnd::Ground& g, float level, float waveHeight);

}  // namespace uagfx::terrain
