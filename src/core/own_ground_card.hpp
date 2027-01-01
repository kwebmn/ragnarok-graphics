#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/game_camera.hpp"
#include "core/map_axes.hpp"
#include "core/own_ground.hpp"
#include "core/parallel.hpp"
#include "core/terrain.hpp"

namespace uagfx::own_ground::card {

// 3.0.20-beta.23 (the owner's «берем», item 1 - «Своя земля» on the card: in the 3D view some 100000 of its vertices
// placed, coloured, eased and cut on the processor a picture, 2-3 ms): a map's own ground kept on the card once - the
// smooth mesh's vertices, then the plain one's; each vertex's colour (made again as before, sent as it is made) and the
// strips' blends. A picture sends only the numbers of its chunks' vertices, a layer's texture's on each side of the
// squeeze (own_ground::ownFrom): ground_vs puts, eases, lifts and fogs each vertex as ownChunk does on the processor,
// the card cutting the triangles at the near plane and at the squeeze itself

// The meshes on the card in their order: the smooth one, the plain one, (3.0.20-beta.30) the outskirts' (none: empty)
struct Meshes {
    const terrain::Mesh* fine = nullptr;
    const terrain::Mesh* plain = nullptr;
    const terrain::Mesh* outskirts = nullptr;
    const terrain::Mesh* at(int which) const { return which == 0 ? fine : which == 1 ? plain : outskirts; }
};
// The card's buffer in uint4: two a vertex (x y z and its plain height; its texture's u v, the lightmap's u v) - the
// smooth mesh's first -, then the colours four a uint4, then the blends four a uint4
struct Layout {
    uint32_t fine = 0;   // the smooth mesh's vertices
    uint32_t plain = 0;  // the plain one's
    uint32_t all = 0;    // with the outskirts'
    uint32_t baseOf(int which) const { return which == 0 ? 0u : which == 1 ? fine : fine + plain; }
    uint32_t coloursAt() const { return all * 2; }
    uint32_t blendsAt() const { return coloursAt() + (all + 3) / 4; }
    uint32_t size() const { return blendsAt() + (all + 3) / 4; }
};
Layout layoutOf(const Meshes& m);
constexpr uint32_t kVertexWords = 8;  // uint32 a vertex
// the vertices [from, from + count) of the meshes (in their order) as the card keeps them
void vertexWords(const Meshes& m, uint32_t from, uint32_t count, uint32_t* out);
// the blends (terrain::Vertex::blend) of the vertices [from, from + count), a uint32 each
void blendWords(const Meshes& m, uint32_t from, uint32_t count, uint32_t* out);

// Whether a chunk in view has parts nearer than the squeeze (`from`) - its least view depth below it - and as far or
// farther (its greatest), by a margin: the smooth ground eased onto the plain one may leave the chunk's box a little
constexpr float kSidesMargin = 8.0f;
inline bool hasNear(float nearest, float from) { return nearest < from + kSidesMargin; }
inline bool hasPast(float farthest, float from) { return farthest > from - kSidesMargin; }

// A picture's way of putting the own ground's vertices (ownChunk's): the camera, the projection, the map's axes, the
// smooth ground eased onto the plain one from morphFrom to fineDepth, the fog's line (Shading: fogA + fogB * the view
// depth, its colour)
struct Putting {
    View view{};
    camera::Projection p;
    map::Axes axes{1, 1, 1};
    float morphFrom = 0.0f, fineDepth = 0.0f;
    float fogA = 255.0f, fogB = 0.0f;
    uint32_t fogRgb = 0;
    Bend bend;  // 3.0.24-beta.78: the far land bent under the horizon (own_ground::bendFor; k 0 none)
};
// the strips a little towards the camera (by layer: the ground, its own band, a neighbour's strip) - on the ground's
// own points, the bands near them, as the seams'; 3.0.27-beta.46: the land's soft pictures not at all - the very
// triangles of the picture under them (the same depth, drawn where it is no farther: a lift far off is lost in the
// squeezed depth's steps - here and there a pixel behind)
constexpr float kLift[terrain::kLayers] = {0.0f, 0.12f, 0.05f, 0.0f, 0.0f, 0.0f};
// a draw's bits for ground_vs: its layer in two of them (3.0.27-beta.53: the ground's rim over the land put as the
// soft pictures are; 3.0.29-beta.63: a room's shell as the ground), past the squeeze 4, the map's axes turned 8 x,
// 16 y, 32 z, a room's shell
constexpr uint32_t kShellBit = 256u;
constexpr uint32_t drawBits(uint8_t layer, bool past, const map::Axes& axes) {
    const uint8_t put = layer == terrain::kRim ? terrain::kSoft : layer == terrain::kShell ? terrain::kGround : layer;
    return uint32_t(put) | (past ? 4u : 0u) | (axes.x < 0 ? 8u : 0u) | (axes.y < 0 ? 16u : 0u) |
           (axes.z < 0 ? 32u : 0u) | (layer == terrain::kShell ? kShellBit : 0u);
}
// 3.0.29-beta.64: a beam is drawn up into its ceiling as the eye comes up to that - whole from kBeamWhole units under
// it on, nothing of it left from kBeamGone on. From over a room, where the ceiling itself is not drawn, its beams hung
// across it as dark bars (from a camera tilted 20 degrees and more down). Its corner's height and the one it goes to,
// the eye's, all the file's (down)
constexpr float kBeamGone = 4.0f, kBeamWhole = 12.0f;
float beamDrawn(float height, float to, float eye);
// The processor's way (ownChunk, 3.0.4-beta.10 on): where the game would put it on the screen, the smooth ground
// (3.0.4-beta.29) eased onto the plain one as it nears the change, a strip's depth lifted, the fog's alpha by the line
// (a strip's specular the blend's colour; the land's soft pictures the fog's), both texture coordinates - its diffuse
// left; false behind the near plane
bool putVertex(const Putting& pu, const terrain::Vertex& v, bool smooth, uint8_t layer, Tl2& out);

// A picture's draw: a layer's texture on one side of the squeeze
struct Draw {
    uint8_t layer = 0;
    uint32_t texture = 0;  // the .gnd's; their count: none (drawn white)
    bool past = false;     // past the squeeze
    uint32_t count = 0;    // indices
};
using ParallelFor = parallel::For;

class Lists {
public:
    // a picture's: the .gnd's textures; blends - the strips too (the land's soft pictures drawn whatever they are,
    // 3.0.27-beta.46: half its look, not a nicety); leftOut (3.0.20-beta.48): 1 a texture whose batches
    // of the map's two meshes are left out (the makers' filler where the land past the edge is drawn), kept till plan()
    void begin(size_t textures, bool blends, const std::vector<uint8_t>* leftOut = nullptr);
    // a chunk in view: of the mesh `which` (0 the smooth one, 1 the plain, 2 the outskirts), the sides of the squeeze
    // it has parts on
    void add(const terrain::Mesh& mesh, int which, size_t chunk, bool nearSide, bool pastSide);
    // the draws by layer, texture, the near side before the past one; a draw's batches in the chunks' order
    const std::vector<Draw>& plan();
    // each draw's indices - the vertices' numbers on the card (by the layout's meshes' places) - into where(draw),
    // room for its count; a chunk a job of the parallel for (where called from its threads)
    void fill(const Layout& layout, const std::function<uint32_t*(size_t draw)>& where, const ParallelFor& run) const;
    size_t chunks() const { return added_.size(); }

private:
    struct Added {
        const terrain::Mesh* mesh = nullptr;
        int which = 0;
        size_t chunk = 0;
        bool nearSide = false, pastSide = false;
    };
    struct Part {  // a batch's indices on one side: its draw, its place in the draw
        uint32_t batch = 0, draw = 0, at = 0;
    };
    size_t textures_ = 0;
    bool blends_ = false;
    const std::vector<uint8_t>* leftOut_ = nullptr;
    std::vector<Added> added_;
    std::vector<Draw> draws_;
    std::vector<uint32_t> counts_, drawOf_;  // by group (layer, texture, side)
    std::vector<Part> parts_;
    std::vector<uint32_t> partsFrom_;  // a chunk added's first part (one more at the end)
};

}  // namespace uagfx::own_ground::card
