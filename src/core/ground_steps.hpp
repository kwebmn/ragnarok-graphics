// 3.0.27-beta.58 (F121; gef_fild04 142-203,34 from the 3D view: the ground steps from 10 up to -30 and flat patches
// of the horizon's green show through under Geffen's wall): the makers' ground has steps between two of its cells
// with no wall in the file - the makers' camera never looked from that side, the 3D view's does. The census of the
// 180 maps with surroundings, steps of 2 units and more: 3569 such edges, 1566 of them the rims of the islands in
// the sky (yuno, gonryun, sch_gld, izlude: past them a picture's see-through part - nothing to close). Of the other
// 2003 a player's camera sees 632 on 41 maps, the free one alone 145 more, 1190 none - inside rocks and houses -; up
// to 90 units high (veins' cliffs, gef_fild06's ruined towers, alberta's houses). Walls for them, for the renderer's
// third mesh alone: the ground's data, the game's own drawing and its walkable cells stay as they are, and the
// game's own view never shows them (298 of them would be seen from it, turned round)
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

namespace uagfx::groundsteps {

// Steps up to this are one ground: our own smooth ground's corners are one there (terrain::kJoin). Between the game's
// own cells they are a hairline of the horizon, a pixel wide (gef_fild06 4,226 from 14,221: 0.49 high; 854 on 76
// maps): closed from kHair up, in the ground's own picture, where the game draws them (Options::least)
constexpr float kLeast = terrain::kJoin;
constexpr float kHair = 0.02f;
// Models stand in many of the openings, their faces in the very plane of the wall that is not there (cmd_fild09's
// fort, rachel's town wall: 144 edges) or behind it (gef_fild06's castle walls, alberta's houses 5): what they show
// stays the picture there. A wall stands kClear behind the deepest face the looks into its opening meet, at most a
// cell back - never before one, never in its plane; what lies deeper is a house's inside, hidden with the hole. A
// face the game hides from there (gamemodels::shown) counts for none: 405 of the 777 openings a camera sees have
// no other. The wall, the low ground on to its foot and the sides of such a niche are made where more than kFew of
// the looks to them meet no face
constexpr float kClear = 0.25f;  // units
constexpr float kFew = 0.04f;
// The picture: the nearest of the makers' own walls down from the same high ground, at most kBeside cells over it,
// of a height kStretch times ours or its part (alberta's al-a02, sch_gld's cc_castle02, hugel's hw_wall03: as high as
// the step to a unit); none there - the fields' cliffs - the higher cell's own top folded over the edge
constexpr int kBeside = 8;
constexpr float kStretch = 1.6f;

struct Options {
    float least = kLeast;  // the steps closed: those over it
    const std::vector<uint8_t>* leftOut = nullptr;  // 1 a texture not drawn in the 3D view (the makers' filler)
    // whether a texture's picture is see-through at a place of it (0-1); none: no picture is
    std::function<bool(int texture, float u, float v)> clear;
    const terrain::Mesh* models = nullptr;        // what stands on the map, placed (own_models::place)
    const std::vector<uint8_t>* sides = nullptr;  // from where its triangles are seen (own_models::Side); none: both
    std::function<bool(int texture, float u, float v)> modelClear;  // as clear, of a model's picture
};
struct Told {           // for the log and the census
    size_t steps = 0;   // the edges closed
    size_t filled = 0;  // left open: the models fill them
    size_t beside = 0;  // of the closed ones in a makers' wall's picture
    size_t behind = 0;  // and set back behind a model's face
    size_t rims = 0;    // left open: an island's rim
};

// The walls in chunks of terrain::kChunk cells, a batch a texture (the ground's), their light the game's on its own
// walls (terrain::wallLight's rule); every vertex a wall's (terrain::isWall)
terrain::Mesh build(const gnd::Ground& g, const terrain::Atlas& atlas, const terrain::Sun& sun, const Options& o,
                    Told* told = nullptr);

}  // namespace uagfx::groundsteps
