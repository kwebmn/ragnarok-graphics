#pragma once
// 3.0.24-beta.58 (the owner 28.11: «сейчас горизонт немного слабый ... не то», «то что игрок описал, но для каждой
// карты и местности отдельно»; docs/superpowers/specs/2026-11-28-real-horizon-design.md): the 3D view's real horizon -
// each outdoor map shows its real neighbours where the site's world sheet puts them. Here: which maps and where (cells
// from this map's middle), which of them are landmarks (towns, castles), and how far ones are raised so they read
// from afar («должно быть видно из далека», «K = 4, с подьемом»). No Windows here.
#include <string>
#include <vector>

#include "core/world_map.hpp"

namespace uagfx::realhz {

constexpr int kSteps = 2;                 // the neighbours' reach, in the sheet's grid steps
constexpr float kStepPx = 58.0f;          // a grid step on the sheet (a field's tile)
constexpr float kCellsPerStep = 400.0f;   // a field's cells across
constexpr float kRaiseNear = 150.0f;      // cells from the eye: no raise up to here
constexpr float kRaiseFull = 900.0f;      // the whole raise from here
constexpr float kUnitsPerCell = 5.0f;     // world units a cell of the ground's grid (a .gnd cell is two)

struct Neighbour {
    std::string map;
    float dx = 0, dz = 0;  // cells from this map's middle to its middle: +x east, +z north
};

// The tiles within `steps` grid steps of `map`'s (by their middles, Chebyshev, a little slack), with their offsets;
// none when `map` is not on the sheet
std::vector<Neighbour> neighbours(const worldmap::Sheet& s, const std::string& map, int steps = kSteps);

// A town or a castle (no field by its name: core/outdoors.hpp fieldMap): raised by distance, all its models kept
bool landmark(const std::string& map);
// 3.0.27-beta.54: a map drawn with every model of its: a town's or a castle's - and the Mjolnir mountains' twelve,
// fields, but drawn so since .58 (another field's small ones are one in eight)
bool keepsAll(const std::string& map);

// The raise at `cells` from the eye: 1 up to kRaiseNear, k from kRaiseFull, smooth between; k <= 1: none
float raiseOf(float cells, float k);

}  // namespace uagfx::realhz
