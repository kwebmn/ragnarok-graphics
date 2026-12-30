#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

namespace uagfx::sun_shadows {

// 3.0.20-beta.50 (the owner's «делай 1-9», 2 - a trial of real shadows in the 3D view): the houses', the trees' and
// the ground's own shadows from the map's own models and ground, whole on the card - a map of depths seen from the
// sun's side over a box round the eye (kTexels a side, kHalf each way along the light's own right and up, kDepth
// towards the sun and away), laid over the picture by each pixel's place in it. In the map file's places (the own
// ground's, the models' and OwnGround::toLight's).
// 2.1.2-2.1.4's «Тени от солнца» and «Настоящие тени» were made of what the frame showed - «крутились и прыгали
// вместе с камерой» - and lay over the map's painted shadows - «спорили с тенями, которые игра уже нарисовала». These
// are of the whole map's geometry, their box moved by whole texels; and where they are drawn the painted ones are
// taken out of the ground's light (sunlessAtlas)
constexpr int kTexels = 2048;
constexpr float kHalf = 320.0f, kDepth = 1500.0f;
struct Box {
    float right[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, 0.0f, 1.0f}, toSun[3] = {0.0f, -1.0f, 0.0f};
    float middle[3] = {0.0f, 0.0f, 0.0f};
    float half = kHalf, depth = kDepth;
};
// the light's own axes for the way to the sun (a unit; up along -y): its right along the ground, its up square to both
void axesOf(const float toSun[3], float right[3], float up[3]);
// the box round `focus`: its middle the focus moved onto the map's texels along the light's right and up - the
// shadows' edges stand still while the eye walks. 3.0.27-beta.74 (F179): by `step` texels at once, towards the sun too:
// the map of depths drawn for a box holds till the next (342 draws of the casters in Prontera with the maps round it,
// 1.5 ms of the renderer's thread, were drawn anew each picture for houses and trees that never move)
constexpr int kBoxStep = 32;  // 10 units
Box boxAt(const float focus[3], const float toSun[3], float half, float depth, int texels, int step = 1);
bool sameBox(const Box& a, const Box& b);
// the focus's own place in the map less the box's middle's: half a step at most each way
void asideOf(const Box& b, const float focus[3], float out[2]);
// how much of the real shadows a place of the box has (placeIn): 1 round the focus, eased to 0 over kEase of the map's
// side towards its ends - those of a box round the focus itself, half a step within the drawn one's. The shader's too
constexpr float kEase = 0.06f;
float insideOf(const float place[3], const float aside[2]);
// a place in the box: where in the map (0-1 across, 0-1 down) and how deep (0 the sun's side, 1 the far one)
void placeIn(const Box& b, const float w[3], float out[3]);
// where the eye's box is centred: half of `half` before the eye along the ground the way it looks (more of the box in
// sight), at the eye's own height; looking straight down: the eye's place
void focusOf(const float eye[3], const float forward[3], float half, float out[3]);
// how dark the map's makers painted their shadows: the darkest tenth of its ground's light (its tops' lightmaps'
// brightness) over the level most of it lies at (the 70th of a hundred) - a real shadow as dark, kShadeLeast to
// kShadeMost; no shadow painted or nothing known: kShadeUsual
constexpr float kShadeUsual = 0.6f, kShadeLeast = 0.35f, kShadeMost = 0.85f;
float shadeOf(const gnd::Ground& g);
// 3.0.29-beta.18 (the survey 30.12, 1 and 3: a noon's hard shadows by night and in the rain): how much of that shade
// is laid - by night a little over half of it, under a rain's overcast sky a third
constexpr float kNightShade = 0.55f, kRainShade = 0.35f;
inline float shadeShare(float night, float overcast) {
    const float n = night < 0.0f ? 0.0f : night > 1.0f ? 1.0f : night;
    return (1.0f - (1.0f - kNightShade) * n) * (1.0f - (1.0f - kRainShade) * overcast);
}
// the ground's light without its painted shadows: the atlas again, its tops' lightmaps (and the mean cell after them
// all, the land's past the edges) no darker than the level most of the ground lies at; their coloured light and the
// walls' own lightmaps as they were. What a renderer keeps of the map for it: which lightmaps are tops' (one more at
// the end: the mean cell) and that level - it makes the rows it puts up from the atlas itself
struct Sunless {
    std::vector<uint8_t> tops;
    uint32_t lit = 255;
    // 3.0.27-beta.46 (core/ring_light): the near ring's lightmaps beside ours with a brightness of their own here,
    // eased to ours without its shadows - each lightmap's place in `own` (-1, or past the list: the atlas's as it is)
    std::vector<int32_t> ownAt;
    std::vector<std::array<uint8_t, 64>> own;
};
// those lightmaps' numbers and their brightness given to s
void giveOwn(Sunless& s, const std::vector<uint32_t>& at, std::vector<std::array<uint8_t, 64>> light);
Sunless sunlessOf(const gnd::Ground& g);
// rows `row` .. `row + rows` of the atlas without the painted shadows, into out - each `pitch` texels after the one
// before it (0: the atlas's width)
void sunlessRows(const terrain::Atlas& atlas, const Sunless& s, int row, int rows, uint32_t* out, size_t pitch = 0);
terrain::Atlas sunlessAtlas(const gnd::Ground& g, const terrain::Atlas& atlas);
// 3.0.27-beta.24 (moc_fild12 on TestHD 17.12: a thin dark line along its south edge, gone with [view3d] shadows 0):
// the ground's casters as it is drawn - its plain cells' indices (the mesh's ground layer, each batch's from its first
// vertex) in two runs: the cells drawn always, then those of `leftOut`'s textures (OwnGround::fillerTextures: the
// makers' filler the near ring draws its healed band over instead), for the map of depths to leave out while the ring
// is drawn - their raw heights stood a few units over the band and shaded it in a line
struct GroundRuns {
    std::vector<uint32_t> indices;  // the drawn run, then the filler's
    uint32_t drawn = 0;             // how many of them the drawn run
};
GroundRuns groundRuns(const terrain::Mesh& ground, const std::vector<uint8_t>& leftOut);
// 3.0.27-beta.78 (F183): all of a map's casters as the card is given them - its ground's plain cells and its models,
// every one the map places -, worked out with the map by the thread that reads it: 10 ms of the renderer's in a load's
// longest record until now
struct CasterRun {
    int texture = -1;  // the models' picture its indices are drawn with (its holes cast none); -1 none: whole
    uint32_t first = 0, count = 0;
    bool filler = false;  // the makers' filler's cells (GroundRuns): none while the picture leaves them out
};
constexpr int kCasterFloats = 5;  // a vertex: x y z, u v
struct Casters {
    std::vector<float> vertices;    // the ground's, then the models'
    std::vector<uint32_t> indices;  // the ground's runs, then the models' a picture a run
    std::vector<CasterRun> runs;    // none empty
};
Casters castersOf(const terrain::Mesh& ground, const terrain::Mesh& models, const std::vector<uint8_t>& leftOut);

// 3.0.27-beta.60 (F147; gef_fild12 on TestHD 24.12: a cliff's foot in sharp facets with thin dark lines under
// [view3d] shadows, soft without): the shade faded by each facet's own way to the sun - what is turned from it is
// dark by its own light. So are the models and the walls; the tops are not: their makers painted whether the sun sees
// a place and no more (180 maps: turned from it wholly dark, grazed by it in the full light), and that had been taken
// out of their light. A slope about along the sun's way stood in facets, one dark and the next light, and past the
// box the whole ground had no shadow at all. So the pass is told the map's own tops: kTopSide x kTopSide places a
// cell, the smooth mesh's (subdivide kTopSide - 1) vertices, each four numbers - the height drawn there (kNoTop:
// another's ground is drawn there, or none), the plain cells' there (far off), how much of the real shadow it takes
// (1 facing the sun by kTopFacing and more, 0 by kTopTurned and less: the sine over its slope, where cells meet their
// slopes' together) and the light painted there, of the one left it - by kTopWalled more on a cell's first side
// across x (its second place) or z (its second) where a wall of the makers' stands
constexpr int kTopSide = 4;
constexpr float kNoTop = 1.0e6f, kTopTurned = 0.1f, kTopFacing = 0.35f, kTopWalled = 2.0f;
struct Tops {
    int width = 0, height = 0;  // its places: the map's cells, as many of the ring's round them as there are told
    std::vector<float> texels;  // four each
};
// taken: 1 a cell another's ground is drawn over (the near ring's); none told when the mesh is not cut that way.
// ring: the near ring's ground, its first `ringChunks` chunks (terrain::build's plain cells) - those of its cells
// told too whose light is another without ours' painted shadows (Sunless::own: raised to ours lit), up to kTopRing
// past the edges: past the box ours lies as it is painted again, and so must they
constexpr int kTopRing = 24;
Tops topsOf(const terrain::Mesh& smooth, int width, int height, float zoom, const float toSun[3],
            const terrain::Atlas& atlas, const Sunless& s, const std::vector<uint8_t>& taken,
            const terrain::Mesh* ring = nullptr, size_t ringChunks = 0);
// what a place of the map file's is of them, `away` off the eye, its facet's way `normal`: on one (there 1; 0 twice
// kTopOff off it and more, square to it - farther off by more: the picture's depth tells a place less well) between
// the heights drawn near and far - an upright facet (its way up under kTopUpright) by flat ground (its slope's square
// under kTopFlat) kTopFoot as near: a house's foot, seldom the ground between two leaves (from kTopFootFar off not: a
// facet's way is told by its neighbours' depths, and all that lies past the far plane shares the depth's last few
// hundred steps); on a wall of the makers' - upright, on the side of two cells, between their heights there -: as it
// is painted (its light keeps their shadows, laid by the same rule: a real one over it shaded it twice)
constexpr float kTopOff = 0.5f, kTopOffAway = 0.002f, kTopUpright = 0.5f, kTopFlat = 0.5f, kTopFoot = 0.2f;
constexpr float kTopFootFar = 1000.0f;
struct Top {
    float there = 0.0f, real = 1.0f, painted = 1.0f;
};
Top topAt(const Tops& t, float zoom, const float place[3], const float normal[3], float away);
// how light a place is left (1: as it is) - shadowed: how much of it the map of depths has in the shade; facing: its
// facet's way to the sun; inside: 1 in the box, 0 past it; shade: shadeOf. The shaders' sun_shadow_ps
float laidOver(const Top& top, float shadowed, float facing, float inside, float shade);

}  // namespace uagfx::sun_shadows
