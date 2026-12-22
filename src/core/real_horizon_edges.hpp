#pragma once
// 3.0.27-beta.47 (TestHD 22.12: over the horizon west of ein_fild04 and north of Rachel pale slabs and lips of rock
// hung in the air; the strips of the world sheet's 180 maps: a tenth of their columns with land over bare sky): a far
// map's ground ends at its tile's edge at whatever height it stands there. High ground that runs on to the edge is cut
// off in the air, and from the next maps one looks under it at bare sky. So it comes down within a few cells of the
// edge to what the strip draws past it: the next map's ground where that is the lower one, the land under the gaps
// where there is none (its foot hidden behind this map and the near ring, which the game draws in 3D). No Windows here.
#include <vector>

#include "core/gnd.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/rsw.hpp"

namespace uagfx::realhz {

constexpr int kEdgeEase = 16;   // cells in from its edge a far map's ground comes down within
constexpr int kEdgeAcross = 8;  // cells past the edge another map's ground is looked for
constexpr float kNoWater = 1e9f;

// A map's ground as those beside it see it: the highest and the lowest of what the strip draws at each corner of its
// cells (NaN: nothing), its middle's place - all in the strip's world units (up is -y), at the level it is drawn at
struct FarField {
    int w = 0, h = 0;  // cells
    float zoom = 10.0f;
    float x = 0.0f, z = 0.0f;
    std::vector<float> high, low;  // (w + 1) x (h + 1), row by row
};
// `ground`: its mesh (groundOf), the cliffs' walls too, before it is placed; `lift`: its level's (liftOf); `water`: its
// water's level in the file, the highest over what lies under it
FarField fieldOf(const FarMesh& ground, int w, int h, float zoom, float x, float z, float lift, float water);

// What becomes of a map's ground by its edges, a corner each ((w + 1) x (h + 1)): how far down it goes, how far it
// reaches out (its edge alone; world units)
struct Edges {
    std::vector<float> drops, outX, outZ;
};
// all[self]'s. Each corner of the ground's edge goes from its lowest the whole way down to the lowest of what lies past
// it - on each side with no ground of its own the highest of the nearest of the others within kEdgeAcross cells, `land`
// where there is none -, the ground round it with it, less and less to kEdgeEase cells away; nothing raised. Where
// another lies that near the edge reaches out to it over the gap. A hole in the middle of the ground is no edge; a
// field of nothing (its heights empty) is not there
Edges edgesOf(const std::vector<FarField>& all, size_t self, float land);

// The ground gone down by them, and its models with it (each by the ground's own at its place)
void lower(gnd::Ground& g, const std::vector<float>& drops);
void lower(std::vector<rsw::Model>& models, const FarField& f, const std::vector<float>& drops);
// The ground's mesh (groundOf, before it is placed) with its edges reached out
void reachOut(FarMesh& ground, const FarField& f, const Edges& edges);

}  // namespace uagfx::realhz
