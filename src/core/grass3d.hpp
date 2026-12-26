#pragma once
#include <cmath>
#include <cstdint>

namespace uagfx::grass3d {

// 3.0.19-beta.33 (the owner: «кстати, я так траву в 3д и не увидел»; the 3D view's concept: «объёмная трава с
// цветами»): the 3D view's grass - blades in the world, not grass_ps's lengths in the picture's pixels made for the
// game's own distance. The renderers' grass3d_vs makes a triangle a blade, its root on what the picture shows under
// it, on a grid the world's own round the eye (the blades stay put as it moves): side x side of them, step apart,
// thinned past 60 % of its reach. Fewer and further apart for a weak card or keep_fps (EffectSettings::grassThin).
// 3.0.24-beta.111 (the owner: «огромные стебли, не выглядит как трава, толстые очень» - way Б, «пучки-картинки»): a
// clump of cards each 0.9 units (the same reach - 120 a side; 1.1 and 80 for a weak card), 43 200 root slots for the
// blades' 145 200
// 3.0.24-beta.112 (the owner: «оставляй такую, можно гуще»): each 0.8 units (136 a side: the same reach), 55 488
constexpr int kSide = 136, kSideThin = 80;
constexpr float kStep = 0.8f, kStepThin = 1.1f;
// 3.0.24-beta.111 (the owner: «огромные стебли, не выглядит как трава, толстые очень», way Б of
// uaro.kiev.ua/docs/grass-3d/): a clump of crossed cards - kCardsNear in the first ring, kCardsFar further off -,
// each a picture of many thin blades (core grass_card), six vertices a card (two triangles). Until now
// (3.0.20-beta.47, the meadow) a tuft of four bent blades 0.22-0.33 wide, widened past 27.5 units to keep their width
// on the screen: some 5.5 million vertices a frame; now some 600 000
constexpr uint32_t kCardsNear = 3, kCardsFar = 2, kCardVertices = 6;
// 3.0.20-beta.25 (R-6YX3UF «трава в 3д режимі трошки далі не видна і якась вона не дуже»: none past some 55 units, its
// edge thinned at random): rings of roots round the eye - the first as the grid was, each further one twice as far
// out, its roots twice as far apart (side x side of them again, those of the rings within left out).
// 3.0.20-beta.27 (R-TBD86F «когда идешь трава двигается не естественно»; the owner: «и трава не такая как вид
// сверху»): beta.25's rings had roots of their own, their blades twice and four times as wide and taller - walking, a
// ring's edge went along with the eye and the grass at a place changed its blades as it crossed. The roots now the top
// view's (grass_ps: a half unit's cell of the world each, in the same spot); a ring takes the cells of its own step's
// corners alone - the nearer rings' roots in the same spots, a level each (levelOf) -, the finer ones growing in round
// them as the eye nears (presenceOf); a blade's width and height going with the distance, not the ring (grass3d_vs)
constexpr int kRings = 3, kRingsThin = 2;
struct Grid {
    int side = kSide;
    float step = kStep;
    int rings = kRings;
    uint32_t roots() const { return uint32_t(side) * uint32_t(side); }  // a ring's
    uint32_t clumps() const { return roots() * uint32_t(rings); }        // the roots of them all
    uint32_t tuftVertices(int ring) const { return (ring == 0 ? kCardsNear : kCardsFar) * kCardVertices; }
    uint32_t vertices() const { return roots() * (tuftVertices(0) + tuftVertices(1) * uint32_t(rings - 1)); }
    float stepOf(int ring) const { return step * float(1 << ring); }
    float fullTo() const { return float(side / 4) * step; }  // every root up to it
    float reachOf(int ring) const { return float(side / 2) * stepOf(ring); }  // from the eye
    float reach() const { return reachOf(rings - 1); }
};
inline Grid gridFor(bool thin) { return thin ? Grid{kSideThin, kStepThin, kRingsThin} : Grid{kSide, kStep, kRings}; }
// which corner a vertex is - the furthest ring's clumps first (the painter's order: the near cards over the far), a
// clump's cards in turn, a card's two triangles: bottom left, bottom right, top right; bottom left, top right, top
// left. joint: 0 the bottom, 1 the top; side: -1 left, 1 right
struct Corner {
    int ring = 0;
    uint32_t tuft = 0, member = 0, joint = 0;
    int side = 0;
};
inline Corner cornerOf(const Grid& g, uint32_t vertex) {
    Corner c;
    // (not "far": windef.h makes it nothing)
    const uint32_t ringVertices = g.roots() * g.tuftVertices(1), outer = ringVertices * uint32_t(g.rings - 1);
    uint32_t local = vertex - outer;
    if (vertex < outer) {
        const uint32_t turn = vertex / ringVertices;
        c.ring = g.rings - 1 - int(turn);
        local = vertex - turn * ringVertices;
    }
    const uint32_t perTuft = g.tuftVertices(c.ring);
    c.tuft = local / perTuft;
    const uint32_t v = local % perTuft, k = v % kCardVertices;
    c.member = v / kCardVertices;
    const uint32_t joints[6] = {0, 0, 1, 0, 1, 1};
    const int sides[6] = {-1, 1, 1, -1, 1, -1};
    c.joint = joints[k];
    c.side = sides[k];
    return c;
}
// the root (its column and row on a ring's grid) of the tuft drawn n-th: row by row from the furthest, the rows
// across the way the eye looks (forwardX, forwardZ: the view's forward along the ground)
// 3.0.20-beta.69 (the check list's 3, «чуть-чуть заметное мелькание» as the view turns): inside a row from the
// furthest too - they went by their number whichever way the eye looked: near to far for half of the ways, and the
// blades' overlaps (laid by their alpha) flipped as the view crossed a diagonal
inline void tuftAt(int side, uint32_t n, float forwardX, float forwardZ, int& column, int& row) {
    const int a = int(n % uint32_t(side)), b = int(n / uint32_t(side));
    if (std::fabs(forwardZ) >= std::fabs(forwardX)) {
        column = forwardX >= 0.0f ? side - 1 - a : a;
        row = forwardZ >= 0.0f ? side - 1 - b : b;
    } else {
        row = forwardZ >= 0.0f ? side - 1 - a : a;
        column = forwardX >= 0.0f ? side - 1 - b : b;
    }
}
// 3.0.24-beta.114 (the owner on .113: «когда хожу мигает там где трава»): this order again. 3.0.24-beta.112 drew the
// clumps in rings round the window's middle (clumpAt) - steady as the view turned, but the middle jumps a cell every
// 0.8 units of a walk, and some 3 600 overlapping neighbours swapped their order at each jump (0.9 %); the rows keep
// every neighbour's order as the window moves
// three bytes in one float's 24 bits (the roots' picture: a root's colour; its hue, flower and the steps' push)
inline float packBytes(int a, int b, int c) { return float(a + b * 256 + c * 65536); }
inline void unpackBytes(float packed, int out[3]) {
    // a whole number as it is: half added to one past 2^23 rounds it off (floats there a unit apart)
    const int v = int(packed);
    out[0] = v & 255;
    out[1] = (v >> 8) & 255;
    out[2] = (v >> 16) & 255;
}
// the field's own shape by its noise (0-1): a tuft's height from kTallLow in its bald spots to kTallHigh in its
// clumps (a character stands some 16 tall), three roots of four left in the bald spots
constexpr float kTallLow = 1.6f, kTallHigh = 4.6f, kThin = 0.75f;
inline float tallOf(float clump) { return kTallLow + (kTallHigh - kTallLow) * clump * std::sqrt(clump); }
inline float chanceOf(float clump) { return kThin + (1.0f - kThin) * clump; }
// a root's height's share by the share of green ground round it (its own place and four places 1.6 off): none under
// a quarter, whole from 0.85 - beta.33-46's blades stood whole up to the last green pixel, a wall along the sand
constexpr float kEdgeFrom = 0.25f, kEdgeBand = 0.6f, kEdgeOff = 1.6f;
inline float edgeOf(float share) {
    const float a = (share - kEdgeFrom) / kEdgeBand;
    return a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
}
// the ring a root `dist` from the eye is of; -1 past them all
inline int ringOf(const Grid& g, float dist) {
    for (int k = 0; k < g.rings; ++k)
        if (dist < g.reachOf(k)) return k;
    return -1;
}
// a root's level: the times its cell (cx, cz) halves evenly both ways - the trailing zero bits -, at most `most`
inline int levelOf(int cx, int cz, int most) {
    int level = 0;
    while (level < most && ((cx >> level) & 1) == 0 && ((cz >> level) & 1) == 0) ++level;
    return level;
}
// the level wanted `dist` from the eye: 0 up to `full`, one more each time it doubles
inline float needOf(float dist, float full) { return dist <= full ? 0.0f : std::log2(dist / full); }
// how much of a root of `level` stands where `need` is wanted: whole up to its level, none a level past it; the last
// level's going over half a level
inline float presenceOf(int level, float need, int rings) {
    const float a = level + 1 >= rings ? (float(rings) - need) * 2.0f : float(level) + 1.0f - need;
    return a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
}
// 3.0.20-beta.62 (the owner: «трава вдали дорисовывается, что-то надо придумать, чтобы не так заметно было»): a
// tuft's height's share by its distance - whole to the reach's half, none at its end: the field goes down into the
// ground's own picture, no tuft sprouts at its edge. The last level's roots stand to the reach (presenceOf's last
// half level left them one by one, each at its whole height - the meadow's shaders take 1 there now)
constexpr float kTaperFrom = 0.5f, kTaperTo = 0.97f;
inline float taperOf(const Grid& g, float dist) {
    const float a = (dist - g.reach() * kTaperFrom) / (g.reach() * (kTaperTo - kTaperFrom));
    const float t = a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
    return 1.0f - t * t * (3.0f - 2.0f * t);
}
// 3.0.24-beta.111: a card's width (times the nearest's) - kCardWideMore more a level wanted, so the sparser clumps far
// off still cover - and a tuft's height (a third more a level wanted)
constexpr float kCardWide = 1.3f, kCardWideRange = 0.6f, kCardWideMore = 0.6f, kCardTall = 0.8f;
// 3.0.24-beta.112: a clump's cards kCardTurn apart in every ring (three near, two further: the same first two), the
// third one gone before the first ring's edge (thirdOf) - a clump crossing it no longer changed its cards
constexpr float kCardTurn = 3.14159265f / 3.0f;
inline float thirdOf(const Grid& g, float dist) {
    const float a = (dist - g.fullTo() * 1.25f) / (g.fullTo() * 0.55f);
    const float t = a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
    return 1.0f - t * t * (3.0f - 2.0f * t);
}
// 3.0.27-beta.80 (F194): a flowers' clump - its first kFlowerCards cards bear heads (60 degrees apart: from wherever
// one looks, one of them does not stand edge-on), each at least kFlowerWide of its height wide - the heads are painted
// on the card, and a tall narrow one drew them out into buds
constexpr uint32_t kFlowerCards = 2;
constexpr float kFlowerWide = 0.6f;
inline float flowerWidthAt(float wide, float height) {
    return wide > height * kFlowerWide ? wide : height * kFlowerWide;
}
inline float cardWidthAt(float need, int rings) {
    return 1.0f + kCardWideMore * (need < float(rings - 1) ? need : float(rings - 1));
}
inline float heightAt(float need, int rings) {
    return 1.0f + 0.35f * (need < float(rings - 1) ? need : float(rings - 1));
}
// 3.0.20-beta.58 (the owner: «когда двигаешься трава становится маленькой, когда останавливаешься большой»): a tuft's
// height by the share of it the steps left at its spot (core/trample: 1 where no step fell and past the grid's
// edges, 0 trodden flat) - whole where none trod, kTrodLeast of it where trodden flat. Until now the shaders took the
// share left for how hard the spot was trodden: while any step held, the whole field stood at 0.4 of its height
// (meadow_roots_ps)
constexpr float kTrodLeast = 0.4f;
inline float troddenTo(float left) {
    const float share = left <= 0.0f ? 0.0f : left >= 1.0f ? 1.0f : left;
    return kTrodLeast + (1.0f - kTrodLeast) * share;
}
// 3.0.20-beta.25: green ground for a blade - prt_fild08's olive meadow (its green 0.99-1.03 of its red) in, its sand
// (0.94-0.96) out; the 3.0.19-beta.33 test (1.04 of the red) left the meadow in patches. 3.0.20-beta.26 (R-PKPE9D
// «впечатление что трава мигает»: beta.25's edge at 0.985 ran through the meadow - a root whose pixel crossed it as the
// camera moved came and went): how green, 0 to 1 - none below 0.96 of its red or 1.08 of its blue, all past 1.01 and
// 1.16 (grass3d_vs bladeGreen)
inline float greenness(float r, float g, float b) {
    const float byRed = (g / (r > 1e-4f ? r : 1e-4f) - 0.96f) / 0.05f;
    const float byBlue = (g / (b > 1e-4f ? b : 1e-4f) - 1.08f) / 0.08f;
    float a = byRed < byBlue ? byRed : byBlue;
    const float byLight = (g - 0.08f) / 0.04f;
    a = a < byLight ? a : byLight;
    return a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
}
// 3.0.20-beta.26: a root by an edge (of the green ground, of a ring's thinning) grows and shrinks with how far inside
// it lies, never comes and goes whole - its height's share by its chance p (0-1) and its own number u (0-1): all whole
// at p 1, none at 0, those just inside small (grass3d_vs bladeGrow)
constexpr float kGrowBand = 0.15f;
inline float growOf(float p, float u) {
    const float a = (p * (1.0f + kGrowBand) - u) / kGrowBand;
    return a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
}
// 3.0.24-beta.126 (the owner on .125: «когда трава на скале и когда вожу возле нее камеру то она мигает и бывает
// меняет свой размер»): a tuft's share by its level's presence (presenceOf) and its own number u (0-1) - it fades over
// kFadeStagger of the band, the tufts one after another by u. The camera behind stands 45 from the character and the
// first ring's finer roots thin out from 27 to 54 from the eye, round the character: by growOf each tuft went from
// whole to none over 9 % of its distance, some 4 units of a swing of the camera (meadow_vs)
constexpr float kFadeStagger = 0.5f;
inline float fadeOf(float presence, float u) {
    const float a = (presence - kFadeStagger * u) / (1.0f - kFadeStagger);
    return a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
}
// 3.0.24-beta.126: a tuft at the camera fades out over kCloseFade before it is left out (its root nearZ + 1 from the
// eye; `z` its root's distance along the look) - it went whole as the camera came to it (meadow_vs)
constexpr float kCloseFade = 2.5f;
inline float closeFadeOf(float z, float nearZ) {
    const float a = (z - nearZ - 1.0f) / kCloseFade;
    return a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
}
// 3.0.24-beta.128 (R-YVRSQ5 «висит в воздухе»: a pale veil of tufts over Payon's rock face): a root's share by its
// cell's slope (its heights' range across its side): whole to some 24 degrees, none past some 40 - a tuft's cards
// stand upright, and on a steep face one half went into the rock and the other hung over it (.106's band, 39-58
// degrees, left a 45-degree face all grown; meadow_roots_ps flatness)
constexpr float kSlopeFrom = 0.45f, kSlopeTo = 0.85f;
inline float flatnessOf(float slope) {
    const float a = (slope - kSlopeFrom) / (kSlopeTo - kSlopeFrom);
    const float t = a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
    return 1.0f - t * t * (3.0f - 2.0f * t);
}
// 3.0.24-beta.128 (the owner: «такое впечатление что мигает именно по поверхности»): a blade's part `inFront` before
// the surface behind it (the scene's depth there, along the look) - none kSurfaceSlack behind it, whole kSurfaceSoft
// before it, eased between: it was cut whole kSurfaceSlack behind, a stepped line where the cards go into the ground or
// a rock that ran over the pixels as the camera moved (meadow_ps, meadow_near_ps)
constexpr float kSurfaceSlack = 0.08f, kSurfaceSoft = 0.8f;
inline float surfaceFadeOf(float inFront) {
    const float a = (inFront + kSurfaceSlack) / (kSurfaceSoft + kSurfaceSlack);
    return a <= 0.0f ? 0.0f : a >= 1.0f ? 1.0f : a;
}
// 3.0.24-beta.126: a root on its ground whose colour is not green this frame keeps a tuft of no height (kAlive), eased
// to as any other height - a pale rock's pixel green one frame and not the next as the camera moved: the tuft whole
// and none (meadow_roots_ps; `base` its height but for its green share `green`)
constexpr float kAlive = 0.001f;
inline float tallNow(float base, float green) {
    const float t = base * green;
    return t > kAlive ? t : kAlive;
}
// 3.0.24-beta.108 (the owner 30.11: «на стебле травы мигает цвет» - payon's bush by the totems, under DLAA): where the
// root of texel (column, row) of a ring's band - found round the eye (eyeX, eyeZ), its roots `pitch` apart - was in
// the last frame's band, found round (lastX, lastZ): the same cell of the world's grid, a texel the eye's move away;
// false when it was off that band. meadow_roots_ps eases a root's colour (kEaseColour of this frame's) and its tuft's
// height (kEaseHeight) from it - the picture round a root changed from frame to frame under the jitter
// 3.0.24-beta.120 (the owner: «трава когда ходишь блымает»): the colour a twentieth (a fifth followed the pixels round
// the root as the eye moved); a root missed one frame keeps 0.85 of its height (0.7 dimmed it by a third)
// 3.0.24-beta.126 (the owner on .125: «трава на скале ... мигает»): its height a sixteenth (a third followed a pale
// rock's pixel's green share from frame to frame - the tuft swung by half its height)
constexpr float kEaseColour = 0.05f, kEaseHeight = 0.06f;
// 3.0.24-beta.109 (the owner: «зашел, посмотрел. мигает»): a root not there the last frame sprouts at kSprout of its
// height, one not found this frame keeps kWither of its last (gone under kGone) - found every other frame, it stands
constexpr float kSprout = 0.3f, kWither = 0.85f, kGone = 0.05f;
// its tuft's height this frame from the last frame's (`last`, 0: none) and this frame's own (`now`, 0: none), both of
// one surface - the shaders' meadow_roots_ps, the same sums
// 3.0.24-beta.122 (the owner: «поводи мышкой ... надо режче мышку водить»): under 0 - not seen (off the picture, behind
// the eye, covered by a tree or a house): held as it was; one not seen the last frame comes into the picture whole
inline float heightAfter(float last, float now) {
    if (now < 0.0f) return last;
    if (now > 0.0f && last > 0.0f) return last + (now - last) * kEaseHeight;
    if (now > 0.0f) return last < 0.0f ? now : now * kSprout;
    const float left = last * kWither;
    return left >= kGone ? left : 0.0f;
}
inline bool lastTexel(int side, float pitch, float eyeX, float eyeZ, float lastX, float lastZ, int column, int row,
                      int& lastColumn, int& lastRow) {
    lastColumn = column + int(std::floor(eyeX / pitch) - std::floor(lastX / pitch));
    lastRow = row + int(std::floor(eyeZ / pitch) - std::floor(lastZ / pitch));
    return lastColumn >= 0 && lastRow >= 0 && lastColumn < side && lastRow < side;
}
// 3.0.24-beta.126 (the owner on .125: «когда вожу возле нее камеру то она мигает»): where the root of half units' cell
// (cellX, cellZ), at (rootX, rootZ) in the world, was in the last frame's grid round the eye then (lastX, lastZ) -
// whichever ring's band it lay in: that ring and its texel there; false when it lay past the reach, its level below
// that ring's (not in its grid) or off its grid. A root crossing between two rings as the camera swung was this
// frame's whole (.112), and one not seen then - its ground behind a rock's edge, a tree - was lost until seen again
// (meadow_hold_ps)
inline bool heldTexel(const Grid& g, int cellX, int cellZ, float rootX, float rootZ, float lastX, float lastZ,
                      int& ring, int& column, int& row) {
    const float dx = rootX - lastX, dz = rootZ - lastZ;
    ring = ringOf(g, std::sqrt(dx * dx + dz * dz));
    if (ring < 0 || levelOf(cellX, cellZ, g.rings - 1) < ring) return false;
    const float pitch = g.stepOf(ring);
    column = cellX / (1 << ring) - (int(std::floor(lastX / pitch)) - g.side / 2);
    row = cellZ / (1 << ring) - (int(std::floor(lastZ / pitch)) - g.side / 2);
    return column >= 0 && row >= 0 && column < g.side && row < g.side;
}
}  // namespace uagfx::grass3d
