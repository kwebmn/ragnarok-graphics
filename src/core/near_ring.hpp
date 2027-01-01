#pragma once
// 3.0.24-beta.61 (the design 2026-11-29-near-ring; the owner 29.11: «Вариант 1: соседи в 3D
// вплотную», «всем»): the 3D view's near ring - this map's ground and its neighbours' on the world sheet merged into
// one ground: their cells where the sheet puts them (to the ground's cells), lifted to this map's level, their
// textures (by name, once) and lightmaps (an alike one once) after this map's own, whose indices stay as they are
// (ours' mean cell right after ours: terrain::meanLightCell of ours, the outskirts' light, keeps its place); ours
// kept wherever a neighbour meets it, the first neighbour's where two meet; the seam eased into ours. The third
// mesh of the own ground is built of the ring alone (ringOnly), moved to this map's middle. No Windows here.
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/gnd.hpp"
#include "core/outskirts.hpp"
#include "core/parallel.hpp"
#include "core/terrain.hpp"

namespace uagfx::aslaid {
class Past;
}

namespace uagfx::nearring {

constexpr int kStitch = 8;  // cells past this map's edge its heights ease over

// 3.0.27-beta.16 (RO Classic+ idea 21: «соседние карты за краем и в обычном виде»): the ring drawn in the view now -
// the 3D view's always, the game's own view's with [view3d] near_maps_normal (the renderer's ringView); the land past
// the map's edge (the third mesh) - the 3D view's over a map under the sky, the game's own view's while its ring is
// drawn; the shells of a map's rooms and caves, which are that mesh under a roof (core/shells) - the 3D view's alone
inline bool ringInView(bool wideView, bool normalToo) { return wideView || normalToo; }
inline bool outskirtsInView(bool wideView, bool outdoors, bool shell, bool ringDrawn) {
    return wideView ? outdoors || shell : ringDrawn;
}
// 3.0.27-beta.96 (F223): with «Своя земля» off, outdoors, the own ground read for what lies past the edges - `near`
// the neighbours wanted ([view3d] near_maps), `land` the plain land without them ([view3d] edge_land), `onCard` the
// card draws the ground
inline bool aloneInView(bool near_, bool land, bool wideView, bool normalToo, bool onCard) {
    return near_ ? ringInView(wideView, normalToo) : land && wideView && onCard;
}
// 3.0.27-beta.45 (alberta's docks, TestHD 22.12: in the game's own view the sea ended at the map's edge in a straight
// line, the ring's bed bare past it): the sea past the map's wet edges (outskirts' frame), our own water whole and flat
// with it - wherever the land past the edges is drawn on a map under the sky
inline bool seaPastInView(bool wideView, bool outdoors, bool ringDrawn) { return outdoors && (wideView || ringDrawn); }
constexpr int kNearTexels = 256;  // the neighbours' textures at most this a side (their larger levels let go)
// 3.0.24-beta.62: the makers' filler healed out to this many cells from the real ground - the near ring alone draws
// over the game's ground there. 3.0.27-beta.22 (cmd_fild08's band 9 wide, its corner 18 off - healed to 8 alone: a
// trench 265 deep along the seam): 24, a band of 12 with its corners, 24 along an edge
constexpr int kHealReach = outskirts::kLidReach;
constexpr float kGapUnder = 2.0f;  // 3.0.24-beta.99: a gap filled under water across - its ground this far under it
// 3.0.27-beta.28: two waters this far apart at the most (the wet side's bed under its water, the dry side's shore over
// its own) - a step no higher than this at the water's edge, left (gef_fild13 59.5 by gef_fild09 60); a lake reaching
// into a gap (fillGaps, 3.0.27-beta.31) meets another water as near or nearer
constexpr float kApartWall = 8.0f;

struct Piece {
    const gnd::Ground* g = nullptr;
    float dx = 0, dz = 0;  // its middle from ours, the game's cells (two a ground cell): +x east, +z north
    float lift = 0;        // world units added to its heights (up is -y)
    bool water = false;    // 3.0.24-beta.83 (farGroundOf): its own water and its level (unlifted)
    float waterLevel = 0;
    // 3.0.24-beta.92 (farGroundOf): its pictures' mean colours, 3 a texture of its own (0-1; < 0 not known)
    const std::vector<float>* means = nullptr;
    // 3.0.27-beta.46 (Merged::lent): its cells' lightmaps as its file has them (lightsOf, before any step on them)
    const std::vector<uint32_t>* light = nullptr;
    // 3.0.27-beta.48 (Merged::left): its makers' filler past its lids (leftFiller), its grid's, 1 each - the land's
    const std::vector<uint8_t>* left = nullptr;
    const std::vector<uint8_t>* pits = nullptr;  // 3.0.27-beta.49 (Merged::pit): its own pits (outskirts::pitsOf)
    bool sea = false;  // 3.0.27-beta.58 (farGroundOf): a sea's map (seaMap)
};
constexpr uint32_t kNoLight = 0xFFFFFFFFu;
constexpr uint8_t kGapPainted = 2;  // Merged::filled: one with the maps' ground gone on over it (core/gap_pictures)
std::vector<uint32_t> lightsOf(const gnd::Ground& g);  // each cell's top's lightmap, kNoLight with none

struct Merged {
    gnd::Ground g;
    int ox = 0, oy = 0;          // this map's first cell in it
    std::vector<uint8_t> theirs;  // a cell's: 1 a neighbour's (not «near»: windef.h makes it nothing)
    // 3.0.24-beta.62: a cell of ours the ring draws all the same - our filler, healed (healFiller); in `theirs` too
    std::vector<uint8_t> healed;
    struct Rect {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // a piece's cells [x0, x1) x [y0, y1) in it
    };
    std::vector<Rect> rects;     // the pieces', in their order
    bool covers(int x, int y) const;  // a cell of it (outside it too) within a piece's rectangle, not `bare`
    // 3.0.27-beta.47: a piece's cells with no ground joined to the outside of the ring (openBare: 1; empty: none worked
    // out) - the land past it goes on into them, up to the piece's ground
    std::vector<uint8_t> bare;
    // 3.0.27-beta.48 (the census of the sheet's 176 rings: 46465 cells of the neighbours' dry filler past their lids'
    // reach drawn black on 26 of them - ra_fild07's pit from ra_fild10, hu_fild01's -, 8315 of ours on 7 with nothing
    // drawn where a neighbour's rectangle lies over them): the makers' filler past the lids (leftFiller; 1 a cell) - a
    // neighbour's no ground here (another's lies there where it has any), ours as it was; openBare gives them to the
    // land past the ring, as the land takes our filler wherever it lies
    std::vector<uint8_t> left;
    bool leftAt(int x, int y) const;
    // 3.0.27-beta.49 (yuno_fild04 on TestHD 22.12: past its seams the canyon in stone tiles - 8368 dry cells of the
    // neighbours' chasms taken by paintRisenFiller for a sea's floor risen out of its water): the cells of the makers'
    // own pits, ours and the neighbours' (1 a cell) - black, as the game has them; a gap filled with a pit's too
    std::vector<uint8_t> pit;
    std::vector<uint8_t> mouth;  // those of them given our ground's picture (lightMouths; empty: none worked out)
    // 3.0.24-beta.76: this map's own cells in it (from ox, oy); the cells fillGaps filled (in `theirs` too, covers'
    // own: the outskirts leave them)
    int ourWidth = 0, ourHeight = 0;
    // 3.0.27-beta.64 (F157): so are those raised out of a pit's black (core/ring_black) - no map's own ground
    std::vector<uint8_t> filled;
    // 3.0.27-beta.64: what lies over a kGapPainted cell's own picture - another map's ground, more of it the nearer to
    // that map; a cell's one after another, the lowest first
    struct Over {
        uint32_t cell = 0;
        gnd::Surface surface;  // its picture and its corners' places in it
        float shows[4] = {};   // how much of it shows at the corners over what lies under it, 0-1
    };
    std::vector<Over> over;
    std::shared_ptr<const aslaid::Past> past;  // each map's ground on past its own (layPast; null: not told)
    std::vector<float> gapWater;  // 3.0.24-beta.87: a filled cell's corners' water surface (4 a cell), NaN none
    // 3.0.27-beta.31: a filled cell's water a lake's beside it reaching in (in gapWater) - its ground left as it is
    std::vector<uint8_t> lake;
    // 3.0.24-beta.94: each cell's owner - ours -1, a piece its index (the first placed there), -2 none
    std::vector<int16_t> owner;
    bool has(int x, int y) const;  // a cell of it with ground (a top)
    // 3.0.27-beta.58 (TestHD 23.12 from ama_fild01: Gonryun, hung in the sky by its makers, in a square hole of the
    // sea - 14657 of its 22500 cells with nothing drawn at): the pieces that hang (hungGround), 1 each in order. They
    // lie over the land past the ring, not in its place: it goes on under the whole of their rectangles with its sea
    // (`covers` false there), is not eased to them, begins in none of their pictures or colours
    std::vector<uint8_t> hung;
    bool hangs(int x, int y) const;  // a cell of such a piece: its ground, or its nothing where no other piece lies
    // 3.0.27-beta.46 (core/ring_light): the cells lit by another cell's lightmap, its surface lent to them - our filler
    // and theirs healed, their backdrop laid on the sea's bed, a gap's filled, the risen filler painted (1); the maps'
    // mean light's lightmap (-1 none)
    std::vector<uint8_t> lent;
    int meanLight = -1;
};

// 3.0.27-beta.70 (F167): its cells' heights, its waters and whose each cell is - none of its pictures and lights. What
// the land past it is laid by, on another thread, while the lights are eased
Merged shapeOf(const Merged& m);

// 3.0.24-beta.85 (R-B5URTU, payon: its bridge cut at the seam - pay_fild01's two spans of it, 190 south of ours over
// its own copy of the river, left out as copies of ours): a neighbour's model at (x, z) (our places) of a file of ours
// that goes on from the nearest of `ours` (that file's places) end to end - an elongated one (its long way `length`,
// along (axisX, axisZ), 1.5 times its `width` at least) offset along that way, no more than 1.5 of its length off: kept
// (a bridge's next span, a road's); one beside ours (a field's backdrop of the town's wall) a copy as before.
// 3.0.27-beta.21: one less than kSpanLeast of its length off the nearest - over it still - a copy (the town placed
// onto the field's copy, .19: each copy's wall on its twin made the next span of itself)
constexpr float kSpanLeast = 0.5f;
bool seamGoesOn(float x, float z, float axisX, float axisZ, float length, float width,
                const std::vector<std::pair<float, float>>& ours);
// 3.0.27-beta.41 (R-XAEE5X «какаято лажа с мостом»: from pay_fild01 Payon's real south bridge - the landing rule
// (core/world_place) lays the town's south 70 rows under the field's painted copy of its moat, its real bridge 32 cells
// south of the field's own - kept as our bridge's next two spans at its height, the deck flush with the grass past the
// gate; the census /root/.claude/jobs/1fd93be3/tmp/bridge/spancensus.cpp, 181 maps: 151 spans kept, 58 over the map's
// own ground, 48 of them wholly): a neighbour's span at (x, z) (our places, our middle at 0) of its long way `length`,
// its middle deeper in our ground (its half sizes ourHalfX, ourHalfZ) than half its length - wholly over ours: no next
// span of ours (its border past its portal under ours, our own piece drawn there); one across our edge still may be
constexpr float kSpanInside = 0.5f;  // of its length
bool spanInsideOurs(float x, float z, float length, float ourHalfX, float ourHalfZ);
// 3.0.24-beta.103 (the owner's frame, payon's south bridge: its halves overlapping, the neighbour's lower): a seam copy
// kept (seamGoesOn) at the height of the nearest of our places it goes on from (heights: each place's); none - `own`
float seamCopyHeight(float x, float z, const std::vector<std::pair<float, float>>& places,
                     const std::vector<float>& heights, float own);

// 3.0.24-beta.62: `oursHealed` (ours' cells, 1 a healed filler's) - those of ours the ring draws (theirs and healed)
// 3.0.27-beta.46: `file` - ours as its file has it (Merged::lent: ours' cells lit by another's by it; the same grid)
// 3.0.27-beta.48: `oursLeft` - our filler past the lids (Merged::left); 3.0.27-beta.49: `oursPits` (Merged::pit)
Merged merge(const gnd::Ground& ours, const std::vector<Piece>& pieces,
             const std::vector<uint8_t>* oursHealed = nullptr, const gnd::Ground* file = nullptr,
             const std::vector<uint8_t>* oursLeft = nullptr, const std::vector<uint8_t>* oursPits = nullptr,
             const parallel::For& run = {});
// A piece's middle from ours in world units, as merge places its cells (rounded to the ground's cells) - its models'
void offsetOf(const gnd::Ground& ours, const Piece& p, float& x, float& z);
// 3.0.27-beta.8 (worldplace's landing rule: a neighbour's painted border past its portal lies over ours): the owner of
// m's cell under (x, z) - a place of our world, our middle at 0 (world units, +z north): ours -1, a piece its index
// (Merged::owner), -2 none or off the grid
int ownerAt(const Merged& m, const gnd::Ground& ours, float x, float z);
// the index of m's cell under (x, z) (as ownerAt), -1 off the grid
long cellOf(const Merged& m, const gnd::Ground& ours, float x, float z);
// 3.0.27-beta.19 (the census of the towns by fields, /root/uagfx-tools/work/ring-census SITS: of 2248 models of theirs
// over the fields' own ground with real_towns 1108 more than 10 off it, 377 in the air - Payon's over pay_fild08,
// Izlude's 95 off prt_fild06's): a model of a neighbour's at (x, z), its foot at y (lifted, up is -y), stands on our
// ground there - a cell of ours (m's own: healed, a copy's floor levelled) whose corners' mean is within kSitsOn of it
constexpr float kSitsOn = 10.0f;
bool sitsOnOurs(const Merged& m, const gnd::Ground& ours, float x, float y, float z);
// 3.0.27-beta.19 (gef_fild06 by glast_01: its walls' and pillars' places not at their foot - 30-70 off our ground,
// each where our copy of it stood; others of its 120-170 in the air over our edge): a town's model at (x, z) where our
// painted copy of it stood - `hidden` our models left out for the town by their files (fileKey), one of its file
// within kTwinAt (each way)
constexpr float kTwinAt = 10.0f;
bool twinAt(const std::map<std::string, std::vector<std::pair<float, float>>>& hidden, const std::string& key, float x,
            float z, float within = kTwinAt);
// 3.0.27-beta.20 (the check of .19 on TestHD: from gef_fild07 Geffen's west wall sunk to its battlements - the town on
// its copy stands in its bowl, the copy's floor 40 under the field, and the field's own gate wall on the pit's rim was
// hidden with the copy): a copy's piece with no model of the town of its file within kOwnPiece (each way; twinAt) the
// field's own - gef_fild07's, gef_fild00's and gef_fild04's gate walls 50 off Geffen's, its towers 50-190; a place
// within kOwnPiece of one of `places` (each way)
constexpr float kOwnPiece = 20.0f;
bool nearAny(const std::vector<std::pair<float, float>>& places, float x, float z, float within);
// Its lift to this map's level (the far horizon's rule): two maps with water, the neighbour's ground a third under its
// own - by their waters; else by their ground's medians
// 3.0.24-beta.81 (R-S6D2VR, izlude: «у нас тут с высотами есть проблемы» - its land neighbours lowered 65-80 by
// the medians, a sea's map's its sea's bed: prt_fild08's sea 82 under izlude's, its coast a slab with a cliff): also by
// their waters where one sea lies between them - both wet by the seam facing the other (kWetSide of the cells of the
// kSideBand outer rows on that side under the water; (dx, dz) where it lies from ours, the game's cells: +x east,
// +z north; none known: not this way); else by the medians of their dry land (over their water; all of it with none)
// 3.0.27-beta.58 (F124: yuno_fild07's file names a water at 110, under all its ground - the two lakes' fields by it
// laid 210 lower than from their own side; Geffen's at 60): by the waters only where ours shows any at that level
constexpr int kSideBand = 4;
// 3.0.27-beta.59 (F128): the level of the water a map shows - NaN: none named, lava (`type` 4), or one under all its
// own ground (45 of 180 maps' files; nif_fild01's 100: the sea in a gap between two maps at it, a trench 160 deep)
float shownWater(const gnd::Ground& g, bool known, int type, float level);
constexpr int kSideSkip = 8;  // 3.0.24-beta.87: the side's border (open, filler, blackened) passed over at most
constexpr float kWetSide = 0.25f;
float liftOf(const gnd::Ground& ours, const gnd::Ground& theirs, bool ourWater, float ourLevel, bool theirWater,
             float theirLevel, float dx = 0.0f, float dz = 0.0f);
// 3.0.27-beta.32 (TestHD 18.12 on .31, gef_fild13's ring: a straight black line along gef_fild09's north edge east of
// Geffen - the next map gef_fild00's lake 20.6 over gef_fild09's beside it, the neighbour lifted to ours by its water,
// the next map by the medians; the census 18.12: 3273 such meetings over 8 on 74 rings, up to 97): a next map's water
// meeting the ring's - its wet cells (a corner under its own level) past the ring (none of the ring's cells there, no
// gap filled) beside wet cells of a neighbour (a corner under its level in `surfaces`, lifted; NaN none) or of ours
// (under `ourSurface`) kWaterMeets times at the least - the lift laying its water at that one's level: the one met most;
// NaN where none (its lift as it is). `meets`: how many times (the one met most); `by`: whose - a neighbour's index,
// -1 ours, -2 none
constexpr size_t kWaterMeets = 8;
float waterMeetLift(const Merged& m, const gnd::Ground& ours, const Piece& next, const std::vector<float>& surfaces,
                    float ourSurface, size_t least, size_t* meets = nullptr, int* by = nullptr);
// The neighbours' corners within `cells` of this map's place eased (smoothstep) from its edge's heights to their own
// 3.0.27-beta.8: `moved` (when given) out - each merged cell's change of its mean height (+y down: its models with it)
// 3.0.27-beta.42 (R-B5FYPU: Payon placed by its bridge over pay_fild01's river - the stitch sank its bank into the
// river from the field's edge, the bridge's end over the water): `held` (when given, by the pieces' order) - the
// pieces left as placed (1)
// 3.0.27-beta.44 (Payon's river by pay_fild01, TestHD 22.12: a straight strip of pebble bed just under the water - the
// field held, the next one beside it stitched down to our bed: 15 apart along their seam): `levels` (when given, by
// the pieces' order: each one's water, lifted; NaN none) - a held piece's bed under its water eased to our edge's as
// well, under the water still; the less the nearer its dry land (whole kHeldShore cells off it), its models not told
// 3.0.27-beta.59 (Payon's river by pay_fild01 once more: a straight green bar in it, a cell wide): `beds` (when given,
// bedCorners') - its bed by the ground as merged: the ease between two neighbours may bring it a little over its water
constexpr int kHeldShore = 4;
void stitch(Merged& m, int cells, std::vector<float>* moved = nullptr, const std::vector<uint8_t>* held = nullptr,
            const std::vector<float>* levels = nullptr, const std::vector<uint8_t>* beds = nullptr);
// a neighbour's corners under its own water (`levels`: by the pieces' order, lifted; NaN none): a bit of each of its
// cells' four, before easeBetween as placed
std::vector<uint8_t> bedCorners(const Merged& m, const std::vector<float>& levels);
// 3.0.27-beta.8 (worldplace's landing rule: our seam meets a neighbour's walked land 20-70 cells into it - the
// makers' border no longer between, softenBorders' slope of it hidden under ours): the stitch's width then, with
// [view3d] ease_seams (kStitch without)
constexpr int kStitchLanding = 16;
// 3.0.27-beta.19 (the owner 17.12 «похоже там какаято проблема с высотами и склейкой. проверь еще раз, и посмотри
// склейку по мсп»: from 45 cells over gef_fild07 long straight cliffs where two neighbours meet - gef_fild06|08
// along y 336; the census by the portals, /root/uagfx-tools/work/ring-census PERSEAM: 43 % of such seams' corners
// over 20 apart, gef_fild09|13 81; each neighbour lifted to ours alone, the first over another taken, nothing eased
// between them): the seams between two neighbours eased before the stitch - at a grid point where the cells of two or
// more of them meet (none of ours there) their heights to the mean of theirs (each one's own mean first); each one's
// change there carried into its own ground from the nearest such point, whole at it, none `cells` off (smoothstep):
// its relief kept. levels: each piece's water lifted (NaN none) - its corners under it kept under it, its others over
// it; fixed: pieces left as they are (hung in the sky: their edges no seam). moved (when given): each merged cell's
// change of its mean height added (+y down). Returns the corners moved
constexpr int kBetween = 16;
// 3.0.27-beta.57 (F106; from yuno_fild07 on TestHD 22.12 a light still wave 200 high over the lake where ein_fild07
// and yuno_fild11 meet: both beds eased under the lower water, the higher one's surface led down over them, 12.6 a
// cell): where two neighbours' waters stand further than this apart land parts them - all along where the higher one
// comes to the seam its bed up to a bank kBankOver over it (to the middle of the two grounds where that is higher
// still), the lower map's ground up to that, its water at the foot, each at its own level. Less apart one surface
// goes down from the one to the other over kBorderMost cells, 6 a cell at the steepest: looked at both ways, rivers
// 68-98 apart run down as rapids and would be dammed, a sea 34-92 apart (Geffen's, Izlude's, moc_fild17|18, Hugel's
// in hu_fild05's ring) shows it little and would get a straight dyke across. Of the 226 pairs of theirs on the 180
// rings ten are further apart, 119 to 256: yuno_fild07's and ein_fild06's lakes, streams' ends on eight more
constexpr float kWatersApart = 100.0f, kBankOver = 4.0f;
size_t easeBetween(Merged& m, int cells, const std::vector<float>& levels, const std::vector<uint8_t>& fixed,
                   std::vector<float>* moved = nullptr);
// The merged ground with this map's own cells taken away (no top, no walls): the ring alone. 3.0.29-beta.46: without
// its lightmaps (megabytes of them) - who builds of it has them in the atlas by their numbers
gnd::Ground ringOnly(const Merged& m);
// 3.0.24-beta.89 (R-B5URTU's left: a dark fin in payon's river - pay_fild07's plateau's wall down to its open
// margin's 0): ring's cells with no top that are not ours (a neighbour's open margin, the nothing round the ring)
// given `corners` (the outskirts' heights at the merged grid's corners, (width + 1) x (height + 1); NaN: kept) - a
// wall to them ends at the land past the ring
void nothingAtLand(gnd::Ground& ring, const Merged& m, const std::vector<float>& corners);
// 3.0.24-beta.96 (light strips along alb2trea's edges: its sea floor at 63 by its bed at 107.7 with no wall between -
// a gap one sees the sky through): each step over `least` along a shared edge with no wall gets one, of the drawn
// cell's own picture (the near or left one's, else the other's) - towards a neighbour with no top too; how many made
// 3.0.27-beta.42 (R-B5FYPU: Payon placed by its bridge, its bank not stitched to pay_fild01's river - a cliff 15-75
// high along the seam, the river bed's grass up it): `prefer` (when given, ring's cells) - a wall beside such a cell
// (with a top) of its picture
// 3.0.27-beta.44 (pay_fild01's river: a thin dark line where the ground beside a step of 0.3 was left open): the ring's
// least - under it two heights are one, rounded
constexpr float kStepLeast = 0.02f;
// 3.0.27-beta.58 (the three rings with a map hung in the sky: 1929 such walls round Gonryun, Yuno and its guild
// ground, up to 120 long, grass hanging under their islands' rock): `leave` (when given, ring's cells: hangingCells)
// - no wall from such a cell's side to nothing: its edge as its makers have it, as in the town itself
size_t closeSteps(gnd::Ground& ring, float least, const std::vector<uint8_t>* prefer = nullptr,
                  const std::vector<uint8_t>* leave = nullptr);
std::vector<uint8_t> hangingCells(const Merged& m);  // Merged::hangs' cells, 1 each; none: empty
// 3.0.24-beta.100 (a dark line along hugel's sea edges): water at the level over our healed lids (band: healFiller's)
// that lie under it where the file's cell had none (the game draws no water there, our own water follows the file) -
// a quad a cell, our map's places (the middle at 0)
terrain::Mesh bandWaterOf(const gnd::Ground& file, const gnd::Ground& healed, const std::vector<uint8_t>& band,
                          float level, float waveHeight);
// 3.0.24-beta.95: the ring's ground at a cell of the merged grid for the land past it to meet (outskirts' ringHeight):
// its mean height, or its water's surface where it lies under it (3.0.27-beta.43: `surface` - ringwater::Waters', the
// merged cells' corners', NaN none; empty: no water) - NaN where none of the ring's
float ringHeightAt(const Merged& m, int x, int y, const std::vector<float>& surface);
// 3.0.27-beta.58 (F127): its bed there - its ground's mean height where that lies under its water; NaN dry or none
float ringBedAt(const Merged& m, int x, int y, const std::vector<float>& surface);
// 3.0.27-beta.59 (F137): its water's surface at a corner of the merged grid, the highest there (farGroundOf's); NaN
// none
float ringWaterAt(const Merged& m, int x, int y, const std::vector<float>& surface);
// 3.0.27-beta.59 (F134): the ring's ground at a corner of the merged grid as it is drawn (outskirts' ringEdge): its
// cells' own height there, its water's surface where that lies over it, the mean of those where they differ; NaN none
float ringEdgeAt(const Merged& m, int x, int y, const std::vector<float>& surface);
// A mesh built of the merged ground (terrain::build: its middle at 0) moved so that this map's middle is at 0
void moveToOurs(terrain::Mesh& mesh, const Merged& m, const gnd::Ground& ours);
// A copy of `g` whose cells with no ground lie 20 units under its water at `level` (the first surface's): an open sea
// laid by terrain::water over them too. 3.0.27-beta.43 (the census 22.12: every sea's map of the 74 rings has a cell
// or up to three of no ground at its edge, 1100 of them by dry land - a canal along gef_fild01's seam): the open
// margin - a run of kOpenFrame such cells at the most from the edge in, ground behind it - goes on as that ground
gnd::Ground seaFloor(const gnd::Ground& g, float level);
// 3.0.24-beta.62 (the near ring's seams): the makers' filler round a ground (outskirts::fillerCell - a dry top of
// BLACK.BMP or BACKSIDE.BMP; of 50 maps looked at, 300-1000 cells round each field, most 30-120 units under the
// ground, level with it in geffen and morocc, now and then over it) given the nearest real cell's surface out to
// kHealReach cells, a wave a cell at a time; then their heights the same way from the ground nearest to each,
// whatever picture came (3.0.27-beta.62): each corner the real (or laid) ground's there, else that ground's nearest
// one. `healed` (when given): g's cells, 1 a healed one. The cells healed
// 3.0.24-beta.73 (R-RSEB5W; the census: raised rims on 92 maps): a neighbour's at the real ground's height alone, a
// filler over it (izlude's band at the editor's 0, 45 over its sea) laid down to it; 3.0.25-beta.30 (hugel's rim):
// ours too - the faces over it of our own ground left out (healOurBand), no ridge over the black left to hide
// 3.0.25-beta.43 (payon's south river, the desktop check 11.12): the surface taken a real picture's beside it before
// the wet filler's (BLACK.BMP under the water: not healed, the real ground's - a black band at the river's end)
// 3.0.27-beta.44 (pay_fild01's river, TestHD 22.12: a thin dark line over the water two cells inside Payon - its lids
// 0.3 over its own bed beside them, a step too small for a wall, the void under them seen through the slit; 69
// thousand such edges on 74 rings): every lid at the ground's height itself - ours stood so since 3.0.25-beta.43, and
// a neighbour never had the game's black under it to stand over
// 3.0.27-beta.17: `frame` (when given, openFrameOf's) - its cells with no ground lidded as the filler too
// 3.0.27-beta.64 (F157; ein_fild01's north: a grid of stone along the edge, a cliff's crest over every lid beside it;
// hu_fild03 to Hugel: pale rectangles four cells long): not the edge's last picture over and over - the lids as g's
// makers would have laid them (core/as_laid), by all its real ground. The heights, the light and the colours by the
// cells beside them as before
// 3.0.27-beta.59 (F132, hu_fild06's east and hugel's sea beside it: a straight yellow bar standing in the sea): where
// the makers drew the sea's bed up to their dry frame as a ramp, the ramp's cells are lids too and the bed goes on
// level under them; a lake's shore at the frame (umbala) kept - the frame's cells there at their own height
size_t healFiller(gnd::Ground& g, const outskirts::Options& o, std::vector<uint8_t>* healed = nullptr,
                  const std::vector<uint8_t>* frame = nullptr);
// 3.0.27-beta.48: the dry filler left in a healed ground - past the lids' reach (Piece::left; its cells, 1 each; none:
// empty)
std::vector<uint8_t> leftFiller(const gnd::Ground& healed, const outskirts::Options& o);
// 3.0.24-beta.62 (the neighbours' water): whether g is a sea's map - of the corners of its ground's edge (its cells
// with a top beside the map's end or an open cell) a quarter at least under its water at `level` (up is -y), as the
// outskirts tell a sea (kSeaShare): its open cells then a sea floor under the water (seaFloor), not holes
bool seaMap(const gnd::Ground& g, float level);
// 3.0.27-beta.53 (F109; of the 731 maps' 68 such ve_fild06, mjolnir_12 and ma_fild01 by their makers' black frame
// alone, a few units under the water along a half of the edge, dry ground up to 300 over it behind): and with that
// frame (wetFrameOf) taken away too
bool seaMap(const gnd::Ground& g, const outskirts::Options& o);
// 3.0.24-beta.69 (Q3; the owner 29.11 01:20: «да, делай так как предлагаешь» - «если дыра листа рядом с морской
// картой, рисовать там море, а не землю»; the full check: south of Alberta a raised flat green slab over the sea): a
// map on the merged grid - its cells' rectangle and whether it is a sea's (seaMap); a hole's sea, 0-1 (the cell (x, y)
// on no map): its nearest map a sea's and no land's map within kLandKeep cells - no channel between two maps -, eased
// over kHoleEase cells; 0 with no sea's map about
constexpr float kLandKeep = 24.0f, kHoleEase = 8.0f;
struct Box {
    Merged::Rect r;
    bool sea = false;
    uint8_t hidden = 0;  // its corners other maps hide (hideCorners): a bit each, x high | y high << 1
};
// 3.0.27-beta.58 (F122, ein_fild07's south east: a square hill of land in the open sea, in the gap between two seas'
// maps, by our land's corner behind both): tells the lands' maps' corners with other maps along both their sides over
// kLandKeep cells and only their water round the gap past them (`wet(x, y)`: a map's cell on the merged grid lies
// under its water) - by those holeSea keeps no land
void hideCorners(std::vector<Box>& maps, const std::function<bool(int x, int y)>& wet);
float holeSea(const std::vector<Box>& maps, int x, int y);
// 3.0.27-beta.58 (louyang looking west: gon_fild01 two maps off, its water 52 over the sea past lou_fild01 - a box
// standing in it, its black bed seen in under its water's edge): that sea's level there - its nearest sea's map's
// (`levels`: each map's water's, lifted), NaN where the hole is no sea's by a half, nor (3.0.27-beta.59) the world
// map's painted open sea is there (`painted`: its share, worldmap::openSea) - `alone` that one's level with no sea's
// map about; and the lift of a next map to lay its water at the level of the sea its wet outer cells stand by -
// `seaAt(x, y)` that at a cell of our grid past its sides, NaN for none (the ring's, another next map's, land) -, the
// middle one's of them; NaN (its lift as it is) under kWaterMeets of them or under kSeaSides of all its sides: a
// river's mouth. `meets`: how many
constexpr float kSeaSides = 0.1f;
float holeSeaLevel(const std::vector<Box>& maps, const std::vector<float>& levels, int x, int y, float painted = 0.0f,
                   float alone = std::numeric_limits<float>::quiet_NaN());
float seaMeetLift(const gnd::Ground& ours, const Piece& next, const std::function<float(int x, int y)>& seaAt,
                  size_t* meets = nullptr);
// 3.0.27-beta.48 (nif_fild02's south pit: a hollow 24 deep in its land, the sea over it - Niflheim lies in the open sea
// of the world map's painting, and that sea was laid on the land wherever it is): how far past the maps a corner of the
// merged grid lies, for that sea - 1 off the lands' maps (a sea's its own sea) and in their outer kSeaEdge cells, none
// (0) as many further in
constexpr int kSeaEdge = 8;
float pastMaps(const std::vector<Box>& maps, int x, int y);
// 3.0.27-beta.59 (F145, amatsu looking north: a narrow bar of land in the open sea, 45 cells of it): the sea's share by
// that painting and by a hole of the sheet put together, 0-1 - each eases out where its own sea ends; the greater of
// the two left a ridge of land along the line they cross at, and a needle for a cape (gef_fild09's west)
float seaOfBoth(float painted, float hole);
// 3.0.24-beta.72 (R-R5PM44 «двойная стена»; the census of 176 maps after .71: 19211 models left out by the seams, 10544
// of them the fields' own trees): whether a neighbour's model of a file of ours by the seam is a copy to leave out -
// only between a town and a field (a field keeps a backdrop of the town's walls by its edge; a map with «fild» in its
// name is a field), never of the game's common folders (나무잡초꽃 trees and flowers, 외부소품 and 내부소품 props);
// `file` as the .rsw names it (CP949)
// 3.0.27-beta.43: nor a tree or a reef out of a town's own folder (페이욘\소나무, 리히타르젠\나무02, 등대섬\암초 - its name
// ends so, digits after it at most; 나무울타리 is a fence): the fields' own stand by Payon and Hugel, no copy of the town
bool seamCopy(const std::string& ourMap, const std::string& theirMap, const std::string& file);
// 3.0.27-beta.43 (TestHD 22.12: in Payon's ring pay_fild01's own gate gone from the bridge's south end, Payon's nearest
// of its file 959 off; the census: 100 of pay_gld's buildings and fences by Payon gone too, ours 394-1668 off): whether
// a neighbour's model at (x, z) of a file of ours (seamCopy) stands for one of ours - one of `ours` (the places of ours
// of its file) within kCopyPlace of it (moc_ruins' walls 14-22 off Morocc's, prt_fild08's banners 3-15 off Izlude's) or
// a piece of its painted copy of us (`painted`: backdropOf's, their places) within kCopyPart (the gates, posts and
// steps in the wall painted on prt_fild05 and prt_fild06: 28-82 from it), each way; otherwise it is the neighbour's own
constexpr float kCopyPlace = 40.0f, kCopyPart = 100.0f;
bool copyOfOurs(float x, float z, const std::vector<std::pair<float, float>>& ours,
                const std::vector<std::pair<float, float>>& painted);
// 3.0.24-beta.73: a map's .gat (core/ground_way's: "GRAT", two version bytes, its width and height, then 20 bytes a
// cell from y 0 - four heights and a type) by the ground's cells, two by two of it each: 1 one a character walks on (a
// type other than 1 or 5); empty when it is not the ground's twice
// 3.0.24-beta.160 (the owner 6.12 «да, делай оба пункта»: from Geffen's ring gef_fild07's border by the seam - its
// copy of Geffen's floor, a pit 40 under the field - not eased: its edge's cells walked on): of 21 maps' .gat the last
// column and row all of type 0, the one before them none - the editors' zeros, read as the one before them
std::vector<uint8_t> walkOf(const std::vector<uint8_t>& gat, int width, int height);
// 3.0.24-beta.159 (R-SC9HX6 «два Геффена»: from gef_fild07 in 3D its own copy of Geffen's walls and houses by its
// east edge - the makers' backdrop, the town seen from the field - stood 120-350 in front of the real town the ring
// draws past the seam; the census of the fields by the towns, /root/uagfx-tools/audit/backdrop: such copies stand
// within 300 of the town, their twins in it within 450 of the field; a field's own building of a town's file - Payon's
// gate on pay_fild01 - has its twin 924 in): a field's model that is its backdrop of a town beside it in the ring -
// seamCopy's (a field and a town, not the common folders), within kBackdropReach of the town's ground, the town
// having one of its file within kTwinReach of the field's; not a deck (decksOf: a bridge's span a character walks on)
// and not going on end to end (seamGoesOn) from the town's of its file, a deck of its file or another so kept
constexpr float kBackdropReach = 300.0f;
constexpr float kTwinReach = 450.0f;
constexpr float kDeck = 10.0f;  // a .gat cell this far over its ground cell (world units, up is -y): a deck
struct FieldModel {
    std::string file;                                   // as the .rsw names it (CP949)
    float x = 0, z = 0;                                 // its place in the field's world (the .rsw's x, z)
    float axisX = 1, axisZ = 0, length = 0, width = 0;  // its long way and sizes there (0: its file not read)
    bool deck = false;                                  // decksOf's at its place
};
// a file's name as the backdrop's lists key it: its ASCII letters small
std::string fileKey(const std::string& file);
// how far (x, z) is from the rectangle x0..x1, z0..z1 (0 inside it)
float fromBox(float x, float z, float x0, float z0, float x1, float z1);
// The .gat's cells (its width x height, row by row from y 0) over their ground cell by more than kDeck - 1 a deck a
// character walks on or beside (a bridge's span, its rail, a pier); empty when the .gat is not the ground's twice
std::vector<uint8_t> decksOf(const std::vector<uint8_t>& gat, const gnd::Ground& g);
// The field's models that are its backdrop of the town (their indices, ascending): `fieldHalfX`, `fieldHalfZ` its
// ground's half sizes (its middle at 0, 0); `townAt` the town's places of each file (by fileKey) in the field's world;
// x0..x1, z0..z1 the town's ground there
std::vector<size_t> backdropOf(const std::string& field, const std::string& town, const std::vector<FieldModel>& models,
                               float fieldHalfX, float fieldHalfZ,
                               const std::map<std::string, std::vector<std::pair<float, float>>>& townAt, float x0,
                               float z0, float x1, float z1);
// 3.0.24-beta.160 (the owner 6.12 «да, делай оба пункта»: gef_fild07's copy of Geffen hidden in 3D, its floor stayed -
// a paved pit 40 under the field by the seam, dark walls round it; the census of the 18 fields by a town,
// /root/uagfx-tools/audit/backdrop/floorcensus: gef_fild00, gef_fild04 and gef_fild07's copies of Geffen stand in such
// pits, some 1000 cells each, the rest level with their fields): the field's cells under its painted copy of the town -
// inside the hull of the copy's models (their places `copyAt`, the .rsw's x, z), no one walks on them, dry, their mean
// kFloorDrop or more under the walked land within kFloorRing round the hull (up is -y), and those joined to them
// kFloorJoin or more under it within kFloorGrow of the hull (gef_fild07's gate stairs' landing 16 under the field); of
// them the parts reaching the map's edge (the seam's side) alone. width x height, 1 a cell of the floor; empty: none
constexpr float kFloorDrop = 20.0f, kFloorJoin = 10.0f;
constexpr int kFloorRing = 6, kFloorGrow = 6;
std::vector<uint8_t> copyFloorOf(const gnd::Ground& g, const std::vector<uint8_t>& walk, bool water, float waterLevel,
                                 const std::vector<std::pair<float, float>>& copyAt);
// The floor's cells levelled with the land round it: its corners a smooth fill (each the mean of the four beside it)
// between the corners of the field's cells beside it as they are; at the map's edge left free - the town's border past
// the seam eased to it after (softenBorders; the town's own edge a ridge 40 over Geffen's fields, a pit by gef_fild04's
// west end). moved: each cell's change of height (+y down). The cells levelled
size_t levelFloor(gnd::Ground& g, const std::vector<uint8_t>& floor, std::vector<float>* moved = nullptr);
// The floor's faces given textures of their own (copies of theirs, named as they are): its cells' tops and walls and
// the walls beside it facing it - for the own ground to leave them out where the ring draws the floor levelled
// (OwnGround::fillerTextures). 1 a texture of the copies (g's textures' count; empty: none made); originalOf: each
// surface's own before the split (the old ones their own index)
std::vector<uint8_t> splitFloor(gnd::Ground& g, const std::vector<uint8_t>& floor, std::vector<int32_t>& originalOf);
// g's cells' surfaces back to the ones splitFloor copied them from (the ring's copy of our ground: its floor drawn)
void unsplit(gnd::Ground& g, const std::vector<int32_t>& originalOf);
// 3.0.25-beta.30 (hugel's rim: «Своя земля» on, a white strip 4.5 over the sea along its east edge, a black band under
// it): our band for the ring - `ours` (file's copy) healed (healFiller, the lids at the real ground's height; healed: 1
// a band cell), and file's faces over the band (splitFloor: the filler's tops, its walls, the walls beside it facing
// it) textures of their own, 1 in leftOut (OwnGround::fillerTextures - the 3D view leaves them out where the ring
// draws the band, as Renderer::dropBand the game's with the ring alone); ours' textures kept in step with file's (the
// merged grid's neighbours' after them, as the own ground's pictures). The cells healed
size_t healOurBand(gnd::Ground& file, gnd::Ground& ours, const outskirts::Options& o, std::vector<uint8_t>& healed,
                   std::vector<uint8_t>& leftOut);
// 3.0.27-beta.17 (the owner's check 17.12, moc_fild10's east edge in the game's own view: a black strip two cells wide
// between our ground and the ring's - the filler beside it lidded, the last column with no ground at all left open: the
// game draws nothing there, the ring no cell of ours but the healed): the makers' open margin round the ground - its
// cells with no ground joined to the map's edge through such cells, within kOpenFrame of it (one cell on 23 of the
// census's 83 maps, three round prontera; deeper a sea or a gap between islands); none on a map hung in the sky
// (hungGround). g's cells, 1 the margin's (none: empty); healOurBand lids them as the filler
constexpr int kOpenFrame = 4;
std::vector<uint8_t> openFrameOf(const gnd::Ground& g);
// 3.0.27-beta.43 (the census 22.12 of the 74 rings' maps: a canal round moc_fild17 - its row 1 BACKSIDE.BMP 25 under
// its water, dry land behind; payon's row 0 BLACK.BMP in its river; 15 maps have such cells): the makers' frame under
// the water - from the edge in, past open cells (kOpenFrame at most), a run of kWetFrame wet cells of their filler
// (outskirts::fillerTexture) at most with ground behind it, and the corner two such meet in. A wide bed of it
// (alberta's sea) is none. g's cells, 1 the frame's (none: empty): lidded as the dry filler is (healFiller's `frame`)
// 3.0.27-beta.47 (cmd_fild08's south from the next map: a black rectangle under its river's end - nine rows of
// BACKSIDE.BMP, as the dry band beside them; cmd_fild06's too, mjolnir_09's few; the other maps' runs are 4 at the
// most, alberta's sea's 10 and more): nine deep yet, four before
constexpr int kWetFrame = 9;
std::vector<uint8_t> wetFrameOf(const gnd::Ground& g, const outskirts::Options& o);
// Of the places (the .rsw's x, z in g's world) those on a cell of the floor, their indices
std::vector<size_t> onFloor(const gnd::Ground& g, const std::vector<uint8_t>& floor,
                            const std::vector<std::pair<float, float>>& places);
// 3.0.24-beta.79 (the owner 29.11 on gef_fild07: «стыки между картами ... получилось немного некрасиво», «посмотри на
// нарисованную карту мира», idea 1 «надо делать»): a neighbour's border by a seam - its land no one walks on (walk:
// walkOf's) within kBorderMost cells of a side where another map's ground lies across, reached from that side over
// such land alone (no walked cell, no water; one of no top let through) - eased to a slope from its walked land's edge
// to the height across (acrossAt: of the cell (x, y) just past g's edge, in g's own heights; NaN none): the makers'
// ledges, trenches and ridges between two maps gone - whole within kBorderFull cells of the seam, less past it; its
// walked land, its water and what lies deeper in as they were. moved: each cell's change of height (+y down: its
// models moved alike). Returns the cells eased
constexpr int kBorderFull = 16, kBorderMost = 24;  // eased whole up to kBorderFull, less to none at kBorderMost
// 3.0.27-beta.22 (.21 checked on TestHD 17.12 from moc_fild12: moc_fild17's plateau no one walks on a straight wall 230
// over the oasis by its seam with moc_fild18 - the makers' moat round its edge, a cell under its own water, stopped
// the easing): the way from the seam let through such cells (wet, no one walks on) within kMoatMost of the edge - the
// moat as it was, the land behind it eased; a sea's wide water stops it still
constexpr float kMoatMost = 4.0f;
// 3.0.24-beta.83 (the desktop check 29.11, prontera's corner by izlude's sea: sheets of its water over its border eased
// down towards the sea's bed, a saw of water where the slope crossed its level): a map with water - its dry land eased
// no lower than this over its water (its water stays on the cells it was on)
constexpr float kDryOverWater = 0.5f;
size_t softenBorder(gnd::Ground& g, const std::vector<uint8_t>& walk, bool water, float waterLevel,
                    const std::function<float(int x, int y)>& acrossAt, std::vector<float>* moved = nullptr);
// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть мир», idea 6 «надо
// делать»): the next maps past the near ring on our grid (the outskirts' far ground) - each piece placed and lifted as
// a neighbour, its topped cells' corners' heights; a corner how much it is theirs: 1 inside, less within kFarEase of a
// piece's edge, 0 off them (two over one: the more theirs); its light the corner's cells' lightmaps against the
// piece's mean (0.3-2). Corners `margin` round our ground. alsoLand: a corner (our grid) of the near ring's own land -
// no edge of theirs against it (none of theirs there either). A gap narrower than 2 kFarGap between land (theirs, the
// ring's) closed with theirs - its height the nearest of theirs (the sheet's places leave a few cells between)
constexpr int kFarEase = 12, kFarGap = 8;
struct FarGround {
    int x0 = 0, y0 = 0, w = 0, h = 0;  // its corners' box on our grid: x0 .. x0 + w - 1
    std::vector<float> height, share, light;
    // 3.0.27-beta.62 (F150): its painted light there, 0-1 of the whole (< 0: none lies there)
    std::vector<float> bright;
    std::vector<float> water;  // 3.0.24-beta.83: a wet cell's corner its piece's water level, lifted (NaN: none)
    std::vector<uint8_t> sea;  // 3.0.27-beta.58: 1 where that piece is a sea's map
    std::vector<float> moved;  // 3.0.27-beta.59: how far the ring's height by it laid it down (up along -y); none: not
    std::vector<uint8_t> dried;  // 3.0.27-beta.59: 1 a corner its water is left out at (kFarTilt); empty: none
    std::vector<uint8_t> sunk;   // 3.0.27-beta.59: 1 their dry land laid down under the ring's water by it
    std::vector<uint8_t> whose;  // 3.0.27-beta.63: the piece the water is of, among
    std::vector<std::array<int, 4>> boxes;  // their boxes (FarPoint::box); none past the 255th
    std::vector<float> albedo;  // 3.0.24-beta.92: a corner's colour, 3 each (its cells' pictures' means; < 0 none)
    outskirts::FarPoint at(int x, int y) const;  // off them: share 0
    bool leftDry(int x, int y) const;            // whether a cell of our grid has such a corner
    bool underRing(int x, int y) const;          // whether one laid down so, no water of theirs left out by it
};
// 3.0.27-beta.19 (the owner 17.12 «посмотри склейку по мсп»: on the horizon from gef_fild07 a green plateau over the
// ring, its face sheer - the next maps lifted to ours by the medians alone; the census FARSTEP: 398 of 687 corners by
// the ring's edge over 20 apart): landHeight - the ring's land's height at a corner of our grid (NaN none there):
// theirs on it or beside it at its height, that change carried into theirs, none kFarJoin off (smoothstep; their
// relief kept, their water's corners kept under it)
constexpr int kFarJoin = 16;
// 3.0.27-beta.33: that change carried smooth between such corners of different changes (a concave corner of the
// ring's land: no crease up its bisector) - relaxed this many sweeps each way
constexpr int kFarSmooth = 32;
// 3.0.27-beta.59 (F137; cmd_fild08's east, ein_fild07's west: plates of water over black pits by the ring's edge): a
// water of theirs (no sea) stays where the ring's height lays its ground down no more than kFarTilt. Lower it lay on
// a slope: down with its ground only where it flows into the ring's own (landWater - its surface at a corner of our
// grid by the ring's edge, NaN none), over their dry land laid under that too; else none there, the land on over it as
// the ground round it, its light and colours too - what is left of the water behind a bank kBankOver over it
constexpr float kFarTilt = 2.0f;
FarGround farGroundOf(const gnd::Ground& ours, const std::vector<Piece>& pieces, int margin,
                      const std::function<bool(int x, int y)>& alsoLand = nullptr,
                      const std::function<float(int x, int y)>& landHeight = nullptr,
                      const std::function<float(int x, int y)>& landWater = nullptr, const parallel::For& run = {});
// The ring's neighbours eased by their seams together (softenBorder each): across a seam with ours our height (it
// stays: the game's own near), between two neighbours the middle of their two edges (both eased to it: they meet)
struct Border {
    gnd::Ground* g = nullptr;
    float lift = 0.0f;          // its heights + lift: ours (up is -y)
    int x0 = 0, y0 = 0;         // its first cell in our grid (firstCellOf)
    std::vector<uint8_t> walk;  // walkOf's; empty: none read - left as it is
    bool water = false;
    float waterLevel = 0.0f;
    float waves = 0.0f;         // 3.0.27-beta.48: its waves' height - the water reaches that much over its level
    std::vector<float> moved;   // out: each cell's change of height
};
size_t softenBorders(const gnd::Ground& ours, std::vector<Border>& maps, const parallel::For& run = {});
constexpr float kSeaBed = 20.0f;   // a sea floor's cells under its water (seaFloor's)
constexpr int kBackdropEdge = 12;  // cells from the edge a backdrop's land lies within
constexpr int kBackdropPast = 6;   // cells past the edge the world is looked at
constexpr int kWalkKeep = 3;       // cells round one walked on kept (a way's landing)
constexpr int kBankOff = 4;        // cells of a land's bank under the water: laid down with it (3.0.27-beta.59)
// 3.0.27-beta.60 (F146): the slope from the land kept down over the backdrop laid on the bed - this steep on the mean,
// at most as many cells wide, on the bed this many cells before the map's edge
constexpr float kSlopeSteep = 1.2f, kSlopeMost = 9.0f;
constexpr int kSlopeOff = 2;
constexpr float kSlopeStays = 4.0f;  // what stands on a cell of it stays where that is lower by no more on the mean
// a town's paving by its picture's name (a city's, a village's floor): its quay stands upright by the water
bool pavingTexture(const std::string& name);
// 3.0.24-beta.76 (R-3YAQNJ «на краю карти видно артефакти зшивки між картами, потрібно заповнити порожнини»: by
// prt_fild06 two rows of nothing past prt_fild08's ground, and in the five-row gap of the places the outskirts' bed 94
// between beds of 100 and 110 - a pale band across the sea): a cell with nothing whose row or column meets ground on
// both sides within `most` cells filled across - its corners eased from one side's edge to the other's, the nearer
// side's surface; in `theirs` and `filled`. Not ours (the game's and the outskirts'), not deeper than kGapMargin within
// a piece's rectangle (a map's own holes), not in a piece `keepOpen` names (hung in the sky: yuno, gonryun).
// 3.0.27-beta.30 (TestHD 17.12: nine rows of nothing under Geffen's south wall, x 30..89, the lake maps placed by the
// portals nine rows off - the outskirts there a flat shelf at the town's rim with a straight drop and a staircase at
// its end; west of Hugel a trench of 14 with sheer dark walls between it and hu_fild03; 14 between prt_gld and
// prt_fild06 south of prt_fild01/02): kGapFill 8 -> 16. The census of the 74 rings: those and nothing else (13677
// cells); 20-24 would reach gaps of 17-21 (moc_fild20's west, Morocc's west, mjolnir_06's south-west) where one
// column's ease differs from the next - streaks, a sea on one side: left to the outskirts
constexpr int kGapFill = 16, kGapMargin = 4;
// 3.0.24-beta.87 (R-B5URTU's left: a dry strip between payon's river and pay_fild07's over its open rows filled):
// waterAt - the water's surface over a cell of the merged grid (ours or a neighbour's, lifted; NaN none or dry): a gap
// whose two sides both have it gets it too (Merged::gapWater), eased between them as the heights are.
// 3.0.27-beta.31 (TestHD 17.12 on .30: a step of 3-5 at the west end of the band filled under Geffen's south wall, by
// the land beside it; the census: 35 dry pits under gef_fild09's lake by that band in gef_fild07's and gef_fild13's
// rings): the filled ground a membrane over its corners - those it shares with ground not filled held, each other the
// mean of the four round it (under the water laid across, if any), held as eased by nothing; a lake beside the
// filled cells reaches over those dipping under it (Merged::lake, their ground as it is) where the walls it takes away
// by it (kApartWall) stand higher, all told, than those it makes by dry land under it, nothing, the grid's edge or
// another water (gef_fild07's band: 89 sides by the lake, 3 by nothing at its open east end; gef_fild00's strip between
// a lake and dry land under it, 89 by 90: left)
size_t fillGaps(Merged& m, int most, const std::vector<uint8_t>& keepOpen = {},
                const std::function<float(int x, int y)>& waterAt = nullptr);
// 3.0.27-beta.47 (mjolnir_09 from above: a black slit a cell wide along two neighbours' outer edges; of the 74 rings 58
// with such cells, 40939 in all - Prontera's margin, pay_arche's bands): Merged::bare worked out, after the gaps are
// filled - not in the pieces `keepOpen` takes (a map hung in the sky). How many. 3.0.27-beta.48: and the filler left
// past the lids (Merged::left), wherever it lies
size_t openBare(Merged& m, const std::vector<uint8_t>& keepOpen = {});
// 3.0.27-beta.53 (F107): what is drawn at a cell of our grid - ours, the neighbours', the lids over our filler, a gap's
// filled (its picture's number the merged ground's) - for the land past it to begin in; false: none there, a pit, a
// filler's picture, one the land takes. ourTaken: ours the land takes (outskirts::fillerCellsOf; 0 none). Both are
// asked as they are then: kept as long as it
landrim::Shown shownOf(const Merged& m, const std::vector<uint8_t>& ourTaken);
// 3.0.27-beta.64 (F157, core/as_laid): Merged::past - each map's ground (what is drawn of it: shownOf) on past its own
// as its makers would have laid it: over the maps' after it (core/seam_rim), over what no map laid (`filled`,
// core/gap_pictures) and past the ring's end (core/land_rim). After the last step that gives the cells their pictures
void layPast(Merged& m, const std::vector<uint8_t>& ourTaken, const parallel::For& run = nullptr);
// for a rim over our grid's cells (landrim::Rim's last): what the map its nearest cell is of has there; none told
// without Merged::past. m is asked later: kept as long as it
landrim::Rim::Laid laidOf(const Merged& m);
// 3.0.27-beta.25 (moc_fild12 on TestHD 17.12: a black slit along its south crest - moc_fild17's west frame, BACKSIDE.BMP
// at 50 under its sea's 25 (a wet filler: its sea's floor, never healed), placed by the portals by our edge and stitched
// up to it 400 over its water): a neighbour's cell with a filler's picture (outskirts::fillerTexture) some corner of
// which stands out of its water after the easing and the stitch (3.0.27-beta.43: `surface` - ringwater::Waters', the
// merged cells' corners', NaN none: out) - of a piece with no water known (levels[owner] NaN) left as it is - given the
// nearest real picture's surface (the merged grid's cells with a top not a filler's, ours too; 8 ways, a wave a cell
// at a time), its heights kept. Not ours, not our healed band, nor (3.0.27-beta.49) a pit's (Merged::pit). The cells
// given
size_t paintRisenFiller(Merged& m, const std::vector<float>& levels, const std::vector<float>& surface);
// 3.0.27-beta.49 (hu_fild02's west by hu_fild01's chasm, ra_fild10's south by ra_fild11's: our lit ground cut off
// straight by the black across the seam): a neighbour's pit (Merged::pit) in the makers' black picture beside our lit
// ground, or our lids by the seam, gets the nearest one's picture, kMouthReach cells round it, its colour black - the
// colours' ease to ours' (ringcolour::kTintReach, as many) fades it out. Over the lids, the filled gaps and another
// neighbour's few cells between, they as they are; a neighbour's own ground by its own chasm as its makers have it.
// Its heights and its painted light its own; not under a water. The cells given
constexpr int kMouthReach = 8;
size_t lightMouths(Merged& m, const std::vector<float>& surface = {});
// a cell's top in another colour: a surface of its own, one for each surface and colour (`made`: those there are)
using Recoloured = std::map<std::pair<int32_t, uint32_t>, int32_t>;
void recolour(gnd::Ground& g, size_t cell, uint32_t colour, Recoloured& made);
// a map hung in the sky by its makers: a fifth of its cells with no ground at least (yuno 29.8 %, gonryun 65.1 %; the
// rest 6.8 % at most - Prontera's open margin all round, pay_arche's bands 23.6 %) and, the columns and rows by its
// edges nine tenths open or more taken away, a tenth of the box left open at least (yuno 19.4 %, gonryun 56.3 %; the
// rest 2.3 % at most, pay_arche 0)
bool hungGround(const gnd::Ground& g);
// The piece's first cell in our grid (merge's place for it)
void firstCellOf(const gnd::Ground& ours, const Piece& p, int& x, int& y);
// What lies past a sea's map's edge (sinkBackdrop's look, waterPast's answer): land; a map's water; the sheet's sea - a
// hole of the sheet by a sea's map, the outskirts' sea there (3.0.27-beta.26: a guess - no map's)
enum Past : int { kPastLand = 0, kPastMapWater = 1, kPastSheetSea = 2 };
// 3.0.24-beta.73 (R-RSEB5W «а можно чтото с этими стыками сделать между картами?»: izlude's north - Prontera's cliff
// and meadow at the editor's 0, 45 over its sea, the town's north way's landing on it - stood a long strip between
// prt_fild06's sea and its own in the ring): a sea's map's land (a cell with a corner over its water at `level`) within
// kBackdropEdge of its edge and kWalkKeep off any cell walked on (`walk`: walkOf's) - the makers' backdrop of the land
// past it - laid kSeaBed under the water where past that edge lies a map's water: `mapWaterPast(x, y)` (a Past), a
// cell of g's grid past its edges (kBackdropPast off). 3.0.27-beta.26 (tur_dun01's frame round its island 43 over the
// open sea): with the sheet's sea past it only the makers' frame - a filler's picture (outskirts::fillerTexture) - laid
// down; their land kept (that sea a guess: alberta's hills 60-110 over its water by its edges in alb2trea's ring).
// 3.0.27-beta.39: laid on the sea's bed beside them - as deep, in its picture (the map's cells under its water, not
// its filler) - kSeaBed under where the map has none. 3.0.27-beta.59: a land's bank under the water with it, on the bed
// past it (kBankOff), the bank of what stays no bed for them. 3.0.27-beta.60: by the land kept a slope down to the bed,
// no higher than the land laid down stood. The cells of land laid down; `laid` (when given): each cell laid under the
// water so, the banks too, and what of the slope went down by over kSlopeStays, 1 - what stood on them goes with them
// (ringstands::onLaid); empty: none
size_t sinkBackdrop(gnd::Ground& g, float level, const std::vector<uint8_t>& walk,
                    const std::function<int(int x, int y)>& mapWaterPast, std::vector<uint8_t>* laid = nullptr);
// 3.0.27-beta.26 (alb2trea on .25: round tur_dun01 a square wall 43 over the open sea - its makers' frame, its outer
// cells at -108 over its water at -65; past it no map, a hole of the sheet the outskirts lay as sea, so sinkBackdrop
// kept it): sinkBackdrop's look past a sea's map's edge (`x`, `y` in our grid; a Past) - in a map's box (`maps`: ours
// first, the neighbours' as placed, the next maps' past them; the first holding it) that map's water there (`wetIn`:
// the box's index, the place in it); in none, a hole of the sheet: the sea the outskirts lay there - holeSea over
// `holeMaps` (as theirs: ours and the neighbours') at a half at least; no `holeMaps` (our water not known): no sea
int waterPast(const std::vector<Box>& maps, int x, int y, const std::vector<Box>* holeMaps,
              const std::function<bool(size_t k, int lx, int ly)>& wetIn);
// A map's water past the ring (3.0.27-beta.43: the ring's own neighbours' - ringwater::meshOf) on the cells the game
// lays it on (terrain::water's: a top with a corner under its level less the waves' height) where the sheet puts it
// (moved by offsetOf from ours, lifted by p.lift) - flat at its level, its cells
// joined into rectangles within kWaterChunk cells a side (the renderer places each triangle on the processor every
// picture: Izlude's sea is 11622 cells), its picture every four cells as the game's (texture coordinates past 1:
// drawn wrapped)
constexpr int kWaterChunk = 32;
// 3.0.27-beta.27 (the far bend: k L^2 / 4 of a slit between a long edge and the water beside it): the rectangles
// within blocks of this many cells a side, at its multiples in the neighbour's own cells (outskirts::kSeaEdge's)
constexpr int kWaterRun = 16;
static_assert(kWaterChunk % kWaterRun == 0, "a chunk whole blocks");
// 3.0.24-beta.94: `mine` - whether its cell (x, y) is its own in the merged grid (null: all): another's left out
terrain::Mesh waterOf(const gnd::Ground& ours, const Piece& p, float level, float waveHeight,
                      const std::function<bool(int x, int y)>& mine = nullptr);
// 3.0.27-beta.58 (F33): those cells of its grid, 1 each; and its water laid on the cells given (farshore::grow's).
// 3.0.27-beta.59: `top` its corners' heights where it runs down to the sea past it (farshore::Sheet's; empty: level) -
// a cell with a corner off the level a quad of its own
std::vector<uint8_t> wetOf(const gnd::Ground& g, float level, float waveHeight,
                           const std::function<bool(int x, int y)>& mine = nullptr);
terrain::Mesh waterOf(const gnd::Ground& ours, const Piece& p, float level, std::vector<uint8_t> wet,
                      const std::vector<float>& top = {});
// `from` after `to`: its batches' and chunks' firsts moved on, a batch's texture t to textures[t] (none given: kept;
// past its end: -1), its vertices and chunk boxes shifted by (dx, lift, dz)
void appendMesh(terrain::Mesh& to, const terrain::Mesh& from, const std::vector<int>& textures, float dx = 0,
                float lift = 0, float dz = 0, const parallel::For& run = {});

}  // namespace uagfx::nearring
