#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/land_rim.hpp"
#include "core/parallel.hpp"
#include "core/terrain.hpp"

namespace uagfx::groundcolours {
struct Corners;
}

namespace uagfx::landlight {
class Field;  // core/land_light
}
namespace uagfx::landpictures {
class Field;  // core/land_pictures
}
namespace uagfx::outskirts {

// 3.0.20-beta.30 (the owner's «6,7,8,9», 6 - «Горизонт за краем карты в 3D-режиме»: past a map's edge nothing, the
// world an island in the sky): the land round a map past its ground's edges, `ring` cells off. Its heights: at the edge
// the map's corners, a few cells on the edge's own smoothed along it (its cells within kWindow), going over into hills
// and, from some 40 cells off, mountains rising to the horizon (the 3D view's haze takes them). Its texture the edge's
// most common one there, as many cells a picture as there; its light a lightmap cell of the map's mean
// (terrain::meanLightCell); its colour the game's own rule (3.0.27-beta.47: Options::light) - the edge's tint by its
// own slope's light by the map's sun, whole in each vertex's colour. Chunks of kChunkCells a side, their quads the
// larger the further off; each chunk's edges hang a skirt down (no crack between two sizes), the map's edge a curtain.
// 3.0.20-beta.31: where the edge lies under the map's water its bed, flat under the level (seaFrame's sea over it)
// 3.0.24-beta.78 (the far land bent under the horizon a vertex at a time): the sea's frame in tiles of this many cells
// at most - a quad as wide as the frame stayed flat across the bend; 3.0.27-beta.27: at its multiples from the map's
// corner (a box's tiles' corners where the next box's are)
constexpr int kSeaTile = 64;
// 3.0.27-beta.27 (TestHD 17.12: thin dark lines along the neighbours' water, gone with [view3d] world_bend 0): each
// tile's side on its box's outline (where anything else meets the frame) in pieces of this many cells at most, at
// the multiples of it - the bend's slit between two edges k L^2 / 4 by the longer: 1/16 of a tile's
constexpr int kSeaEdge = 16;
constexpr int kRing = 320;        // cells off the edges (the 3D view's farthest sight some 3200 units)
constexpr int kChunkCells = 32;
// 3.0.27-beta.34: a chunk's quads' side in cells by how far off the ground (width x height) its first cell (ox, oy)
// lies - 1 by it, 2, 4, 8, 16 further; 0 past the ring (none drawn)
int quadStepOf(int width, int height, int ring, int ox, int oy);
constexpr int kQuadMost = 16;
constexpr int kWindow = 6;        // cells round a point of the edge it is smoothed over
constexpr int kSettle = 60;       // 3.0.20-beta.43: cells off the ground the land's base is the edge's mean by
// 3.0.24-beta.80 (idea 6): a corner of the next maps' real ground - its height (up along -y), how much it is theirs
// (0-1), their light there against their mean (their lightmaps: a wood darker, a meadow brighter)
struct FarPoint {
    float height = 0.0f, share = 0.0f, light = 1.0f;
    // 3.0.24-beta.83: its own water's level there (up along -y), NaN where it has none - its bed darker under it
    float water = std::numeric_limits<float>::quiet_NaN();
    // 3.0.24-beta.92: its own colour there (its pictures' means, 0-1), < 0 none
    float albedo[3] = {-1.0f, -1.0f, -1.0f};
    bool sea = false;  // 3.0.27-beta.58: a sea's map (nearring::seaMap), its water at the corner the sea's
    float moved = 0.0f;  // 3.0.27-beta.59: how far its height was laid down to the ring's by its edge (up along -y)
    bool dried = false;  // 3.0.27-beta.59: a water of its own left out there (nearring::kFarTilt)
    bool sunk = false;   // 3.0.27-beta.59: its dry land laid down under the ring's water by it
    float bright = -1.0f;  // 3.0.27-beta.62: its painted light there, 0-1 of the whole; < 0 not known
    // 3.0.27-beta.63: the map's whose water it is, the box of its cells on our grid (x, y, past the last ones)
    std::array<int, 4> box = {-1000000, -1000000, 1000000, 1000000};
};
constexpr float kEarth[3] = {0.45f, 0.42f, 0.34f};  // 3.0.24-beta.92: a next map's colour not known at a corner
// 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»): a chunk's own picture over the next maps
// (core/far_tiles, baked by the caller when first asked) - its texture in the atlas and its side; texture -1 none
struct FarTile {
    int texture = -1, side = 0;
    std::shared_ptr<void> its{};  // 3.0.27-beta.70: the caller's own, till it is kept (Options::farTileKept)
};
// 3.0.27-beta.47: a corner of the near ring's ground as the land past it takes it: its tint (before the light), its
// very colour (ARGB both), its normal of the smooth hills' light (up along -y)
struct RingCorner {
    uint32_t tint = 0xFFFFFFFFu, colour = 0xFFFFFFFFu;
    float normal[3] = {0.0f, -1.0f, 0.0f};
};
struct Options {
    int ring = kRing;
    const std::vector<int32_t>* outside = nullptr;  // 3.0.27-beta.49: outsideOf's - the lids lay them over its cells
    bool water = false;  // the map's water: its level (up along -y, under it greater)
    float waterLevel = 0.0f;
    uint32_t seed = 0;  // the hills' own (the map's name hashed)
    bool relief = true;  // 3.0.20-beta.43: its hills and mountains (off: the land's base alone)
    bool coasts = true;  // 3.0.27-beta.63 (F155): its coasts in capes and bays (core/coasts; off: along the edges)
    bool patches = true;  // 3.0.27-beta.67 (F161): its pictures in turned patches (core/land_patches; off: straight)
    // 3.0.24-beta.61 (the near ring): a cell round the map (its own grid; past its edges too) a neighbouring map lies on
    // - a chunk whose middle is one left out (the neighbour's real land drawn there)
    std::function<bool(int x, int y)> covered;
    // 3.0.24-beta.69 (Q3, the near ring's nearring::holeSea): a corner past the edges (the map's grid) in a hole of the
    // sheet by a sea's map, 0-1 - the land sunk to the sea's bed there; `seaHoles`: some such at all - the sea's frame
    // made though the map's own edge is no sea's (its water's level)
    std::function<float(int x, int y)> holeSea;
    bool seaHoles = false;
    // 3.0.27-beta.58 (F119): the near ring's own water at a cell of our grid past the map (its first corner, its next
    // along x, along y and across: k 0-3) - its surface there, NaN none; `sea`: a sea's map (nearring::seaMap). With
    // it the sea past the edges goes from the level of each sea it meets to the next one's (core/sea_surface) and
    // never stands over a lower river or land by its edge: down to one a little lower the sea comes itself, up out of
    // a lower one a bank goes and over it (kCrestOver, kCrestLeast). The neighbours' ground and the next maps' are
    // their own, the sea left out there (3.0.24-beta.73: prontera's at 23 over prt_fild07's meadows at 38). None: one
    // level, our water's, everywhere past the map
    std::function<float(int x, int y, int k, bool& sea)> ringWater;
    // 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть мир», idea 6): the
    // next maps' real ground past the near ring (nearring::FarGround) - at a corner (the map's grid) its FarPoint; the
    // land's own (its base, hills and mountains) eased to its height by its share, its vertices' light times theirs
    std::function<bool(int x, int y, FarPoint& out)> farGround;
    // 3.0.24-beta.93 (the desktop check 29.11, morocc south: the ring's field a table with cliff walls over the land
    // past it): the ring's own ground at a cell of our grid (its mean height; NaN none there) - the land within
    // kRingEase cells of it eased to it
    std::function<float(int x, int y)> ringHeight;
    // 3.0.27-beta.58 (F127): the ring's bed at a cell under its own water (its mean height; NaN dry or none) - the
    // land under the sea's sheet beside it as deep at least, no light patch with straight edges seen through the
    // water
    std::function<float(int x, int y)> ringBed;
    // 3.0.27-beta.59 (F134; ve_fild07 looking south on TestHD 23.12: a thin dark dashed line along the crest of the
    // land past the edge, louyang's and einbech's edges the same - the land met a cell's mean height, the cell's own
    // corners lay up to 30 off it, and the step between was closed by a wall in the side's light): the ring's ground
    // at a corner of our grid as it is drawn there (nearring::ringEdgeAt; NaN none) - the land by its edge begins at
    // exactly that. None: at the mean of a cell by it (ringHeight)
    std::function<float(int x, int y)> ringEdge;
    // 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime to the horizon): a plain picture (white) of
    // the atlas's - the land over the next maps (their share 1/2 or more) drawn in it, its vertices' colours their own
    // albedo times the light (-1: the edge's picture as before)
    int farTexture = -1;
    // 3.0.24-beta.155 (R-PE6GJP): the chunk's own picture of the next maps' pictures, asked once a chunk (its first
    // corner on our grid, its least distance off the map's edge) - its quads over them drawn in it (their UVs
    // fartiles::uvOf, their colours grey: the picture carries theirs); none (-1): farTexture as before
    // 3.0.27-beta.70: with helpers (run) by several threads at once, so no numbers in the chunks' order then: any over
    // all the other pictures', and farTileKept, told of each as its chunk comes into the mesh, gives the one it has
    // there. None: the number it came with
    std::function<FarTile(int ox, int oy, float dmin)> farTile;
    std::function<int(const FarTile& tile)> farTileKept;
    // 3.0.27-beta.45 (cmd_fild08's north edge, TestHD 22.12: the hill between two neighbours in stripes - our edge's
    // cliffs, its sand's rim, the river's dark bed each laid straight out as a carpet): by the .gnd's texture 1 a
    // picture the land may be covered in (plainPicture) - the land takes the most common of those on the ground's cells
    // by its edge alike (dry ones, or for its bed those under the water) round its place, the further from the edge the
    // further round (a strip's own dies out within its width); empty: not known, each may
    std::vector<uint8_t> plain;
    // 3.0.27-beta.46 (cmd_fild08, Hugel's north: the land one flat colour in the game since its first day - the game
    // takes a ground's picture clamped at its edges, the land's goes on over it past them): the first of the land's own
    // names for the .gnd's textures among the renderer's (its texture t drawn as landTextures + t: repeated,
    // own_ground::Edges) - the map's and the ring's cells keep theirs; -1: the .gnd's own numbers. farTexture and the
    // tiles' numbers after them: a quad's pictures lie over each other in their numbers' order (terrain::kSoft)
    int landTextures = -1;
    // 3.0.27-beta.47: the ground's corners' colours by its own light (groundcolours::cornersOf of the same map, the
    // same sun) - the land's vertices begin in them at its edge; null: worked out here
    const groundcolours::Corners* light = nullptr;
    // 3.0.27-beta.62 (F150): the painted light and the colour of the ground nearest to each place of the land, ours'
    // or a neighbour's (landlight::fieldOf); null: told here by the ground alone
    const landlight::Field* landLight = nullptr;
    // 3.0.27-beta.62 (F152): the pictures of the ring's ground past its neighbours (landpictures::fieldOf), their
    // numbers after the .gnd's - the land wears those where a neighbour lies nearest to it; null: the .gnd's alone
    const landpictures::Field* landPictures = nullptr;
    // 3.0.27-beta.47: the near ring's own corner at a corner (our grid) by its edge, the nearest in height to the
    // land's there (ringcolour::Rim); false: none near that height
    std::function<bool(int x, int y, float height, RingCorner& out)> ringColour;
    // 3.0.27-beta.47: the ground's corners' normals of the smooth hills' light ((width + 1) x (height + 1), 3 floats
    // each: own_ground::cornerNormals) - the land's vertices have them at its edge; null: the land's own slope's
    const std::vector<float>* normals = nullptr;
    // 3.0.27-beta.48: the makers' own pits (pitsOf: the ground's cells, 1 each) - their filler's tops ground as any
    // other, not the land's to take; null: none
    const std::vector<uint8_t>* pits = nullptr;
    // 3.0.27-beta.53 (F109; ve_fild06: a slit 306 deep one cell wide along its whole north and east edge): the ground's
    // cells the near ring draws in their stead, its lids at the ground's height (nearring::healOurBand's; 1 each) - the
    // makers' frame under the water, their black rim and paint too, none of them the ground's edge for the land past
    // it: that begins at the lids; null: none
    const std::vector<uint8_t>* lids = nullptr;
    // 3.0.27-beta.53 (F107): the ground as it is drawn at a cell of our grid - ours, the near ring's, the lids over our
    // filler; its picture among the renderer's (batches of terrain::kRim keep that number) - the land by it begins in
    // it; false: none there, or none to go on with (a filler's, a pit's). Null: the map's own ground
    landrim::Shown shown;
    // 3.0.27-beta.64 (F157): what that ground's makers would have laid on past its edge (nearring::laidOf; the same
    // numbers) - the rim's instead of its cells mirrored over the edge; null: not told
    landrim::Rim::Laid laid;
    // 3.0.25-beta.33 (hugel's rim): when given, how the land under the water was lit (build's vertices) - for the log
    struct BedStats* bedStats = nullptr;
    struct SeaStats* seaStats = nullptr;  // 3.0.27-beta.58: when given, what holds the sea past the edges - for the log
    std::vector<uint8_t>* end = nullptr;  // 3.0.27-beta.58: when given, what the land shows where it ends (kEndWays)
    struct Runs* runs = nullptr;  // 3.0.27-beta.59: when given, how the next maps' waters run to the sea past them
    // 3.0.27-beta.70 (F167): the helpers its heights and its chunks are worked out with, all that is asked for above
    // then by several threads at once; none: by the caller alone. The very same land either way
    parallel::For run;
};
// 3.0.27-beta.58 (F126): what the land past the edges shows where the sea's sheet ends, Options::ring cells off the
// map, by the way one looks at it from the map's middle - the first along +x, a quarter of the round on along +y: 1
// the sea, 0 land. The painted horizon goes on from it (realhz::BakeAsk::end)
constexpr int kEndWays = 1024;
// 3.0.27-beta.45: how plain a ground's picture is - whether it may be laid side by side over the land: its large blots
// (its sixteen parts' mean colours off the whole's, rms in 0-255) and its seam (its opposite edges' colours apart, the
// worse of the two ways). The 1640 pictures of the 731 maps' grounds: sands, grasses, rocks, pavings under 12 and 26;
// rims of two grounds, cliffs' crests, single things on a ground over
struct Plainness {
    float blots = 0.0f, seam = 0.0f;
};
constexpr float kPlainBlots = 12.0f, kPlainSeam = 26.0f;
Plainness plainnessOf(const uint32_t* argb, int width, int height);
bool plainPicture(const uint32_t* argb, int width, int height);  // none read (null, no size): not
// 3.0.27-beta.45: how far aside of itself a place of the land, `off` cells off the ground, looks for its picture - by
// a noise: no straight line out where two pictures meet. (x, y) our grid's; for core/land_pictures too
void bendOf(int x, int y, float off, uint32_t seed, int& dx, int& dy);
// 3.0.25-beta.33: the land's vertices under the water, and those given the map's own bed's light by its edge (brighter
// than beta.83's by the depth) with their shades summed
struct BedStats {
    size_t under = 0, raised = 0;
    double light = 0.0;
};
// 3.0.27-beta.58 (F119, Options::ringWater): the corners the sea is held at - by the seas it meets, by other waters
// within seasurface::kMeets of it, by the shores a little lower it comes down to -, its highest and lowest level
// there (up along -y), the corners of the edges standing further lower (a bank by each; 3.0.27-beta.59: the sheet's
// cells gone on to the foot of such banks); of the land's corners looked at by lower edges those in hollows no sea
// reaches (the sheet left out there)
struct SeaStats {
    size_t held = 0, mouths = 0, shores = 0, low = 0, hollows = 0, rim = 0;
    float highest = 0.0f, lowest = 0.0f;
};
// 3.0.27-beta.59 (F137; yuno_fild11's south east: the rivers of the map past Einbroch's ended 37-43 over the sea past
// it; cmd_fild08's east: two pools 68 over the desert, black pits under them - 5200 sides of their cells on 95 of 180
// maps): a next map's water (Options::farGround) goes with its ground where that is laid down by the ring's edge
// (FarPoint::moved): its shore stays where the makers drew it. Where it ends - by the sea's sheet, the ring's water,
// at its map's edge on its own bed - it comes to the surface there over kRunOut cells of water, no wall of it over
// the land. The land by the same: the bed under it, the dark of what lies under the water, the points of the water's
// line. For its own sheet farshore::runOut
constexpr int kRunOut = 12;
struct Runs {
    int x0 = 0, y0 = 0, across = 0, down = 0;  // its corners, row by row
    std::vector<float> top;  // the water's height there, on its banks within a wide quad too; NaN: at its level
    bool by(int x, int y) const {  // whether it is told at a corner
        x -= x0, y -= y0;
        return !top.empty() && x >= 0 && y >= 0 && x < across && y < down &&
               !std::isnan(top[size_t(y) * size_t(across) + size_t(x)]);
    }
    float at(int x, int y, float level) const {  // a water's height at a corner, `level` its own
        return by(x, y) ? top[size_t(y - y0) * size_t(across) + size_t(x - x0)] : level;
    }
};
// 3.0.20-beta.43 (the audit of the horizon): the land's base hangs smooth between the ground's edge (its own corners'
// heights) and the edge's mean kSettle cells off - every corner the mean of its four neighbours, a sheet over the
// edge: a narrow step of the edge dies out within its own width. Beta.30's base took each corner's height from its
// nearest corner of the edge alone - a wall or a moat meeting the edge ran straight out for sixty cells. The hills
// and the mountains over it as before.
// 3.0.20-beta.42 (the audit of the horizon): the land begins where the map's ground ends, not at its rectangle - the
// open cells (no top) reached from outside are the land's too (most maps keep one to three rings of them: a trench of
// nothing lay between the ground and beta.30's land); a hole the ground closes round stays the map's. A map hung in
// the sky by its makers (nine tenths of its outer band of cells open: yuno, gonryun) has no land round it at all.
// sea: seaFrame's of the same map, made with it (one plan for both). 3.0.27-beta.58 (F33): its vertices lie on the
// cells' corners but those of the water's line on the quads' sides (outskirts.cpp's kShoreAcross) - at its level,
// between them
// 3.0.27-beta.70: known - planOf's of the same ground and options; none: made here
class Plan;
terrain::Mesh build(const gnd::Ground& g, const terrain::Atlas& atlas, const terrain::Sun& sun, const Options& o,
                    std::vector<float>* sea = nullptr, const std::shared_ptr<Plan>& known = nullptr);
// 3.0.24-beta.83 (the desktop check 29.11, alberta: the map's water dark navy, the sea past it light cyan with a hard
// edge between - the game's sea's bed lies near black under its half-clear water, the land's bed under ours was lit as
// dry land): the light of the land `depth` units under the water - less the deeper, kBedLeast at the least; 1 over it
constexpr float kBedLeast = 0.12f, kBedFade = 10.0f;
constexpr int kRingEase = 16;  // 3.0.24-beta.93: the land past the ring eased to its edge within this many cells
// 3.0.27-beta.35 (TestHD 18.12 over gef_fild13: a thin step running diagonally off a corner of the ring's land): the
// height that ease carries out from the ring's edge kept as it was - each corner its nearest edge corner's, the slopes
// between side by side corners as theirs - but where two side by side took edge corners more than kRingApart cells
// apart (the line up a concave corner's bisector: two edges' heights met in a step), those two eased together
// instead: relaxed kRingSmooth sweeps each way (the step spread over the land round that line)
constexpr int kRingApart = 2;
constexpr int kRingSmooth = 32;
float bedShade(float depth);
// 3.0.20-beta.48 (the audit's question 3; the owner's «делай 1-9», 6): the makers' filler - a ground texture named
// BACKSIDE.BMP or BLACK.BMP (its file's own name, any case, whatever its folder). Its cells lie round the ground at
// the editor's height 0 whatever the ground beside them (of 19 maps looked at: level with it in geffen, morocc,
// aldebaran; 112 under it on mjolnir_01, 71 on pay_fild01, 49 on umbala; alberta and payon use BLACK.BMP) - a black
// ring between the ground and the land. The land takes a filler's cell as an open one, wherever it lies (those the
// ground closes round too); a map is none the more hung in the sky for them. Not one under the map's water - the
// map's own sea bed (alberta: 6427 cells of BLACK.BMP under its sea), left as it is
bool fillerTexture(const std::string& name);
// 3.0.27-beta.63 (F154; comodo from um_fild01 and the maps beside it: a black wall round it over the sea, 50 to 190
// high): the makers' filler as the black last quarter of a dungeon's picture (gp-lostdun_g03.bmp; every cell of it on
// the maps looked at: comodo's 435 tops and 464 sides, Glast Heim's halls) - those surfaces a filler's by its name.
// For a neighbour's or a next map's ground just read, before anything is told of it; the surfaces changed counted
constexpr float kBlackQuarter = 0.74f;  // of the picture, from its left and its top
size_t nameFiller(gnd::Ground& g);
// 3.0.27-beta.62 (F152; paving over the meadow south of prt_fild01's castles, Louyang's sea bed of planks): what a
// town's makers built, by the file's name - streets, floors, planks, walls: the land past the edges goes on in none
// of it
bool builtTexture(const std::string& name);
// whether the cell (x, y) is a filler's the land takes: its top of a filler's texture, none of its corners under the
// map's water; false off the map. 3.0.27-beta.48 (tur_dun01, the turtles' island, under the open sky at last: its
// makers' frame two cells round it - the dry one 43 over the sea, then one of its picture down to the bed 65 under:
// a black wall round the sea, the land past it no sea but a pit 56 under the water): and its bank down into the
// water, a cell of it with a side by a dry one over the water (584 cells there; gon_fild01's 141, 10 over; one or two
// on 17 maps more)
bool fillerCell(const gnd::Ground& g, const Options& o, int x, int y);
// 3.0.27-beta.48 (nif_fild02's chasms on .47, black to the bottom in the game: a light floor of land in the middle of
// them; ra_fild10's canyon with a river of sand down it): the makers' own pits (g's cells, 1 each; none: empty) - a
// patch of their filler (fillerCell; through cells with no ground too), kPitBlack or more of the ground's cells beside
// it painted black (blackCell), the ground within kPitRound cells of it kPitDeep or more over it on the mean; the
// kPitFrame cells by the map's edge none of it (their frame round the map joins all they touch): closed round by the
// ground, or, of kPitLeast cells or more, open into that frame by kPitMouth of its sides at the most - its way straight
// out to the edge with it then, the cells painted black there too (yuno_fild04's last rows, 38 of them). The census of
// the 234 outdoor maps: nif_fild02's 3886 cells closed, 98 % black beside it, 68 deep, its 6124 with a mouth of 5 %,
// hu_fild01's 4464 (10 %), ra_fild10's 3049 (18 %), yuno_fild04's 7172 (24 %, 53 % black); tur_dun03's five closed are
// rocks' tops 31-41 over the ground, yuno_fild04's small hole lies in lit land. And a deep one the lids (kLidReach)
// don't close, kPitLeast cells of it or more past them, whatever its sides' paint and its mouth: of the 731 maps' four
// more - yuno_fild03|05|06's parts of yuno_fild04's canyon (108, 152 and 77 deep, lit; they meet cell to cell) and
// ra_fild07's west, on from ra_fild03's (100 % black, open by 49 %) -, 1397-2662 cells past the lids; the next,
// tur_dun03's, 3. A run of kPitBand cells at the most in from the edge with ground behind it is the frame's
// (yuno_fild05's south: 3; the narrowest of a chasm by the edge 5)
// 3.0.27-beta.50 (yuno_fild07's gorge, 84 deep, its sides lit and too narrow for the last rule: lidded over): and one
// of kPitShaped cells or more, no wider open, kPitMet or more of its sides at the ground's own heights there
// (kPitMeets) - shaped down from it by the makers' hands; the filler they forgot stands off its ground by a step (of
// the 731 maps' patches all of the sides meet or hardly one: 97 % that gorge's, 100 % its west end's on ein_fild06 and
// yuno_fild04's small pit's)
constexpr float kPitBlack = 0.5f, kPitDeep = 10.0f, kPitMouth = 1.0f / 3.0f;
constexpr int kPitRound = 12, kPitFrame = 2, kPitBand = 4;
constexpr size_t kPitLeast = 1000;
constexpr float kPitMet = 0.75f, kPitMeets = 1.0f;
constexpr size_t kPitShaped = 100;
// the makers' filler lidded with its ground's pictures in to this many cells from it (nearring::healFiller)
constexpr int kLidReach = 24;
// the land past one's way out to the map's edge begins in its black, its own colour this many cells off (ra_fild10's
// north: 125 cells of black cut off in a straight line, sand past it); past the near ring's edge where that is black in
// kMouthLeast corners in a row or more the same (ra_fild07's ring: our part of the canyon and the next maps')
constexpr int kPitFade = 16;
constexpr size_t kMouthLeast = 10;
std::vector<uint8_t> pitsOf(const gnd::Ground& g, const Options& o);
// 3.0.27-beta.50 (TestHD 22.12, lhz_fild03's south, hu_fild01's north: a black slab standing free at the chasm's end, a
// hard black strip along its top): the frame's cells of a way out shut it, a wall 40-270 over its floor (seven maps),
// or drop to the frame's own height, 60-180 under it (six) - nothing was seen past them. Told apart in what pitsOf
// tells: kPitShut, the pit's cells from the edge in to the last step of over kPitDeep within kWayShut cells of it
// (from cell to cell of a line, in the mean), the corner of the map between two such with them. The land takes them
// as the filler where no ring is drawn; openWays lays them at the floor's height past them, corner by corner, in its
// picture, with no walls (the near ring's: nearring::healFiller) - 1 each in `laid`; how many
constexpr uint8_t kPitShut = 2;
constexpr int kWayShut = 4;
size_t openWays(gnd::Ground& g, const std::vector<uint8_t>& pits, std::vector<uint8_t>* laid = nullptr);
// whether a cell (g.cells' number) is one of Options::pits
inline bool pitCell(const Options& o, size_t at) { return o.pits && at < o.pits->size() && (*o.pits)[at] != 0; }
// and one of their ways out the frame shut
inline bool shutCell(const Options& o, size_t at) {
    return o.pits && at < o.pits->size() && (*o.pits)[at] == kPitShut;
}
// 3.0.24-beta.85 (R-B5URTU, payon: a black strip along its river at the seam): a cell within kBlackEdge of the map's
// edge whose top is an ordinary picture blackened by its surface's colour (each channel kBlackMost at the most) - the
// makers' black border in their own pictures (the census of 74 maps: 29096 such cells by the edges, 3757 six to twenty
// cells in, 11227 deeper on 20 maps - pits and seas, left as they are); under the water or not
constexpr int kBlackEdge = 6;
constexpr unsigned kBlackMost = 8;
bool blackEdgeCell(const gnd::Ground& g, int x, int y);
bool blackCell(const gnd::Ground& g, int x, int y);  // such a one wherever it lies
// 3.0.27-beta.49 (the census of the outdoor maps: 23 such areas on 12 of them open to the edge): an area the makers
// painted black by its surfaces' colours (blackCell, dry; a pit's cells joined), kVoidLeast cells or more of it past
// kBlackEdge of the map's edge. Its mouth - the black straight on from it to the edge. The way out of one kPitDeep or
// more under the ground within kPitRound cells of it on the mean is the pits' (pitsOf: ein_fild01's two,
// lhz_fild02|03's canyons, ra_fild05|06|11's; ra_fild02's whole west and north, one with ra_fild07's filler) - black to
// the edge, not the light strip of the border healed over it; its own cells are ground as any. One open by over
// kPitMouth of its sides, no pit's in it, neither so deep nor so high: the map's outside (ve_fild03's north, 426 cells
// on a mountain's top)
constexpr size_t kVoidLeast = 200;
// that outside with its paint taken off, by the ground's cells (none of it: -1; none at all: empty): the surface of its
// own picture, white, at the end of `g`'s - the cells themselves as the file has them, for the top view; the near
// ring's lids lay it over them (nearring::healFiller, Options::outside). With its fade into the ground, cell by cell
// (over the corners too) lighter by kPaintStep at the most - as ra_fild02's is, 31, 63 .. 223 in eight cells -,
// kPaintLevel cells of one light in a row at the most, to kPaintMost, in kPaintFade cells: a shade of the ground's own
// beside the black is no fade (ve_fild03's cliffs, 159). Its height is the ground's own, whatever the lids' reach.
// `o.pits` told before
constexpr int kPaintMost = 240, kPaintStep = 64, kPaintLevel = 4, kPaintFade = 16;
std::vector<int32_t> outsideOf(gnd::Ground& g, const Options& o);
// 3.0.27-beta.44 (TestHD 22.12, moc_fild17's west: a dark band along the seam; gef_fild10's the same): the makers'
// border isn't always black - #323232 on gef_fild10 and pay_fild10, #202020 on izlu2dun, #0A0A0A on gef_fild04, all
// along an edge. The border's cells of ordinary pictures (width x height, 1 each; a ground not whole: empty) - the
// black ones by the edge (blackEdgeCell) and those of a dark line: a row or column within kBlackEdge of an edge, its
// cells of ground kBorderLine or more of them the border's already, a filler's or dark (half the brightest of the
// kBorderLand cells straight in past kBlackEdge at the most; the lines' ends, the corners of the map, not counted) -
// its dark cells the border's to the line's ends (those as dark as the lightest of them, and any kDarkMost at the
// most). The census of the rings' 180 maps: 49 such lines on 17 of them, the least 76 %; the shades painted on the
// land by an edge 57 % of a line at the most (gef_fild04's east) - left as they are.
// 3.0.27-beta.61 (einbroch's north-east, a dark line over the hills: ein_fild05's in #5F5F5F, on that map itself too):
// before, kDarkMost at the most and under half the land's - 35 of the 49. The cells the others and the lighter ones
// add are kDimmed: the makers' own ground, only its paint dark (cmd_fild08's north, the beach's edge by the water) -
// its picture and heights as they are, lit as the land in from it (nearring::healFiller)
constexpr unsigned kDarkMost = 64;
constexpr uint8_t kDimmed = 2;
constexpr int kBorderLand = 4;
constexpr float kBorderLine = 0.75f;
std::vector<uint8_t> makersBorderOf(const gnd::Ground& g);
// 3.0.27-beta.23 (cmd_fild08 on TestHD 17.12: a soft black line along its south band - its row 9, nine cells in, in
// its ground's own picture blackened by its colour, past kBlackEdge): the cells (width x height, 1 each) whose colours
// the game's draws don't teach (OwnGround::fillerCells) - the filler (fillerCell), the black border (blackEdgeCell)
// and the black cells (an ordinary picture, each channel kBlackMost at the most) reached from the filler through
// black cells within kBlackRimSteps: the makers' black rim along their filler (the census of 76 maps: 1257 such cells
// on 5 maps - hu_fild01 852, cmd_fild06 156, cmd_fild08 155, pay_arche 88, gef_fild10 6; hu_fild01's 2-4 cells thick
// round its filler deep in the map, past any distance from the edge). Not from the black border alone, nor further:
// gef_fild07's black gorge by its edges and cmd_fild08's black crack through the map (past 20 steps) as they are
// 3.0.27-beta.43 (TestHD 22.12 from Payon's south bridge: the field's cliff by the seam a dark wall, a black band on
// its grass; 395 such cells on 15 of the ring's maps): and the filler under the water within kBlackEdge of the edge
// painted as black (payon's row 0) - one in its own light teaches as the land. 3.0.27-beta.44: painted as dark as the
// border may be (kDarkMost: moc_fild17's #202020 - the black cells of its ground beside it read that), and the
// makers' border whole (makersBorderOf)
constexpr int kBlackRimSteps = 4;
// 3.0.27-beta.47: that rim alone (g's cells, 1 each; none: empty) - the near ring's lids heal it with the filler;
// `frame` (when given: g's cells, 1 each - nearring::wetFrameOf's, the filler's under the water): along it too
std::vector<uint8_t> blackRimOf(const gnd::Ground& g, const Options& o, const std::vector<uint8_t>* frame = nullptr);
// 3.0.27-beta.44: a cell with no ground at all (moc_fild17's outer row) - no one's colour either, though no filler: the
// corners by it read the land's nearest, not one nothing teaches (the map's mean)
constexpr uint8_t kNoGround = 2;
// 3.0.27-beta.47: one the ground closes round (Plan::covered none of its): the land lies in it neither - the game's
// black at the corners by it stays
constexpr uint8_t kHole = 3;
// `frame` (when given: g's cells, 1 each): the makers' frame under the water the near ring lids (wetFrameOf) - no
// one's colours either, nor the black rim along it
std::vector<uint8_t> fillerCellsOf(const gnd::Ground& g, const Options& o,
                                   const std::vector<uint8_t>* frame = nullptr);
// Those cells' tops given textures of their own - each filler's texture named again at the list's end, the tops'
// surfaces copied - so that a renderer can leave their batches out where the land is drawn (the 3D view) and draw
// them elsewhere (the top view: the map's black border as ever); 3.0.27-beta.49: and the filler's own walls beside
// them (to no pit's cell). 1 a texture so appended, by the ground's textures after it; none to take: empty, the
// ground as it was
std::vector<uint8_t> splitFiller(gnd::Ground& g, const Options& o);
// the land's height (up along -y) at the cells' corner (cx, cy) - the map's first corner 0, 0
float heightAt(const gnd::Ground& g, const Options& o, float cx, float cy);
// 3.0.20-beta.43: the corners x0..x1 by y0..y1 at once, row by row (one plan for all of them)
std::vector<float> heightsOf(const gnd::Ground& g, const Options& o, int x0, int y0, int x1, int y1);
// 3.0.27-beta.70 (F167): what the land is worked out by, made once for its heights and its mesh - it was most of the
// time of either. Of use as long as the ground and the options it was made with, asked for with those alone. It asks
// for their shape only (the water, the ring's cells and heights, the next maps, the holes): the pictures, the lights,
// the colours and the helpers may be told after it is made, before the mesh is built
std::shared_ptr<Plan> planOf(const gnd::Ground& g, const Options& o);
std::vector<float> heightsOf(const Plan& plan, int x0, int y0, int x1, int y1, const parallel::For& run = nullptr);
// 3.0.20-beta.31 (6 and 7: the sea past a map's wet edges): the sea round the map at its water's level, as far as the
// outskirts - four quads (two triangles each, x y z a corner, the world's places as the meshes') with the map's own
// water inside them; where the outskirts' land stands over it, it hides it. None for a map without water or whose
// edge lies under it at fewer than a quarter of its corners - a river's or a lake's at the edge, no sea (its land all
// dry past the edge). 3.0.20-beta.42: and over the open cells within the map the land fills (the map's own water ends
// with its ground), their rows' runs joined into boxes
std::vector<float> seaFrame(const gnd::Ground& g, const Options& o);

}  // namespace uagfx::outskirts
