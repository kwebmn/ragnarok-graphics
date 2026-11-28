#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 3): the real horizon's strip drawn on the
// CPU from far triangles, in the two layers today's strip has so the sky's skyPanorama lights it as before: land =
// the albedo (linear) and the coverage, light = the normal's x and z (x 0.5 + 0.5), the map's shadow and the haze -
// both premultiplied by the coverage. Columns u = horizon::uOf, rows by horizon::rowOfRise. No Windows here.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/real_horizon_mesh.hpp"

namespace uagfx::realhz {

// Runs body(0 .. count - 1), each once, on whatever threads it has (the codebase's own way: core takes it, Windows
// gives its pool - MinGW here has no std::thread); null: one after another on the caller's
using ParallelFor = std::function<void(size_t count, const std::function<void(size_t)>& body)>;
void runAll(const ParallelFor& run, size_t count, const std::function<void(size_t)>& body);

struct Strip {
    int w = 0, h = 0;
    std::vector<uint8_t> land, light;  // RGBA8 each, rows top down
    std::vector<float> depth;          // the horizontal distance of what is drawn (a far one never over a near one)
};

void begin(Strip& s, int w, int h);

// The mesh drawn from the eye at (0, eyeY, 0): a triangle across u 0/1 drawn at both ends, the nearer one kept, the
// haze 1 - exp(-distance x haze); the rows in kBands bands through `run` (the same bytes whatever its threads)
constexpr int kBands = 16;
void draw(Strip& s, const FarMesh& m, float eyeY, float haze, const ParallelFor& run = nullptr);

// The strip turned into the game's world when its axes point against the files' (map::Axes signs; 0 or 1 as they
// are): x the other way - u to 0.5 - u, z - to 1 - u, both - to u + 0.5; the normals' parts with them. Even widths.
void mirror(Strip& s, int axisX, int axisZ);

}  // namespace uagfx::realhz
