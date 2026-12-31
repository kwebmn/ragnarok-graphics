#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/gnd.hpp"
#include "core/ground_colours.hpp"
#include "core/land_light.hpp"
#include "core/near_ring.hpp"
#include "core/outskirts.hpp"
#include "core/terrain.hpp"

namespace uagfx::ringcolour {

// 3.0.27-beta.47 (TestHD 22.12, gef_fild01's and gef_fild10's west: hard-edged bands of light along the grid on the
// neighbours' slopes; gef_fild11 by gef_fild10, 72 % of its cells painted by its makers, all drawn plain): the near
// ring's ground (nearring::Merged) in the game's own light, one map with ours - each corner by the rule of
// core/ground_colours over the merged grid, lit by our map's sun: smooth over whole ground (kStepLeast apart at most:
// the seams' eases), its colour the top's of the cell it is the first corner of, whichever map's; past the last of
// them, where the game has black, the one's beside it. By our edge, at our height there, our own corner's very colour
// (groundcolours::Corners::land) - no line of light along the seam. Its walls as terrain::wallLight, never black either
// - the cells' own colours of the merged grid, ARGB, a cell with no top none (0): ours as they are; a neighbour's gone
// over to ours along our edge within kTintReach cells, two neighbours' to the middle of the two along their seam (the
// makers painted each map to its edge: patches cut off in a straight line there, as their shadows were - core/
// ring_light); a healed or filled cell's (Merged::lent) by the neighbours' cells round its patch, each one's colour
// gone over to its land's usual one within as many cells of it, farther off by ours' gone over to our land's mean
// (`ours`, null: ours' alone; 3.0.27-beta.48). filler: our grid's cells of the makers' filler
// (outskirts::fillerCellsOf; null none) - not the healed ones none (0): the land past us is drawn there, no colour of
// theirs to go over to. A cell in the makers' black picture (a chasm of their own: outskirts::pitsOf) black to the
// ones over its seam, nothing to the lids beside it nor to its land's usual colour (3.0.27-beta.48); another
// neighbour's ground goes over to its black whole, not to the middle, the corners along the seam black
// (3.0.27-beta.49). land (null none): the colour the land past the ground has by the place - ours' cells over the
// water gone over to that, not to the mean (3.0.27-beta.62)
constexpr int kTintReach = 8;
std::vector<uint32_t> tintsOf(const nearring::Merged& m, const std::vector<uint8_t>* filler = nullptr,
                              const groundcolours::Corners* ours = nullptr, const landlight::Field* land = nullptr);

class Ring {
public:
    // ring: nearring::ringOnly's of m, its steps closed; ours: our map's, null none; seaAt: the level (up along -y) of
    // the water over a sea's map's cell of the merged grid, NaN none (3.0.24-beta.91, alberta by alb2trea: a sea's bed
    // the darker the deeper it lies, outskirts::bedShade; a river's as its file has it); filler, land: tintsOf's
    Ring(const nearring::Merged& m, const gnd::Ground& ring, const groundcolours::Corners* ours,
         const terrain::Sun& sun, std::function<float(int x, int y)> seaAt,
         const std::vector<uint8_t>* filler = nullptr, const landlight::Field* land = nullptr);
    // 3.0.29-beta.46: the same with its colours worked out before (tintsOf the same filler, ours and land)
    Ring(const nearring::Merged& m, const gnd::Ground& ring, const groundcolours::Corners* ours,
         const terrain::Sun& sun, std::function<float(int x, int y)> seaAt, std::vector<uint32_t> tints);
    uint32_t of(int x, int y, terrain::Face face, int corner) const;  // terrain::Colours
    uint32_t tint(int x, int y, int corner) const;  // a top's before the light, a sea's bed as dark as it is drawn

private:
    const nearring::Merged& m_;
    const gnd::Ground& ring_;
    const groundcolours::Corners* ours_;
    terrain::Sun sun_;
    std::function<float(int, int)> seaAt_;
    std::vector<uint32_t> tints_;  // tintsOf(m)
    std::vector<uint8_t> black_;   // its cells in the makers' black picture
    // at a point of the grid; mouth: the cell it is asked for, one given our ground's picture (Merged::mouth), else -1
    uint32_t tintAt(int gx, int gy, long mouth) const;
    long mouthAt(int x, int y) const;
    long ourCorner(const terrain::Place& at) const;
    uint32_t shaded(uint32_t colour, const terrain::Place& at) const;
};

// The smooth hills' light (own_ground::reliefLight, till .46 on our own ground alone) over all of it: the merged
// grid's corners' normals (own_ground::cornerNormals), ours' own (`own`, as cornerNormals of our map) made the same at
// the seams; and those given to the ring's mesh (terrain::build of the merged grid, before nearring::moveToOurs) - its
// tops' vertices, each its corner's; a wall's stays its own (terrain::isWall)
std::vector<float> hillNormals(const nearring::Merged& m, std::vector<float>& own);
void giveNormals(terrain::Mesh& mesh, const nearring::Merged& m, const std::vector<float>& normals,
                 const parallel::For& run = {});

// The ring's corners the land past it begins at (outskirts::Options::ringColour), those by a cell neither the ring's
// (Merged::covers) nor ours with ground: a corner (our grid) of a height within kRimReach of `height`, the nearest.
// normals: hillNormals' (null none: flat); filler: tintsOf's - its cells no ground of ours, the land lies on those the
// ring doesn't lid (3.0.27-beta.48: a light patch with a hard edge in nif_fild02's, ra_fild07's and ra_fild10's black
// pits, past the lids' 24 cells)
constexpr float kRimReach = 10.0f;
class Rim {
public:
    Rim(const nearring::Merged& m, const gnd::Ground& ring, const Ring& colours,
        const std::vector<float>* normals = nullptr, const std::vector<uint8_t>* filler = nullptr);
    bool at(int x, int y, float height, outskirts::RingCorner& out) const;
    size_t size() const { return corners_.size(); }

private:
    struct Corner {
        int32_t x, y;
        float h;
        outskirts::RingCorner is;
    };
    std::vector<Corner> corners_;  // by y, x
};

}  // namespace uagfx::ringcolour
