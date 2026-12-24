// 3.0.27-beta.58 (F33; gef_fild13's north east from the air: dark notches along the next maps' shores; moc_fild17's
// far lake full of dark holes): a next map's water past the near ring lies on the cells wet in its own file, the land
// under it is drawn in quads of 2 to 16 cells - a bank between a quad's corners lower than it is, a rock on the bed
// not there at all: the sheet ended in a stair of cells over land under its level, no shore. The census of the 180
// rings, per 100 cells of those shores a sheet's sides hanging over the land: 15, 27, 62, 91 by quads of 2, 4, 8, 16
// cells; since: 2, 6, 6, 12 (what is left: another map's water at another level beside it, its own map's edge)
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/gnd.hpp"
#include "core/outskirts.hpp"
#include "core/terrain.hpp"

namespace uagfx::farshore {

struct Sheet {  // a next map's water where its map lies on our grid (nearring::firstCellOf)
    int x0 = 0, y0 = 0, width = 0, height = 0;
    float level = 0.0f;        // lifted, up is -y
    std::vector<uint8_t> wet;  // its cells the water lies on, row by row (nearring::wetOf's)
    // its corners' heights, (width + 1) x (height + 1) row by row, where it runs down to a sea past its map's edge
    // (runOut); empty: level all over
    std::vector<float> top;
};

// 3.0.27-beta.59 (F137): the sheets' corners at the heights their waters have on their way down to the sea past their
// maps' edges (outskirts::Runs, told by the land's own plan); how many of them not at the level
size_t runOut(std::vector<Sheet>& sheets, const outskirts::Runs& runs);

// The sheets on to the shores the land drawn there gives them: from their cells step by step, eight ways, over the
// land's cells (outskirts::build's mesh of `ours`: `land`'s chunks from `firstChunk`) with a corner drawn more than
// kUnder under the sheet (3.0.27-beta.59: where it runs down under its corner there) and no other water on them - a
// sheet's or the sea's frame (outskirts::seaFrame's triangles) -, within its own map and no more steps than the land's
// quads there are cells wide: a bank falls away within one of them, what lies under the level further off is a hollow
// of its own. 3.0.27-beta.59: `sunk` - a cell of land laid down under the ring's water, as far as it goes. The cells
// given
constexpr float kUnder = 0.1f;
size_t grow(std::vector<Sheet>& sheets, const gnd::Ground& ours, const terrain::Mesh& land, size_t firstChunk,
            const std::vector<float>& frame, int ring = outskirts::kRing,
            const std::function<bool(int x, int y)>& sunk = {});

// 3.0.27-beta.58 (TestHD 23.12 from Gonryun and Yuno: plates of water in the sky, the next maps' - 47675 cells of it
// round the three maps with no land past their edges, and past the land's reach on 166 more): the sheets' cells no
// land is drawn on taken away - all of them where it is not drawn at all. The cells taken
size_t cut(std::vector<Sheet>& sheets, const gnd::Ground& ours, const terrain::Mesh& land, size_t firstChunk,
           int ring = outskirts::kRing);

}  // namespace uagfx::farshore
