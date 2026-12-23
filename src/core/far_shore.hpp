// 3.0.27-beta.58 (F33; gef_fild13's north east from the air: dark notches along the next maps' shores; moc_fild17's
// far lake full of dark holes): a next map's water past the near ring lies on the cells wet in its own file, the land
// under it is drawn in quads of 2 to 16 cells - a bank between a quad's corners lower than it is, a rock on the bed
// not there at all: the sheet ended in a stair of cells over land under its level, no shore. The census of the 180
// rings, per 100 cells of those shores a sheet's sides hanging over the land: 15, 27, 62, 91 by quads of 2, 4, 8, 16
// cells; since: 2, 6, 6, 12 (what is left: another map's water at another level beside it, its own map's edge)
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/outskirts.hpp"
#include "core/terrain.hpp"

namespace uagfx::farshore {

struct Sheet {  // a next map's water where its map lies on our grid (nearring::firstCellOf)
    int x0 = 0, y0 = 0, width = 0, height = 0;
    float level = 0.0f;        // lifted, up is -y
    std::vector<uint8_t> wet;  // its cells the water lies on, row by row (nearring::wetOf's)
};

// The sheets on to the shores the land drawn there gives them: from their cells step by step, eight ways, over the
// land's cells (outskirts::build's mesh of `ours`: `land`'s chunks from `firstChunk`) with a corner drawn more than
// kUnder under the sheet's level and no other water on them - a sheet's or the sea's frame (outskirts::seaFrame's
// triangles) -, within its own map and no more steps than the land's quads there are cells wide: a bank falls away
// within one of them, what lies under the level further off is a hollow of its own. The cells given
constexpr float kUnder = 0.1f;
size_t grow(std::vector<Sheet>& sheets, const gnd::Ground& ours, const terrain::Mesh& land, size_t firstChunk,
            const std::vector<float>& frame, int ring = outskirts::kRing);

// 3.0.27-beta.58 (TestHD 23.12 from Gonryun and Yuno: plates of water in the sky, the next maps' - 47675 cells of it
// round the three maps with no land past their edges, and past the land's reach on 166 more): the sheets' cells no
// land is drawn on taken away - all of them where it is not drawn at all. The cells taken
size_t cut(std::vector<Sheet>& sheets, const gnd::Ground& ours, const terrain::Mesh& land, size_t firstChunk,
           int ring = outskirts::kRing);

}  // namespace uagfx::farshore
