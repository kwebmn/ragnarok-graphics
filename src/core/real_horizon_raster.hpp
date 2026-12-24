#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 3): the real horizon's strip drawn on the
// CPU from far triangles, in the two layers today's strip has so the sky's skyPanorama lights it as before: land =
// the albedo (linear) and the coverage, light = the normal's x and z (x 0.5 + 0.5), the map's shadow and the haze -
// both premultiplied by the coverage. Columns u = horizon::uOf, rows by horizon::rowOfRise. No Windows here.
// 3.0.27-beta.51: the water's texels (kSea) marked - 3.0.27-beta.58: in the shadow's part, the sea's 1, a land's its
// sunlit share in the lower half (seaPart, litPart; the sky's shader has them alike): halfway between two texels it
// is half a sea in the land's own light (a mark in the normal stood there as a steep slope: dark dashes along the
// coasts)
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/real_horizon_mesh.hpp"
#include "core/real_horizon_texture.hpp"

namespace uagfx::realhz {

// Runs body(0 .. count - 1), each once, on whatever threads it has (the codebase's own way: core takes it, Windows
// gives its pool - MinGW here has no std::thread); null: one after another on the caller's
using ParallelFor = std::function<void(size_t count, const std::function<void(size_t)>& body)>;
void runAll(const ParallelFor& run, size_t count, const std::function<void(size_t)>& body);

constexpr float kLandShare = 0.5f;  // the shadow's part of a land's texel in the sun
inline float seaPart(float third) { return std::clamp((third - kLandShare) / (1.0f - kLandShare), 0.0f, 1.0f); }
inline float litPart(float third) { return std::clamp(third / kLandShare, 0.0f, 1.0f); }

struct Strip {
    int w = 0, h = 0;
    std::vector<uint8_t> land, light;  // RGBA8 each, rows top down (premultiplied by the coverage once finished)
    std::vector<float> depth;          // the horizontal distance of what is drawn (a far one never over a near one)
    std::vector<uint8_t> cover;        // 3.0.24-beta.59: a texel's 2 x 2 samples something covers (finish)
    float lit[3] = {1.0f, 1.0f, 1.0f};  // 3.0.27-beta.51: the light all its land stands in (linear); the water in none
    float hazeFrom = 0.0f;  // 3.0.27-beta.52: the air over it begins this far out - where the land in 3D ends
};

void begin(Strip& s, int w, int h);

// The mesh drawn from the eye at (0, eyeY, 0): a triangle across u 0/1 drawn at both ends, the nearer one kept, the
// haze 1 - exp(-distance past Strip::hazeFrom x haze); the rows in kBands bands through `run` (the same bytes whatever
// its threads).
// 3.0.24-beta.59: a textured triangle in its picture (`textures`, the level by how many of its texels fall in a strip
// texel; a see-through texel leaves the strip's as it was); a one-sided triangle turned away from the eye behind by
// kBackBias (a thin wall's inner face lost to its outer one); a two-sided one turned away lit as its other side
constexpr int kBands = 16;
constexpr float kBackBias = 8.0f;
void draw(Strip& s, const FarMesh& m, float eyeY, float haze, const ParallelFor& run = nullptr,
          const std::vector<FarTexture>* textures = nullptr);
// 3.0.24-beta.59: after the last draw - each texel premultiplied by how much of it is covered (the silhouettes' edges
// smooth, 2 x 2 samples a texel), both layers as the sky's skyPanorama reads them
void finish(Strip& s);

// The strip turned into the game's world when its axes point against the files' (map::Axes signs; 0 or 1 as they
// are): x the other way - u to 0.5 - u, z - to 1 - u, both - to u + 0.5; the normals' parts with them. Even widths.
void mirror(Strip& s, int axisX, int axisZ);

// 3.0.24-beta.60 (R-56R8F6: stripes under Izlude): the last row over horizon::kRiseLow made one colour, its own mean
// (premultiplied, both layers) - the sky pass goes on with it under the strip, where a varied row drew a curtain of
// stripes; 3.0.27-beta.59: and the rows under it that colour too
void evenLowRows(Strip& s);
// 3.0.27-beta.58 (moc_fild12's south west: that row, a sea or a land by the way one looks, drew an upright edge under
// the strip): the last kSoftRows rows softened along - the lowest over a kSoftPart of the round each way, less up
constexpr int kSoftRows = 16;
constexpr float kSoftPart = 1.0f / 400.0f;
void softLastRows(Strip& s);

}  // namespace uagfx::realhz
