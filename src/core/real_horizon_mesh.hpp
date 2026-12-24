#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 2): a neighbour's far triangles for the real
// horizon's strip - its ground a quad a cell, its models (all of a town's, a field's big ones and every 8th other), its
// water; moved to its place, levelled to this map, its landmarks raised by distance. World units, up is -y.
// 3.0.24-beta.59 (the owner on beta.58: «идея правильная но смотрится квадратно»; R-GARWWB, R-3G7PXB): drawn with their
// pictures (a triangle names its texture, its corners carry the UVs; core/real_horizon_texture), the ground's normals
// smooth across its cells, its shadows from the lightmaps' corners, its cliffs' walls; a face seen from both sides
// flagged so (a leaf), the others lose to what faces the eye (a thin wall's inner side drew over its outer one).
// No Windows here.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/real_horizon.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"

namespace uagfx::realhz {

struct FarVertex {
    float pos[3];
    float albedo[3];  // linear: a textured triangle's tint (its picture times it), else its colour
    float normal[3];  // up is -y
    float shadow;     // 1 lit, 0 the map's own shadow
    float uv[2];
};

constexpr uint8_t kTwoSided = 1;  // a triangle seen from both sides alike (a leaf, a cliff's wall, the water)
// 3.0.27-beta.51: a triangle of water - its texels' normal in the strip both parts 1, no land's: the sky's shader shows
// them as the drawn sea (skyPanorama), under no snow
constexpr uint8_t kSea = 2;

// 3.0.24-beta.60: a model instance's vertices, the ground under it (its foot) and its place - the landmarks' raise
struct FarPart {
    uint32_t first = 0, count = 0;
    float base = 0, x = 0, z = 0;
    // 3.0.27-beta.54: 0 and more - moved up as it is, its foot that far over what the rest goes up from (footModels): a
    // moored airship (modelsOf: 0), what nothing holds; below 0 - stretched
    float up = -1.0f;
};

struct FarMesh {
    std::vector<FarVertex> v;
    std::vector<uint32_t> i;
    std::vector<int32_t> tex;    // a triangle's texture (the bake's table), -1: its vertices' colour alone
    std::vector<uint8_t> flags;  // a triangle's kTwoSided, kSea
    std::vector<FarPart> parts;  // the models' instances (modelsOf)
};

// A texture by its name in the map's files: its index in the strip's table (-1: drawn in its mean colour) and its mean
// colour (linear); false: not known (a grey is used)
using TextureOf = std::function<bool(const std::string& texture, int& index, float rgb[3])>;

// The ground: a quad a cell with a top surface (void cells - a texture this dark - left out), its texture's triangles,
// tinted by the surface's colour; each corner's normal the mean of the cells meeting there (a step past kCrease keeps
// its edge), its shadow the lightmap's at that corner; then the cells' walls (front, right) down to their neighbours
// (3.0.27-beta.47: where the makers left one out between two cells drawn too, in the first one's picture)
constexpr float kCrease = 5.0f;
FarMesh groundOf(const gnd::Ground& g, const TextureOf& tex);

// A model kept for the far strip: a town's always; a field's when taller than 70 or wider than 100 units, else every
// 8th (counted in `smallSeen`); 3.0.27-beta.50 (ein_fild10's pier from yuno_fild11: its six pillars alone in the sea,
// its deck of small plates one in eight): and one standing `over` its map's ground by more than kModelRaised (NaN: not
// known) - a part of something: a deck, a rail, a roof, a tree's crown of bushes (of the 151 fields' 148863 small ones
// 14474, 25 triangles each)
constexpr float kModelRaised = 5.0f;
bool keepModel(float height, float width, float over, bool town, size_t& smallSeen);

// A model of a map as keptModels weighs it: its place, its size, how far it stands over the map's ground (NaN: not known)
struct Stood {
    float x = 0, y = 0, z = 0, height = 0, width = 0, over = 0;
};
// The models of a map kept, 1 each: keepModel's and - 3.0.27-beta.51 (ein_fild10's trees from yuno_fild11: the crowns of
// bushes in the air, their trunks one in eight) - what holds a kept raised one up: a small one under it (within half its
// width) with its top at its foot or past it, kModelRaised short at most
std::vector<uint8_t> keptModels(const std::vector<Stood>& models, bool town);

// The models' faces placed in their map (rsw::placeInMap) - a mirrored instance's turned back; each vertex's normal
// the mean of its faces' where an instance's faces of one texture share a corner and its UV; a null file left out, a
// face in a picture as dark as the ground's void too (black.bmp: a door's or an arch's dark inside)
FarMesh modelsOf(const std::vector<rsw::Model>& instances, const std::vector<const rsm::Model*>& files,
                 const TextureOf& tex);

// The water: runs of cells under `level` (their mean height past it) along each row, a quad each, at the level;
// 3.0.24-beta.60 (R-56R8F6): a sea map's (`sea`) cells with no ground too - the game's open sea has no floor;
// 3.0.27-beta.47: none over a cell whose ground comes down by the map's edge by more than kDryDrop (`drops`, a corner
// each: core/real_horizon_edges) - it would hang in the air over the slope
constexpr float kDryDrop = 4.0f;
// 3.0.27-beta.51 (TestHD 22.12 from over Nameless Island, Alberta: the drawn sea dark blue, past it to the sky a band
// of bright teal - one colour for all the far water): its own colour (linear) by its picture's mean (linear, as
// TextureOf gives it) - lit by the day as the land the deep water's, half its picture (water_ps); not known (null):
// the game's sea's
void waterBody(const float mean[3], float out[3]);
FarMesh waterOf(const gnd::Ground& g, float level, bool sea, const std::vector<float>* drops = nullptr,
                const float* colour = nullptr);
// More than a third of the map's cells under its water or with no ground: its water over all of them (waterOf)
bool openSea(const gnd::Ground& g, float level);
// The ground's height at a place of the map (its cell's corners between them); NaN off it
float groundAt(const gnd::Ground& g, float x, float z);

float medianHeight(const FarMesh& ground);
// 3.0.27-beta.47: the level one stands at on a map: the median height; where that lies under its water (a sea's bed),
// the median of the ground over the water, the water's own with none
float standingLevel(const FarMesh& ground, float water);
// More than a third of the ground under its water: a sea map, levelled by its water
bool seaMap(const FarMesh& ground, float water);
// The neighbour's lift: a sea map's water to `ourSea`, else its median to `ourLevel` (this map's standingLevel)
float liftOf(const FarMesh& ground, float ourLevel, bool sea, float ourSea, float theirWater);
void place(FarMesh& m, float dx, float dz, float lift);  // world units
// 3.0.27-beta.54 (from Geffen's west shore, TestHD 22.12: pieces of a watchtower and of hanging bridges in the sky, no
// two together): each instance goes up with what carries it - its base and its place that one's, down to what stands.
// They were all stretched from the ground right under their own middles, which tore what touches apart: a storey out
// over a cliff's edge, a bridge over its gorge; 323 models of 20 of the sheet's 40 towns had nothing left to hold them
// (none now). One that stands (kModelRaised at most over its ground): from the ground under it, a cliff's side with its
// top flush with the upper terrace from that. One over its ground:
//   - on what is under it, kBroad of its plan at least (their boxes kJoined apart at most);
//   - else, hanging out of a cliff (the ground reaching its foot somewhere under it), from its own foot - and so all
//     that goes on from there at that level (kDeckStep): a bridge's deck stays where it is, a pillar up to it no
//     higher;
//   - else on what is under it, however narrow;
//   - else, with all that is on it, on what any of it meets the most of.
// What nothing holds moves up as it is (FarPart::up), and so does an airship at its mast: four times as tall it was an
// egg on its end. `water`: the map's - where it lies over the ground it is what carries (Alberta's ships and Izlude's
// piers went up from the sea's bed, a hundred and more over the water)
constexpr float kNoWater = 1e9f;
constexpr float kJoined = 5.0f;
constexpr float kBroad = 0.25f;
constexpr float kDeckStep = 10.0f;
void footModels(FarMesh& m, const gnd::Ground& g, float water = kNoWater);
// 3.0.24-beta.60 (R-56R8F6: the ground raised made Izlude's island a plateau): the landmarks' models stretched up from
// their foot by raiseOf(the instance's distance from the eye at the middle, in cells, k); the ground as it is
void raiseModels(FarMesh& m, float k);
// The triangles whose middle lies within |x| < halfX and |z| < halfZ (this map's own place: the game draws it) gone
void dropInside(FarMesh& m, float halfX, float halfZ);
// The land under the gaps between the maps: rings of quads a few degrees wide from r0 to r1 cells around the eye, at
// height y (the lower ground), in one colour
// 3.0.24-beta.70 (R-WHF87X, the owner from Prontera: «в дали за излудом ... не залито цветом»; Q3's rule in the
// strip): `seaAt(x, z)` (world units from this map's middle, 0-1) - a quad whose middle is a hole by a sea's map (over
// a half) the sea, at `seaY` in the far water's colour (`seaColour`: waterOf's); none: all the land as before
// 3.0.27-beta.47: the sea over the land, a little above it - the land goes on under it (between their quads at two
// levels one saw bare sky: louyang's strip); its quads kShoreStep wide and deep, for the shore not to show them
// 3.0.27-beta.52: `colourAt(x, z, rgb)` the land's colour at a place, `albedo` in it before; none: `albedo` everywhere
constexpr int kShoreQuads = 384;     // the sea's round the eye (the land's 96)
constexpr float kShoreStep = 1.06f;  // from ring to ring (the land's 1.25)
FarMesh landRing(float y, const float albedo[3], float r0, float r1,
                 const std::function<float(float x, float z)>& seaAt = nullptr, float seaY = 0.0f,
                 const float* seaColour = nullptr,
                 const std::function<void(float x, float z, float rgb[3])>& colourAt = nullptr);
// 3.0.27-beta.52 (Nameless Island's north, TestHD 22.12: the painted coast by Veins an olive band in the island's own
// colour, cut off straight beside Niflheim's brown): the land between the maps in theirs - each map's place (world
// units from ours' middle) and its land's colour; the nearer the more of its own (by the eighth power of how far)
struct MapLand {
    float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f;
    float albedo[3] = {0.0f, 0.0f, 0.0f};
};
void landBetween(const std::vector<MapLand>& maps, float x, float z, float rgb[3]);  // no maps: rgb as it is
// 3.0.27-beta.58: a place within a box round the eye - the land drawn in 3D - out from the eye to the box's side (one
// past it, one under the eye: where it is)
void toDrawnEnd(float halfX, float halfZ, float& x, float& z);
// 3.0.27-beta.58: where the sea is seen from somewhere on the map right past the land drawn in 3D, by the way from
// the map's middle: `end` (outskirts::Options::end's, any number of ways round), its runs of sea narrower than
// kMouthMost of the round left out, widened each way by how far a place `past` units off the map's edge can stand to
// the side of that way from the map's corner (its half sizes). By the way: 0 the sea itself, up to 1 how much of that
// widening it takes for the sea to reach it, over 1 none. 3.0.27-beta.59: on past 1 as many times that widening as it
// is off (the strip's rows under horizon::kRiseLow); a run no wider than half of the widening widened by as much less
constexpr float kMouthMost = 1.0f / 90.0f;
std::vector<float> seaSeen(const std::vector<uint8_t>& end, float halfX, float halfZ, float past);
// 3.0.27-beta.58: a strip's lowest row alone (`rows` of them, the eye at height eyeY) by where one looks - quads
// round the eye nearer than any land, each the sea or the land as landRing has them at a place in that direction
// (`seaAt`, `colourAt` asked with one a unit off the eye: toDrawnEnd's)
FarMesh lowestRow(float eyeY, int rows, const float albedo[3], const std::function<float(float x, float z)>& seaAt,
                  const float* seaColour, const std::function<void(float x, float z, float rgb[3])>& colourAt);
// One mesh after another (the ground, the models, the water of a map) into `to`
void append(FarMesh& to, const FarMesh& from);

}  // namespace uagfx::realhz
