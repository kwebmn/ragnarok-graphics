#pragma once
#include <cstdint>

#include "core/map_axes.hpp"
#include "core/own_ground.hpp"
#include "core/states.hpp"

namespace uagfx::own_ground {

// 3.0.27-beta.46 (TestHD 22.12, the owner's PC: past Hugel's north edge and over cmd_fild08's slopes the land one flat
// colour from its first day, 3.0.20-beta.30 - no grass, no sand in it; the materials, the relief, the far textures off
// changed nothing): uaRO.exe sets its ground's picture stage's ADDRESS to CLAMP once for the whole run (0x4041b8; the
// lightmaps' to BORDER, 0x4041ca) - its cells' pictures lie within 0-1 - and the own ground took the game's state as it
// was; the land's pictures go on over it, a quarter of one a cell, past 1 from its fourth cell on: their edge's texel
// drawn out over all of it. Past its edges a picture is taken
enum class Edges : uint8_t {
    Game,    // as the game takes its cells' (the map's, the near ring's: within 0-1; repeated, a cell by its picture's
             // edge would take in the far side's texels - a line along it)
    Clamp,   // its edge drawn out: a chunk's own picture (core/far_tiles), its edge texels on the chunk's edges
    Repeat,  // again and again: the land past the map's edges (core/outskirts)
};

// the state of a draw of the own ground's - `like` the game's ground's (learnt from its draws) - by its layer
// (terrain::kGround ...), its picture with see-through texels (`keyed`) or not, its edges; seamsView [debug] seams_view
// (2: the strips over everything). The map's axes may turn its cells over: no culling; its pictures have their mipmaps,
// its lightmaps one level. A soft picture (terrain::kSoft) over another: its corners' alpha times its own.
// 3.0.29-beta.63: `behind` - the way round the faces of a room's shell (terrain::kShell) run on the screen when they
// are seen from behind (behindOf): left out
DrawSetup stateOf(const DrawSetup& like, uint8_t layer, bool keyed, Edges edges, int seamsView,
                  uint8_t behind = uint8_t(d3d7::CULL_NONE));

// 3.0.29-beta.63 (the owner 31.12 on the walls and ceilings we draw: «в помещениях и данжах не нравится потолок и
// стены которые дорисуются»; by the open side of a small room the camera stands past the wall given it, and that
// wall's back was all one saw): the shell's triangles run so that (b - a) x (c - a) points to the side they are seen
// from, in the places of the map's file. Seen from there they run counterclockwise on the screen, clockwise from
// behind - the other way round where the map's axes or the view mirror them. d3d7::CULL_CW or CULL_CCW
uint8_t behindOf(const View& view, const map::Axes& axes);

// 3.0.27-beta.69 (TestHD 26.12, mjolnir_07 215,370 looking north: the next map's trees, its bridge and its water not
// there until the camera had turned to a tree of the map's own): the state of the game's models on a map it has drawn
// none of them on yet, by its ground's there (`ground`) - the neighbours' models, their water, the airships and the
// ships took it from the game's first model. One and the same on every map (441 lines of the players' logs): cut by
// their pictures' alpha, one picture times the light; the fog, the filters and the edges as the ground's
DrawSetup modelStateOf(const DrawSetup& ground);

}  // namespace uagfx::own_ground
