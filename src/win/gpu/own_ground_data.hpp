#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/ground_cells.hpp"
#include "core/own_models.hpp"
#include "core/sprite_file.hpp"
#include "core/sun_shadows.hpp"
#include "core/terrain.hpp"
#include "core/vessels.hpp"

namespace uagfx::gpu {

// 3.0.4-beta.10 (the user: «сделай 1»): the own world's prototype - a map's ground from its .gnd for the renderer
// (own_ground.cpp, Renderer::Impl::drawOwnGround), read with the map by MapWorld's thread: its mesh in chunks
// (core/terrain.hpp), its lightmaps in one atlas, its textures in full colour with their mipmaps.
struct OwnGround {
    std::string map;
    uint32_t serial = 0;  // MapWorld's count: another read, another ground
    int width = 0, height = 0;  // its cells
    float zoom = 10.0f;
    terrain::Mesh mesh;  // smooth
    terrain::Mesh distant;  // the game's own cells, for the ground far off - the same chunks, one for one (not "far":
                            // windef.h makes it nothing)
    // 3.0.20-beta.41 (the audit of the 3D view's grass): the whole map's cells for the grass (ground_cells::ofMeshes
    // of the two above, the file's axes) - over the own ground in the 3D view none of the game's ground is noted
    ground_cells::Grid cells;
    // 3.0.20-beta.30 (the owner's «6,7,8,9», 6): the land past its edges (core/outskirts.hpp) - the 3D view's horizon
    terrain::Mesh outskirts;
    size_t ringChunks = 0;  // 3.0.24-beta.96: the near ring's ground's chunks at its start (then the land past it)
    // 3.0.27-beta.58 (F121, core/ground_steps): its last chunks from this one on - walls for the steps of our own
    // ground the makers left without one; the 3D view's alone, never in the game's own view (past the end: none)
    size_t stepsFrom = ~size_t(0);
    // 3.0.24-beta.61 (the near ring, core/near_ring): the third mesh holds the neighbours' real ground (then the
    // outskirts in the sheet's gaps); how far it reaches from the map's middle (world units, the farther way)
    bool nearRing = false;
    float nearReach = 0.0f;
    std::vector<uint8_t> end;  // 3.0.27-beta.58: outskirts::Options::end's, for the painted horizon past it
    // 3.0.24-beta.62 (the owner: «всем»): read with «Своя земля» off for the near ring alone - the game's ground stays
    // its own; ours drawn past the game's sight only (ground_vs cuts it there), the ring whole
    bool nearOnly = false;
    // 3.0.24-beta.62: the first of the neighbours' chunks in `models` and in `water` (after the map's own) - drawn at
    // any depth, the game has none of them; past the end: none
    size_t nearModelsFrom = ~size_t(0), nearWaterFrom = ~size_t(0);
    // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»; [view3d] real_towns): the map's models left out of `models` - a field's
    // painted copy of the town beside it in the ring (nearring::backdropOf); each its .rsw's pos, rot, scale (9 floats,
    // as the game's actor holds them from +0): the driver hides the game's own of them while the ring is drawn
    std::vector<float> leftOutOwn;
    // 3.0.22-beta.22 (the owner's R-GK3ZCT «тут тоже походу стен нету»): indoors (no land past a house's edges) the
    // third mesh holds the walls raised over its pits instead (core/pit_walls) - the 3D view's alone too
    bool pitWalls = false;
    // 3.0.23-beta.6 (the owner: «1, делай стены» - the room walls for everyone, «Своя земля» off as it comes): read for
    // the 3D view's room walls alone - the game's ground stays the game's, only the walls (the third mesh) drawn
    bool wallsOnly = false;
    std::vector<float> seaFrame;  // 3.0.20-beta.31: the sea past its wet edges (outskirts::seaFrame), x y z a corner
    std::vector<own_ground::SeaBlock> seaBlocks;  // 3.0.27-beta.58: its triangles by squares, as they are drawn
    // 1 a corner of the ground (row by row of width + 1) some vertex of a pit's wall (pitWalls) takes its colour from
    // (its blend) - the walls' chunks are coloured again when the game gives one of them another colour; empty: none
    std::vector<uint8_t> edgeCorners;
    // 3.0.27-beta.47: the ground's corners in the light the game gives them, worked out from the map's file (core/
    // ground_colours Corners::game and ::land) - for the shading (own_ground::Shading::setFile)
    std::vector<uint32_t> cornersGame, cornersLand;
    // 3.0.20-beta.48: 1 a texture of the .gnd's that is the makers' filler (outskirts::fillerTexture) - where the land
    // past the edges is drawn its batches are left out: the land lies there
    std::vector<uint8_t> fillerTextures;
    // 3.0.27-beta.48: 1 a cell of the makers' own pits (outskirts::pitsOf; width x height, none: empty) - no filler
    std::vector<uint8_t> pits;
    // 3.0.27-beta.49: by a cell its surface with its makers' black paint off (outskirts::outsideOf; -1 or empty: none)
    std::vector<int32_t> outside;
    // 3.0.24-beta.78 (R-8CFYCW): 1 a cell of the makers' filler round the ground (width x height) - the game draws
    // them black (BACKSIDE.BMP's colour #FF000000): their corners not learnt (the land past the edge took that black)
    std::vector<uint8_t> fillerCells;
    // 3.0.24-beta.86 (R-B5URTU's left: payon's own border a mossy ridge over its river): the ring alone - 1 a cell of
    // ours (width x height) the near ring draws healed at the ground's own height (our filler and blackened edge,
    // nearring::healFiller); the game's faces over them left out of its draws in the 3D view (Renderer::dropBand)
    std::vector<uint8_t> bandCells;
    // 3.0.20-beta.71 (the owner's pick (a) of the interiors' options; core/room_blocks): a house's black blocks
    // beside its rooms given the rooms' wall pictures - for the 3D view alone: what a texture's faces show in the
    // view from above (roomblocks::Done::fromAbove: the makers' black, or kNotDrawn for the sides made), and 1 a
    // texture of faces left out there; empty: none dressed
    std::vector<int> fromAbove;
    std::vector<uint8_t> madeTextures;
    terrain::Atlas atlas;
    // 3.0.20-beta.50 (the trial of real shadows in the 3D view): what the ground's light without its painted shadows
    // is made of (sun_shadows::sunlessRows of the atlas) and how dark the map paints its shadows
    sun_shadows::Sunless sunless;
    float shade = sun_shadows::kShadeUsual;
    // 3.0.27-beta.69: what those shadows are told of its tops (sunTopsOf), 3.0.27-beta.78 (F183): and all that casts
    // them (sunCastersOf) - worked out by the thread with [view3d] shadows on (sunMade): 47 and 10 ms of a picture
    // until now; let go once on the card. Not made: the renderer works them out itself
    sun_shadows::Tops sunTops;
    sun_shadows::Casters sunCasters;
    bool sunMade = false;
    std::vector<float> cornerNormals;  // 3.0.4-beta.26: the cells' corners' (own_ground::cornerNormals) - its light
    unsigned restingCells = 0;  // 3.0.6-beta.3: the cells a model rests on (terrain::restingOn), for the log
    // 3.0.7-beta.3 (R-YXZM7Y «посмотри насчет освещения стен»): the light the game gives its walls (terrain::wallLight,
    // by the map's sun), 2 a cell - its right side's, its far side's (0 none): the game's own walls checked against it
    std::vector<uint32_t> wallLight;
    struct Picture {
        int width = 0, height = 0;
        std::vector<std::vector<uint32_t>> levels;  // ARGB, the whole first, then each half
        bool keyed = false;  // 3.0.9-beta.3: it had the game's see-through magenta, made clear (keyMagenta)
        bool clamp = false;  // 3.0.24-beta.155: a chunk's own picture (core/far_tiles) - drawn clamped at its edges
        // 3.0.27-beta.46 (the land past the edges one flat colour): the land's name for the ground's picture of this
        // index (-1 none) - that one drawn again and again (own_ground::Edges::Repeat); no levels of its own
        int of = -1;
    };
    std::vector<Picture> textures;  // the .gnd's, by index; 0 x 0 not found
    // 3.0.4-beta.14 (the user chose «Дома и деревья вдали»): the map's models placed (core/own_models.hpp), their
    // textures (the magenta keyed away, as the game does), the way to the map's light (file places, up along -y)
    terrain::Mesh models;
    own_models::Middles modelMiddles;  // 3.0.27-beta.73: for the renderer's Learning
    std::vector<Picture> modelTextures;
    float toLight[3] = {0.0f, -1.0f, 0.0f};
    float lightAmbient[3] = {1.0f, 1.0f, 1.0f}, lightDiffuse[3] = {0.0f, 0.0f, 0.0f};  // 3.0.27-beta.69: by its file
    unsigned modelFiles = 0, modelFilesRead = 0;
    // 3.0.4-beta.20 (the own ground on every map): its water as the game lays it (core/terrain.hpp water) - drawn past
    // the game's far plane, where the game lays none; its kind (4 lava) and level
    terrain::Mesh water;
    // 3.0.24-beta.129 ([view3d] one_sea): our part of it joined into rectangles, flat (core terrain::waterFlat) - the
    // 3D view's, with `water`'s neighbours' chunks (from nearWaterFrom) after it
    terrain::Mesh waterFlat;
    int waterType = -1;
    float waterLevel = 0.0f;
    // 3.0.4-beta.23: its waves as the game lifts them (core/water.hpp waveAt): their height, pitch and speed
    float waveHeight = 0.0f;
    int wavePitch = 0, waveSpeed = 0;
    // its pictures as the game names them, one after another, and their pace (game ticks of 16 ms a picture) - the far
    // water's while none of the game's own water is near (the game's then: the same picture as its own)
    std::vector<Picture> waterPictures;
    int waterAnim = 3;
    // 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки»; core/vessels): the open sea
    // round it the ships sail (its outskirts and sea's frame) and the lakes and rivers its boats keep to
    vessels::SeaGrid sea;
    std::vector<vessels::Lake> lakes;
};

// The map's own tops for the real shadows (3.0.27-beta.60, F147) - not where the near ring's ground is drawn over them
inline sun_shadows::Tops sunTopsOf(const OwnGround& g) {
    std::vector<uint8_t> taken = g.fillerCells;
    if (taken.size() < g.bandCells.size()) taken.resize(g.bandCells.size(), 0);
    for (size_t i = 0; i < g.bandCells.size(); ++i) taken[i] |= g.bandCells[i];
    return sun_shadows::topsOf(g.mesh, g.width, g.height, g.zoom, g.toLight, g.atlas, g.sunless, taken, &g.outskirts,
                               g.ringChunks);
}
// 3.0.20-beta.50: what casts them - the ground's plain cells (two triangles a cell and the walls) and every model the
// map places, not those the game happened to draw, in the map file's places
inline sun_shadows::Casters sunCastersOf(const OwnGround& g) {
    return sun_shadows::castersOf(g.distant, g.models, g.fillerTextures);
}

// 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они двигались в
// небе»; core/airships): the airship's model, read once a run - placed at the map's middle with no turn (the file's
// places, up along -y; its nose along -z), its batches' textures by index into `pictures`
struct AirshipModel {
    terrain::Mesh mesh;
    std::vector<OwnGround::Picture> pictures;
};

// 3.0.25-beta.46 (core/sleigh): Lutie's sleigh and who rides it, read once a run - the model at the middle with no turn
// (as the airship's), the reindeer's and Santa's sprites: each one's palette pictures (index 0 clear; with their
// mipmaps) by the .act's layers' index, and its actions (frames of layers, each action's interval)
struct SleighModel {
    AirshipModel sleigh;
    struct Sprite {
        std::vector<OwnGround::Picture> pictures;
        spritefile::Act act;
    };
    Sprite reindeer, santa;
};

// 3.0.24-beta.131 (core/vessels): the ships' and the boats' models, read once a run - each at the middle with no turn,
// at its kind's scale (the file's places, up along -y; its bottom at 0); one not read: no batches
struct VesselModels {
    AirshipModel ships[vessels::kShipKinds];
    AirshipModel boats[vessels::kBoatKinds];
};

}  // namespace uagfx::gpu
