#pragma once
#include <cstdint>
#include <limits>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

namespace uagfx::groundcolours {

// 3.0.27-beta.47 (TestHD 22.12: hard-edged bands of light along the grid on the neighbours' slopes by gef_fild01's and
// gef_fild10's seams; a near-black pit in the land past cmd_fild08's north edge): the light uaRO.exe gives the tops of
// its ground (FUN_004E4190), worked out from the map's file - for the ground the game never draws: the neighbours', the
// land past the edges, our own not in its sight yet.
// - a top's corner takes the unit normals, into the ground, of the triangles that meet at that point of the grid (two a
//   cell: its corners 0 1 2 and 1 3 2) - of the up to four cells round it whose own corner there stands at the very
//   same height -, summed and made one long: smooth over whole ground, an edge at a step;
// - its colour is the TOP's surface's of the cell that point is the FIRST corner of (corner 0 its own cell's, 1 the
//   one's to the right, 2 the next row's, 3 the one's across), lit by that normal (terrain::lit); where there is no
//   such cell, or it has no top, nothing - BLACK: a map's last row and column end dark, so does the ground by a hole.
// the first of them, a top's at its corner k (0-3) of cell (x, y): corners `apart` or nearer in height are one (the
// game: 0, the very same); a cell with no top: straight into the ground. `gone` (width x height): the cells of it
// that are not drawn, their slopes left out
void normalOf(const gnd::Ground& g, int x, int y, int k, float apart, float out[3],
              const std::vector<uint8_t>* gone = nullptr);

// The colours of a map's corners, (width + 1) x (height + 1) row by row, ARGB (alpha 255); empty for a ground not whole
struct Corners {
    std::vector<uint32_t> game;  // as the game draws them (before its factors of the moment, own_ground::byFactors)
    // as the land goes on past the ground: the game's where a cell of the land owns the corner or a hole the ground
    // closes round does; else - the makers' filler, no ground, past the last row and column - the colour of the land's
    // cell beside it lit by that cell's own corner; further off the nearest one's colour eased to the mean.
    // 3.0.27-beta.62 (F151): by the land's cells alone - the filler's steep slope by them, never drawn there, left a
    // thin dark line along a map's edge (gon_fild01's east and north, umbala's, mjolnir_03's west)
    std::vector<uint32_t> land;
    std::vector<uint32_t> tint;  // the land's colour there before the light: never 0
    std::vector<float> at;       // the height of the land's cell's corner `land` is lit at (NaN: no land's cell there)
    // the land's cells' colours' mean: of its dry ones, of those under the map's water (the one for both where there
    // are none of the other). 3.0.27-beta.49: the makers' dark paint of the dry ones (outskirts::kDarkMost at the most)
    // only where it is most of them
    uint32_t mean = 0xFFFFFFFFu, meanUnder = 0xFFFFFFFFu;
    float waterLevel = std::numeric_limits<float>::quiet_NaN();  // the one they are told by (NaN: none)
};
constexpr float kTintFade = 4.0f;  // cells off the ground the land's tint is the mean by
uint32_t easedTint(uint32_t tint, uint32_t mean, float cells);
// filler: outskirts::fillerCellsOf's; waterLevel: the map's (up along -y), NaN none
Corners cornersOf(const gnd::Ground& g, const terrain::Sun& sun, const std::vector<uint8_t>& filler, float waterLevel);

// 3.0.27-beta.66 (F158: a light straight line along Ayothaya's west and south edges; Umbala's south; cmd_fild02's and
// 04's under their sea): the makers' brush left a few maps' outermost rows white. A run of kWhiteRow cells or more of
// such a row, the two rows behind it painted alike and not in the makers' black: each cell takes the colour of the one
// behind it, on a surface of its own; the cells changed counted. White over a dark line of the makers' (ein_fild05)
// stays. For a map's ground just read - ours, a neighbour's, a next map's
constexpr int kWhiteRow = 6;
struct GameCell {
    uint32_t cell;   // row by row
    uint32_t color;  // the one it has in the game: the file's; black where it has no ground (core/ground_holes)
};
size_t mendWhiteEdge(gnd::Ground& g, std::vector<GameCell>* was = nullptr);
// Those cells' first corners as the game draws them, in the file's white: `corners` of our own ground mended so
// (Corners::game alone - two colours there: own_ground::Shading keeps the land's while the land goes on past the edge)
void gameCells(Corners& corners, const gnd::Ground& g, const terrain::Sun& sun, const std::vector<GameCell>& was);

}  // namespace uagfx::groundcolours
