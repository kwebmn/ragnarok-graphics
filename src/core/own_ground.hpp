#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/game_camera.hpp"
#include "core/gnd.hpp"
#include "core/map_axes.hpp"

namespace uagfx::own_ground {

// 3.0.4-beta.10 (the user: «сделай 1», «продолжай делать прототип»): the own ground (core/terrain.hpp) drawn by the
// driver in place of the game's ground draws - where the game would put its vertices, in the game's own colours, and
// on past its far plane, where the game cuts its ground off.

// The game's two-texture vertex (FVF_TL2): its screen place, colours and both texture coordinates.
struct Tl2 {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
    float u0, v0, u1, v1;
};
static_assert(sizeof(Tl2) == 40, "the game's FVF_TL2 vertex");
// 3.0.4-beta.14: its one-texture vertex (FVF_TL1) - the models' draws
struct Tl1 {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
    float u, v;
};
static_assert(sizeof(Tl1) == 32, "the game's FVF_TL1 vertex");

// The camera, world to view: rows into the view's x, y, z (as ground.cpp's seams take it) and its place
struct View {
    float r[9];
    float eye[3];
};
// From the renderer's view -> world (the view's axes in the world, then its place); false: no inverse
bool viewOf(const float viewToWorld[12], View& out);
inline void toView(const View& v, const float w[3], float out[3]) {
    const float x = w[0] - v.eye[0], y = w[1] - v.eye[1], z = w[2] - v.eye[2];
    out[0] = x * v.r[0] + y * v.r[3] + z * v.r[6];
    out[1] = x * v.r[1] + y * v.r[4] + z * v.r[7];
    out[2] = x * v.r[2] + y * v.r[5] + z * v.r[8];
}
// 3.0.5-beta.13: toView's depth as one row - (x, y, z, 1) dot out
inline void depthRow(const View& v, float out[4]) {
    out[0] = v.r[2];
    out[1] = v.r[5];
    out[2] = v.r[8];
    out[3] = -(v.eye[0] * v.r[2] + v.eye[1] * v.r[5] + v.eye[2] * v.r[8]);
}

// The depth the game gives a view depth zd (ProjectVertex 0x412cb0), and past its far plane, where it has none, the
// room left below 1: the game's up to kSqueeze before the far plane, the rest squeezed in after it - the far ground
// hides its own hills in order and nothing of the game's lies there
constexpr float kSqueeze = 10.0f;
float depthOf(const camera::Projection& p, float zd);
// 3.0.27-beta.33 (TestHD 18.12 over Geffen in the winter: the snow ending in a ring round the eye, the land past the
// 3D view's sight green): the view depth of a depth of the picture - depthOf's squeeze undone past the far plane (the
// shaders' bedDepth, ground_life_ps's what faces up there); the game's own as its projection
float viewDepthOf(const camera::Projection& p, float depth);
// 3.0.4-beta.22 (R-ZZN7GY «всеравно осталась черная полоса на воде»): the view depth the own far models and water are
// drawn from - where the squeeze begins: what the game draws past it (its water, its models up to the far plane) lies
// behind the own ground's squeezed depth there, though nearer, and is hidden by it (the game's water between 1490 and
// 1500 behind the own bed: a black strip, the far water beginning at 1500)
inline float ownFrom(const camera::Projection& p) { return p.farZ - kSqueeze; }
// 3.0.24-beta.78 (the owner: «есть какаято дымка - ее надо убрать», «вдали какието полосы»): the far land bent under
// the horizon - past `from` (the 3D view's sight: the game's own world ends there) a place drops by k times the square
// of how far past it lies (down: +y in the file's places); k from the eye's height over the ground so that the land's
// own horizon lies at `horizon` (the eye's line to the land rises up to it and falls past it): the world's end past
// it is hidden by the land itself, no haze needed. The height kept within kBendLeast - kBendMost
struct Bend {
    float eye[3] = {0.0f, 0.0f, 0.0f};  // the file's places
    float from = 0.0f, k = 0.0f;        // k 0: none
    float horizon = 0.0f;               // 3.0.24-beta.82: where the land's own horizon lies (bendDip)
};
constexpr float kBendLeast = 30.0f, kBendMost = 3000.0f;
Bend bendFor(const float eyeFile[3], float groundFile, float from, float horizon);
float bendDrop(const Bend& b, float x, float z);
// 3.0.27-beta.34 (TestHD 18.12 over Izlude in the winter: the far land green past some way off, white with
// [view3d] world_bend 0): a height of the far land as it lies, the bend's drop taken back - `distance` along the ground
// from the eye, k signed as the drop lies in the height's places (the world's: the axes' y); the shaders' ground_life_ps
// measures the snow's water line on it (its Constants.targetSize the bend's from and that k)
float unbentHeight(float y, float distance, float from, float k);
// 3.0.24-beta.82 (the desktop check 29.11, izlude from high up: the far landmarks' strip floated over a band of sky):
// how far under the eye's level the land's own horizon lies - the sine of the eye's line to it (the sky's rise, -dir.y,
// that far down); 0 with no bend. The strip of the far landmarks goes down by it, its feet on that horizon
float bendDip(const Bend& b);
// 3.0.27-beta.52 (TestHD 22.12, alb2trea by night: the sea by the horizon bluer than the sea before it): whether the
// eye's way `dir` (the file's places, down +y; of any length) meets the sea drawn past the land (outskirts::seaFrame:
// at `level`, out to half[0] and half[1] from the map's middle), bent by `b` - before the frame's end and the sea's
// own horizon, past which the bend hides it. Its bed's horizon lies under its own: the sea between the two has nothing
// drawn under it, as the sky (night_ps's twin: the night is over that sea too)
bool meetsSea(const Bend& b, const float eye[3], float level, const float half[2], const float dir[3]);
// 3.0.27-beta.58 (F119: the sea past the edges goes over to the waters it meets - 220 over our lake's level at
// yuno_fild07, 175 at ra_fild09; of 161 maps' only 14 end within 2 of it): the end of its frame, how far out it lies
// from the map's middle and its level along it - round from its -z end's east corner, a side a unit
struct SeaRim {
    float half[2] = {0.0f, 0.0f};
    std::vector<std::pair<float, float>> levels;  // where along it (0-4), the level there; ascending
};
SeaRim seaRimOf(const std::vector<float>& frame);  // of outskirts::seaFrame - x, y, z a corner
// the sea's level where the eye's way along the ground leaves that frame; `ours` where none is known
float seaAhead(const SeaRim& rim, const float eye[3], const float dir[3], float ours);
// and at a picture's left side, its middle and its right one: by the ways to the horizon there, the camera's axes in
// the file's places (rows: right, down, ahead, the eye), the sides' places across the view at a unit's depth
void seaAcross(const SeaRim& rim, const float toWorld[12], float left, float right, float ours, float out[3]);
// 3.0.24-beta.99 (a dashed slit along payon's river seam: the game's water waves at its edge, a neighbour's lies flat):
// whether a vertex (the map's middle at 0, x and z) lies on the map's outline at a whole corner (gx, gy) - within
// 0.05 of a cell
bool outlineCorner(const float pos[3], float zoom, int width, int height, int& gx, int& gy);
// 3.0.24-beta.100: a whole corner of the map's grid, on its outline or inside (the water over our healed lids)
bool gridCorner(const float pos[3], float zoom, int width, int height, int& gx, int& gy);
void bendPlace(const Bend& b, float f[3]);
// a box (the file's places) grown down by the most its land drops - the farthest of its corners' drop
void bendBox(const Bend& b, float lo[3], float hi[3]);
// 3.0.24-beta.78 (R-8CFYCW: the black band past gef_fild07's portal): whether the place (x, z) - the file's places,
// the map's middle at 0 - lies in a cell of `filler` (width x height, 1 a cell of the makers' filler round the ground)
// (3.0.27-beta.44: outskirts::kNoGround, a cell with no ground at all, is none - here and in coloursOf)
bool fillerAt(const std::vector<uint8_t>& filler, int width, int height, float zoom, float x, float z);
// 3.0.27-beta.23 (cmd_fild08 on TestHD 17.12: a soft black line along its east band): whose colour a vertex of a cell
// of the game's ground at (x, z) gives - the game colours a vertex in the colour of the cell it is the first corner of
// (its least x and z, as Shading::note counts them): a cell of the land beside the filler has the filler's black at its
// far corners, and the ring's land by the edge took it from there. The filler's (Shading::noteFiller) at the first
// corner of a cell of `filler`, else the land's (Shading::note); 3.0.27-beta.45: from a cell of the filler (`ofFiller`)
// the filler's where no cell of the land owns the corner, none where one does (its own to teach); off the map none
// 3.0.27-beta.47 (cmd_fild08's north edge, TestHD 22.12: a near-black pit of the land past the ground's last row): past
// the last row and column, and by a cell with no ground the land lies in (outskirts::kNoGround), the game has black -
// the filler's too, not the land's to go on with; by a hole the ground closes round (kHole) it stays the land's own
enum class Colours : uint8_t { None, Land, Filler };
Colours coloursOf(const std::vector<uint8_t>& filler, int width, int height, float zoom, bool ofFiller, float x,
                  float z);
// 3.0.24-beta.86 (R-B5URTU's left: payon's own border a mossy ridge over its river - the game's filler drawn at -30,
// the ring's lid over it): whether a face of the game's ground (its box lo .. hi, x and z, the file's places) lies over
// `band` (width x height, 1 a cell the near ring draws in its place: our filler and blackened edge, healed) - a top
// whose middle is in a band cell, an upright one (under a unit across) with a band cell on either side of it
bool bandFace(const std::vector<uint8_t>& band, int width, int height, float zoom, const float lo[2], const float hi[2]);
// 3.0.25-beta.31 (hugel's rim: the water's mirror took the game's faces over the band the picture leaves out): a draw's
// corners (`count` from the record's byte `from`, `stride` bytes each) in the faces left out (`faces`: their first
// corners' bytes in the record, ascending; four corners each) - out[i] 1 for each such corner, 0 the others; how many
size_t cornersLeftOut(const std::vector<uint32_t>& faces, size_t from, uint32_t count, size_t stride,
                      std::vector<uint8_t>& out);
// 3.0.4-beta.32 (R-Q3W727: a minute still in prontera, 3571 of 3600 pictures made anew for the models' colours): the
// colours learnt from the game's models (own_models::Learning::changes, made then and now) reach the far models at
// most every kModelsColoursEvery pictures - the game lights its swaying cherry trees, turning signs and clock hands
// anew every picture, and the far models stand still
constexpr int kModelsColoursEvery = 60;
inline bool modelsColoursDue(size_t made, size_t now, int picturesSince) {
    return made != now && picturesSince >= kModelsColoursEvery;
}

// 3.0.19-beta.20 (R-K2JPUU «чтото фпс тупит»: from the eyes 104 of Morocc's 400 chunks in view, 218 012 vertices of
// the smooth ground made on the processor a frame - 9 ms, up to 25): the smooth ground drawn to where a cell is
// kFinePixels wide on the screen (zoom * f1 / kFinePixels), the plain one past it - in the game's own view from
// kFineNearest on, as before; in the 3D view (`wide`: a level look foreshortens the ground further) from
// kFineNearestWide
constexpr float kFinePixels = 40.0f, kFineNearest = 600.0f, kFineFarthest = 1500.0f, kFineNearestWide = 150.0f;
inline float fineDepthOf(float zoom, float f1, bool wide) {
    const float depth = zoom * f1 / kFinePixels;
    return depth < (wide ? kFineNearestWide : kFineNearest) ? (wide ? kFineNearestWide : kFineNearest)
           : depth > kFineFarthest                         ? kFineFarthest
                                                           : depth;
}

// How far off the own ground, its far models and water go: past the game's far plane (1500) to kMostDepth;
// 3.0.19-beta.21 (R-4JGBJS «всеравно тормозит»: from behind 339 of moc_fild10's 500 chunks in view, up to 16 ms a
// frame) in the 3D view only to kMostDepthWide, where its haze has the world whole (view3d::kHazeWholePast past the
// sky's reach 1450)
// 3.0.19-beta.24: the 3D view's sight (camera::sightNow, [view3d] distance) + kPastSight
constexpr float kMostDepth = 4000.0f, kPastSight = 50.0f;
inline float mostDepthOf(bool wide, float sight) { return wide ? sight + kPastSight : kMostDepth; }
// 3.0.24-beta.156 (R-GHNBP2, malangdo: «какая то проблема с дальностью прорисовки»): in the 3D view a map with no near
// ring drawn (off the world sheet, the ring on) as far as a ring of maps its size would reach - two of its sides (a
// side past its edge, from its farthest place), no further than its outskirts (outskirts::kRing cells past its edge)
// nor kMostDepth; 0 for no size
float loneReach(int width, int height, float zoom);
// 3.0.27-beta.99 (izlude in super-light, the neighbours off: a wedge of the sea's bed in its sea): how far past its
// middle a near ring of no neighbours reaches - with half its longer side the world's end lay by the sight, the bend's
// horizon 6 units past where it begins, and the sea's tiles (outskirts::kSeaTile) sank under their bed by it
float aloneReach(int width, int height, float zoom);

// 3.0.29-beta.27: how much of what lies past a map's edges is read in the game's own process (Direct3D 11) - `free` its
// address space then: the neighbours with it (eight maps' files, their pictures and meshes at once), the land and the
// sea alone, nothing. A client not made large-aware has some 270 MB (core/exe_laa: 2.7 GB with the launcher's mark)
enum class RingRoom { Ring, Land, None };
constexpr uint64_t kRingRoom = uint64_t(1200) << 20, kLandRoom = uint64_t(700) << 20;
inline RingRoom ringRoom(uint64_t free) {
    return free >= kRingRoom ? RingRoom::Ring : free >= kLandRoom ? RingRoom::Land : RingRoom::None;
}

// A vertex of the own ground at its place in the map's file (the axes make it the world's) as the game would put it on
// the screen - its colours and texture coordinates left; false behind the near plane
bool place(const View& v, const camera::Projection& p, const map::Axes& axes, const float file[3], Tl2& out);
// 3.0.4-beta.14: the same for a point already in the view
bool placeView(const camera::Projection& p, const float view[3], Tl2& out);

// 3.0.4-beta.14 (the own models): the part of a triangle past the view depth `from` (its corners' depths zd) - what the
// game cuts off at its far plane - as up to four corners, each the shares of the triangle's three it is made of (in
// order round it); 0: none of it
int pastDepth(const float zd[3], float from, float out[4][3]);
// 3.0.4-beta.23: the part this side of `to` alike - the own ground's triangles cut where its depth is squeezed
// (ownFrom), each piece one depth (the GPU carries a depth straight across a triangle, and the game's depth at one
// corner with the squeezed one at another made it nearer than either: walls in front of roofs, R-W7A5XC)
int nearDepth(const float zd[3], float to, float out[4][3]);
// 3.0.20-beta.42 (the audit of the horizon): a triangle (its corners' view depths zd) cut at the depths `cuts`
// (ascending, `count` of them, kMostDepthCuts at most) into the pieces between them - band 0 nearer than the first,
// band `count` past the last; a piece's corners the shares of the triangle's three, in order round it. For what must
// run straight across a piece: the fog's line, flat nearer than where it begins and past where it ends, and the depth
// squeezed past the far plane (beta.31's sea - eight triangles from the eye to the horizon - took the fog between its
// corners' clamped ends: half hazed where the land beside it was all haze). The number of pieces made
constexpr int kMostDepthCuts = 4, kMostDepthPieces = kMostDepthCuts + 1, kMostPieceCorners = 8;
struct DepthPiece {
    int band = 0, corners = 0;
    float share[kMostPieceCorners][3];
};
int cutByDepths(const float zd[3], const float* cuts, int count, DepthPiece out[kMostDepthPieces]);
// 3.0.24-beta.62 (the near ring): the cuts of a far model's or water's triangle drawn from view depth `start` on - at
// `start`, and where the depth is squeezed (`squeeze`, ownFrom) when that lies past it - for cutByDepths; its pieces of
// band 1 on are the ones drawn, none of them across either. The number of cuts (1 or 2)
int pastCuts(float start, float squeeze, float out[2]);

// Whether a box of the world (lo, hi) may show: not when all of it lies behind the near plane, past `most` or off one
// side of the screen (width x height game pixels); nearest: its corners' least view depth (0 round the eye);
// farthest (3.0.4-beta.14), when given: their greatest
bool boxInView(const View& v, const camera::Projection& p, int width, int height, const float lo[3], const float hi[3],
               float most, float& nearest, float* farthest = nullptr);

// 3.0.27-beta.58: the planes through the eye and the screen's edges, a pixel past them, for points in the view: a
// triangle with its three corners past one of them shows nowhere (they hold behind the eye too)
struct Screen {
    float left = 0.0f, right = 0.0f, top = 0.0f, bottom = 0.0f;
};
Screen screenOf(const camera::Projection& p, int width, int height);
bool offScreen(const Screen& s, const float c[3][3]);
// 3.0.27-beta.58 (the review: the sea past the edges of 2514 triangles a map in the mean, 8135 at most - 1061 and 2292
// before -, each bent, cut and put up every picture on the drawing thread): its frame's triangles (outskirts::seaFrame)
// put in the order of the squares of `side` they lie in, from its own corner on, each square's box - those in view are
// drawn on the own ground's threads, with the neighbours' water
struct SeaBlock {
    float lo[3] = {0.0f, 0.0f, 0.0f}, hi[3] = {0.0f, 0.0f, 0.0f};
    uint32_t first = 0, count = 0;  // its triangles
};
std::vector<SeaBlock> seaBlocksOf(std::vector<float>& frame, float side);

// 3.0.4-beta.26 (the user chose «Свет своего мира»): the smooth hills' light (shaders.cpp hillLight) worked out by the
// own ground itself, all over it - the game's hills grid ends with the game's cells. Each corner of the cells its
// normal (up along -y, one long), the cells' slopes round it averaged ((width + 1) x (height + 1), 3 floats each); a
// place between them (file places); the light of a slope against a flat ground's, as the shader works it out: the
// way to the sun, the light all round (ambient), the strength (0 none, 1 the whole) - 0.6 to 1.4 before the strength.
// `gone` (3.0.27-beta.62): the cells the land past the edges lies over - their slopes not in it, no cell but them
// flat
std::vector<float> cornerNormals(const gnd::Ground& g, const std::vector<uint8_t>* gone = nullptr);
float reliefLight(const float n[3], const float toSun[3], float ambient, float strength);
// 3.0.27-beta.47 (54127 corners of the 74 rings' seams, by this light alone 6.2 % over a tenth apart): the same for the
// neighbours' ground and the land past the edges, each of their vertices by its own normal (some 990 000 a map) - all
// that is the light's own worked out once
class Relief {
public:
    Relief(const float toSun[3], float ambient, float strength);
    float at(const float n[3]) const;

private:
    float way_[3] = {0.0f, 0.0f, 0.0f};  // to the sun, one long; none: no light of it
    float base_ = 1.0f, by_ = 0.0f, strength_ = 0.0f;
};
uint32_t lighted(uint32_t argb, float light);  // each channel times it, 255 at most; its alpha as it is
// 3.0.4-beta.30: that light a corner (made once a light: a map's corners), a place's between its cell's four - the
// normal and the light at each point cost 73 ns, the light between the corners a few; no corners' lights: 1
std::vector<float> cornerLights(const std::vector<float>& normals, const float toSun[3], float ambient, float strength);
float lightAt(const std::vector<float>& lights, int width, int height, float zoom, float x, float z);

// 3.0.4-beta.20: what of a map's own world the game's memory has room for - uaRO.exe is 32-bit and not large address
// aware: 2 GB for the game, the driver and the card's driver together (lighthalzen's own world takes 214 MB as it is
// read, ecl_fild01's far models 115 MB). free: what was left with all of it made; models: the far models' bytes; fine:
// the smooth ground's (the plain one, n = 1, stays). At least kKeepFree left: the models let go first, then the smooth
// ground, then all of it (the game's own ground)
enum class Room : uint8_t { Whole, NoModels, Coarse, None };
constexpr uint64_t kKeepFree = uint64_t(384) << 20;
Room roomFor(uint64_t free, uint64_t models, uint64_t fine);

// 3.0.18-beta.189: two ARGB colours' largest difference in one of red, green and blue (0-255)
int channelsApart(uint32_t a, uint32_t b);

// The game's own colours of its ground, learnt from its draws: each cell corner's vertex colour (the colour the game
// lights its ground with) and the fog of this frame (the specular's alpha by the view depth)

// 3.0.20-beta.38 (the owner's «6,7,8,9», 9 - the frame's work on more threads): a part of a frame's fog vertices of the
// game's ground (its notes worked out on the frame's threads) - added to the shading's in their order (Shading::fogOf)
struct FogSums {
    double n = 0, sz = 0, sa = 0, szz = 0, sza = 0;
    bool fogged = false, any = false;
    uint32_t lastRgb = 0;
    void add(float zd, uint32_t specular);
};

class Shading {
public:
    void reset(int width, int height, float zoom);  // a map's cells, its corners all unseen
    // 3.0.27-beta.47: the corners' colours worked out from the map's file (groundcolours::cornersOf: `game`, `land`,
    // both (width + 1) x (height + 1); another size: none) - a corner the game has not drawn yet takes them by the
    // factors of the moment (before: the mean of those seen - the ground's far half in one colour, patches of the day's
    // in the night), so does one it draws alike (kAlike a channel): the factors move, all of them move together, the
    // ones out of the game's sight too. One it draws another way is the game's own, as ever
    void setFile(std::vector<uint32_t> game, std::vector<uint32_t> land);
    void setFactors(const float factors[3]);  // camera::groundFactors
    // a vertex of the game's ground at (x, z) in the file's places: its corner's colour. 3.0.4-beta.15: `own` - the
    // cell's first corner (its least x and z): its colour the corner's; any other only fills a corner not seen yet
    // (the game colours a corner in each cell round it, and taken in turn it changed four times a picture).
    // 3.0.27-beta.47: the file's known - its own cell's alone. 3.0.27-beta.62 (F151): one the file has two colours
    // for - the game's with the filler's slope in it - kept apart as the filler's are (noteFiller)
    void note(float x, float z, uint32_t diffuse, bool own);
    // 3.0.27-beta.45 (prt_maze01, TestHD 22.12: a labyrinth's rooms fade into the black round them in the game, on our
    // own ground they stood lit up to a hard edge): the game's own colour at a corner the filler's cell owns (or one
    // past the last row that no cell does), kept apart - our cells take it while no land is drawn past the edges
    // (setLandShown false, as a map begins), the file's `land` while it is. landColour, the mean and seen() never
    void noteFiller(float x, float z, uint32_t diffuse, bool own);
    void setLandShown(bool shown);
    // 3.0.24-beta.77: the corner at (x, z) noted already, or none there - another cell's note of it changes nothing
    bool taken(float x, float z) const;
    uint32_t seen() const { return seen_; }  // the corners noted so far
    // between the four corners round (x, z); one not seen yet: the file's; none told: the mean of those seen (white)
    uint32_t diffuseAt(float x, float z) const;
    void beginFrame();
    void fog(float zd, uint32_t specular);  // a vertex of the game's ground this frame: its depth and its specular
    void fogOf(const FogSums& part);         // 3.0.20-beta.38: a part's of them
    void fit();                             // the frame's fog line, once its vertices are in
    uint32_t specularAt(float zd) const;    // alpha by the line (none seen: 255), the game's colour
    bool fogged() const { return fogged_; }
    // 3.0.20-beta.10: the line itself and the colour - for a shader that puts it on its vertices (model_vs)
    float fogA() const { return fogA_; }
    float fogB() const { return fogB_; }
    uint32_t specularRgb() const { return specularRgb_; }
    uint32_t meanColour() const { return mean(); }  // 3.0.17-beta.19: the corners seen, for the log (none: white)
    // 3.0.22-beta.22: the colour of a pit's wall (core/pit_walls) by its floor's corner (row by row of width + 1)
    uint32_t landColour(uint32_t corner) const;
    // 3.0.27-beta.47: the proof on the players' maps, for the log - the land's corners the game has drawn, each told
    // once, how many of them alike with the file's, and the first apart: "x,y: the game's ..., the file's ..."
    unsigned fileSeen() const { return fileSeen_; }
    unsigned fileAlike() const { return fileAlike_; }
    const std::string& fileApart() const { return fileApart_; }
    static constexpr int kAlike = 2;
    // 3.0.4-beta.12: the corners given another colour since the last call (index j * (width + 1) + i, in the order
    // seen) - the renderer makes the colours round them again; mean: the mean the unseen ones take (no file told) moved
    // by more than a little (all to make again)
    // 3.0.27-beta.45: dark - the filler's corners our own cells take another colour at (noteFiller, setLandShown); the
    // land past the edges reads none of them
    void takeChanged(std::vector<uint32_t>& corners, bool& mean, std::vector<uint32_t>& dark);

private:
    size_t cornerOf(float x, float z) const;  // the corner nearest (x, z); past corners_ where there is none
    uint32_t cornerOr(int i, int j, uint32_t none) const;
    uint32_t mean() const;
    std::vector<uint32_t> changed_;
    bool tooMany_ = false;
    uint32_t toldMean_ = 0xFFFFFFFFu;
    int width_ = 0, height_ = 0;
    float zoom_ = 1.0f;
    std::vector<uint32_t> corners_;  // (width + 1) x (height + 1), ARGB: as the game drew them last; 0 not seen
    std::vector<uint32_t> drawn_;    // 3.0.27-beta.47: what our own cells take there (settled); 0 not known: the mean
    std::vector<uint32_t> game_, land_;  // 3.0.27-beta.47 (setFile): both empty or as corners_
    std::vector<uint8_t> state_;         // a corner's kFiled .. kTold
    static constexpr uint8_t kFiled = 1, kFillerFiled = 2, kTold = 4;  // drawn as the file's, told in the check
    uint32_t settled(size_t at) const;
    float factors_[3] = {1.0f, 1.0f, 1.0f};
    unsigned fileSeen_ = 0, fileAlike_ = 0;
    std::string fileApart_;
    bool alike(const std::vector<uint32_t>& file, size_t at, uint32_t colour) const;
    bool told(const std::vector<uint32_t>& file, size_t at, uint32_t colour);  // alike - counted for the log's check
    std::vector<uint32_t> filler_;  // 3.0.27-beta.45 (noteFiller): as corners_, 0 not seen; empty when none was noted
    std::vector<uint32_t> fillerChanged_;
    bool landShown_ = false;
    uint32_t cornerAt(size_t at, uint32_t mean) const;
    uint64_t sum_[4] = {0, 0, 0, 0};  // of the corners seen, by channel
    uint32_t seen_ = 0;
    double n_ = 0, sz_ = 0, sa_ = 0, szz_ = 0, sza_ = 0;  // the frame's fog: least squares of alpha on depth
    bool fogged_ = false;
    float fogA_ = 255.0f, fogB_ = 0.0f;
    uint32_t specularRgb_ = 0;
};

// 3.0.7-beta.3 (R-YXZM7Y «посмотри насчет освещения стен»): the game's own walls against the light the own ground gives
// them (terrain::wallLight) - an upright draw of the game's ground, its box in the file's places, found among the map's
// walls (its right side: x a cell's edge; its far side: z), its colour and ours a channel 2 apart at most; each wall
// once. For the log: the mechanism proved on the players' maps
// 3.0.20-beta.80: a colour as uaRO.exe draws its ground's (FUN_004E5E20) - each channel times its factor, cut (its
// __ftol), 255 at most; its alpha as it is (camera::groundFactors)
uint32_t byFactors(uint32_t argb, const float factors[3]);
class WallCheck {
public:
    void reset(int width, int height, float zoom);
    // its box (x, z), its colour; light: 2 a cell, row by row - its right side's, its far side's (0 none)
    // 3.0.18-beta.5: corners (count of them) - the draw's colours, told for the first wall apart
    // 3.0.20-beta.80: factors - the game's of the moment (byFactors), ours in them; none: as they are
    void note(const float lo[2], const float hi[2], uint32_t diffuse, const std::vector<uint32_t>& light,
              const uint32_t* corners = nullptr, int count = 0, const float* factors = nullptr);
    unsigned seen() const { return seen_; }
    unsigned alike() const { return alike_; }
    const std::string& firstApart() const { return firstApart_; }  // "x,y right side: the game's …, ours …"

private:
    int width_ = 0, height_ = 0;
    float zoom_ = 1.0f;
    std::vector<uint8_t> checked_;
    unsigned seen_ = 0, alike_ = 0;
    std::string firstApart_;
};

}  // namespace uagfx::own_ground
