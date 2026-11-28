#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 2): a neighbour's far triangles for the real
// horizon's strip - its ground a quad a cell in its textures' average colours (the lightmap's brightness its shadow),
// its models (all of a town's, a field's big ones and every 8th other), its water; moved to its place, levelled to
// this map, its landmarks raised by distance. World units, up is -y. No Windows here.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

namespace uagfx::realhz {

struct FarVertex {
    float pos[3];
    float albedo[3];  // linear
    float normal[3];  // up is -y
    float shadow;     // 1 lit, 0 the map's own shadow
};

struct FarMesh {
    std::vector<FarVertex> v;
    std::vector<uint32_t> i;
};

// A texture's average colour (linear) by its name in the map's files; false: not known (a grey is used)
using AverageOf = std::function<bool(const std::string& texture, float rgb[3])>;

// The ground: a quad a cell with a top surface (void cells and walls left out), the cell's texture's average colour
// tinted by the surface's colour, its lightmap's mean brightness as the shadow, the quad's own normal
FarMesh groundOf(const gnd::Ground& g, const AverageOf& avg);

// A model kept for the far strip: a town's always; a field's when taller than 70 or wider than 100 units, else every
// 8th (counted in `smallSeen`)
bool keepModel(float height, float width, bool town, size_t& smallSeen);

// Models already placed (own_models::place's mesh) as far triangles: each batch in its texture's average colour
FarMesh fromMesh(const terrain::Mesh& m, const std::vector<std::string>& textures, const AverageOf& avg);

// The water: runs of cells under `level` (their mean height past it) along each row, a quad each, at the level
FarMesh waterOf(const gnd::Ground& g, float level);

float medianHeight(const FarMesh& ground);
// More than a third of the ground under its water: a sea map, levelled by its water
bool seaMap(const FarMesh& ground, float water);
// The neighbour's lift: by the waters for a sea map, else by the medians
float liftOf(const FarMesh& ground, const FarMesh& ours, bool sea, float ourWater, float theirWater);
void place(FarMesh& m, float dx, float dz, float lift);  // world units
// Heights over `med` times raiseOf(each vertex's distance from the eye in cells, k)
void raise(FarMesh& m, float med, float eyeX, float eyeZ, float k);
// The land under the gaps between the maps: rings of quads a few degrees wide from r0 to r1 cells around the eye, at
// height y (the lower ground), in one colour
FarMesh landRing(float y, const float albedo[3], float r0, float r1);
// One mesh after another (the ground, the models, the water of a map) into `to`
void append(FarMesh& to, const FarMesh& from);

}  // namespace uagfx::realhz
