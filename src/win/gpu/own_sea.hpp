#pragma once
#include <cstdint>
#include <vector>

#include "core/frame.hpp"
#include "core/game_camera.hpp"
#include "core/own_ground.hpp"
#include "core/terrain.hpp"
#include "win/gpu/own_ground_data.hpp"

// 3.0.29-beta.27 (the owner: «переноси» - the world past the map's edge in Direct3D 11 too): what both renderers make
// of a map's own world on the processor - its far water and sea, its ground's colours, the game's faces the near ring
// lies over. Direct3D 12's own until now (own_ground.cpp: 3.0.4-beta.20, 3.0.20-beta.31, 3.0.24-beta.129)
namespace uagfx::gpu::ownsea {

// a picture's: the camera, how far off the water is drawn and where its depth is squeezed, the far land's bend, the
// fog, its colour, whether ours is whole and flat (one sea) with the sea past the edges, the waves' phase otherwise
struct Look {
    own_ground::View view{};
    camera::Projection p;
    int width = 0, height = 0;
    float sign[3] = {1.0f, 1.0f, 1.0f};
    float from = 0.0f, mostDepth = 0.0f, squeeze = 0.0f;
    own_ground::Bend bend;
    const own_ground::Shading* shading = nullptr;
    uint32_t colour = 0;
    bool oneSea = false, seaPast = false;
    int phase = 0, hidePart = 0;
};

// what it is made with, kept for its room
struct Making {
    struct Piece {
        std::vector<own_ground::Tl1> verts;
        std::vector<uint16_t> idx;
    };
    // 3.0.24-beta.77 (R-EE2R7D: the own water 1.08 ms a picture): its chunks in view, then a thread's run of them -
    // pieces of 65535 corners at most, in their order
    struct Seen {
        const terrain::Mesh* mesh = nullptr;  // 3.0.24-beta.129: ours joined (one sea) or the water's own
        uint32_t chunk = 0;
        bool theirs = false;
        float start = 0.0f;
        float cuts[own_ground::kMostDepthCuts] = {};
        int cutCount = 0;
    };
    struct Job {
        std::vector<Piece> pieces;
        size_t used = 0, triangles = 0;
    };
    std::vector<Seen> inView;
    std::vector<uint32_t> seaInView;  // 3.0.27-beta.58: of OwnGround::seaBlocks, the sea past the edges
    std::vector<Job> jobs;
    std::vector<own_ground::Tl1> verts;
    std::vector<uint16_t> idx;
};

// The water's draws of this picture into `rec` (begun anew), in `texture` and the state `st`; how many triangles.
// By the renderer's thread alone (parallelChunks)
size_t make(const OwnGround& g, const Look& look, uint32_t texture, const DrawSetup& st, Making& m, FrameRecord& rec);

// the light a ground's chunk takes its colours in: the corners' (Shading), the game's ground factors, the smooth
// hills' (`on`; its corners' - own_ground::cornerLights)
struct Light {
    const own_ground::Shading* shading = nullptr;
    float factors[3] = {1.0f, 1.0f, 1.0f};
    bool on = false;
    float sun[3] = {0.0f, -1.0f, 0.0f}, ambient = 0.0f, strength = 0.0f;
    const std::vector<float>* corners = nullptr;
};

// a ground's mesh by its number: the smooth one, the plain one, (3.0.20-beta.30) the outskirts
inline const terrain::Mesh& meshOf(const OwnGround& g, int which) {
    return which == 2 ? g.outskirts : which ? g.distant : g.mesh;
}

// The colours of chunk `chunk` of the ground's mesh `which` into `colours` (a mesh's vertices' room) - this chunk's
// vertices alone written: chunks on several threads at once
void colours(const OwnGround& g, int which, size_t chunk, const Light& light, std::vector<uint32_t>& colours);

// 3.0.24-beta.86: the game's ground faces over our edge band (OwnGround::bandCells: the ring draws it healed) of a
// record - each one's first vertex's byte in the record's vertices
void bandFaces(const OwnGround& g, const FrameRecord& rec, const camera::Projection& p, const float viewToWorld[12],
               const map::Axes& axes, std::vector<uint32_t>& out);

}  // namespace uagfx::gpu::ownsea
