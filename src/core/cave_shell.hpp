#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/shell_mesh.hpp"

namespace uagfx::caveshell {

// 3.0.29-beta.63: the roof of a natural cave as a mesh of its own (until now the shader's vault alone, core/cave_vault:
// one height field over the whole map, its picture without the cave's coloured light, a black band between the
// slopes' tops and it). The makers drew the cave's floor and the slopes round it, their
// tops painted black, and nothing over them. The roof begins on the slopes where their rock is still lit - before the
// painted blackness, so none of it is left to see - rises from there over the passages, comes down to the pillars that
// reach it, and wears the slopes' own rock (rockOf: a picture quilted of its clean parts) in the light the makers laid
// on the floor under it, its colour too.

constexpr int kFine = 2;  // the roof's small cells a ground cell's side

struct Plan : shellmesh::Cells {
    int across = 0, down = 0;      // its small cells
    std::vector<uint8_t> in;       // a small cell under the roof
    // their corners, (across + 1) * (down + 1): 0 none, 1 on the roof's edge, 2 within, 3 past it (the roof goes on
    // under the ground there, so that its end is never seen)
    std::vector<uint8_t> corner;
    std::vector<float> inside;     // at the corners: how far within the edge, units (less than 0: past it), even
    std::vector<float> ground;     // at the corners, up: the ground there (the edge's: where the roof ends on it)
    std::vector<float> floor;      // at the corners, up: the floor one walks on near there
    std::vector<float> roof;       // at the corners, up
    std::vector<int> slopes;       // the pictures its slopes wear, the commonest first
    float rock = 0.5f;             // their rock's usual brightness
    bool known() const { return !corner.empty(); }
};
Plan plan(const gnd::Ground& g, const std::vector<uint8_t>& walk, const shellmesh::PictureOf& pictureOf);
// the roof's heights: after plan, with the models that stand in the cave
void raise(Plan& p, float zoom, const std::vector<shellmesh::Thing>& things);

// the slopes' rock alone, side by side without a seam: a picture that repeats
struct Rock {
    int side = 0;         // texels; 0: none found
    float units = 0.0f;   // of the world it covers
    float gain = 1.0f;    // it is this much brighter than on the slopes (they are dark, and a light is 1 at most)
    float mean[3] = {0.5f, 0.5f, 0.5f};
    std::vector<uint32_t> argb;
};
Rock rockOf(const gnd::Ground& g, const Plan& p, const shellmesh::PictureOf& pictureOf);

// `texture`: the rock's number among the ground's pictures
terrain::Mesh build(const gnd::Ground& g, const Plan& p, const Rock& rock, int texture,
                    const shellmesh::Lights& lights);

}  // namespace uagfx::caveshell
