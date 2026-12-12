#pragma once
// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 1: «сани Санты над городом. В Лютье сани 20
// лет стоят на взлётной полосе ... Пусть наконец взлетят: в праздничные ночи сани с оленями пролетают по небу под звон
// бубенцов»): the 3D view's Santa sleigh - Lutie's own model, Lutie's reindeer (the game's only ones, an NPC's
// sprite) two by two ahead of it and Lutie's Santa in it, crossing the night sky of a map outdoors in the holiday's
// days. One pass every kEvery seconds of the clock (the renderer's and the sound's alike, GetTickCount64): a straight
// line kPassLength long at kSpeed, its middle kNearest-kFarthest ahead of the eye at the pass's start and across its
// sight, kLowest-kHighest over the ground there - from the left or the right by the pass's number alone, so that the
// sound (the game's process) moves its bells the same way
#include <cstdint>
#include <vector>

namespace uagfx::sleigh {

// 크리스마스마을\xmas_산타설매.rsm as xmas.rsw names it (CP949): Lutie's sleigh on its runway, its nose along -x
// unturned (36 long, 19 high with its sack, 13 wide - own_models::place)
constexpr char kModel[] = "\xC5\xA9\xB8\xAE\xBD\xBA\xB8\xB6\xBD\xBA\xB8\xB6\xC0\xBB"
                          "\\xmas_\xBB\xEA\xC5\xB8\xBC\xB3\xB8\xC5.rsm";
// the NPCs' sprites (.spr, .act): Lutie's reindeer (standing in a white coat, a pipe in its mouth) and Santa
constexpr char kReindeerSprite[] = "data\\sprite\\npc\\4_m_reindeer";
constexpr char kSantaSprite[] = "data\\sprite\\npc\\4_m_santa";
constexpr float kScale = 2.0f;         // the model and the sprites twice their size: seen in the sky
constexpr float kSpritePixel = 0.12f;  // world units a sprite's pixel (a reindeer 14 high, Santa 11) before kScale
constexpr float kNose = -17.9f;        // the model's front end (x, unturned and unscaled)

constexpr double kEvery = 150.0;        // seconds of the clock from a pass's start to the next one's
constexpr float kPassLength = 1600.0f;  // world units (a cell 5): out of the air, across the sight, into it
constexpr float kSpeed = 36.0f;         // a second - some 44 seconds a pass, 7 cells a second
constexpr float kNearest = 220.0f, kFarthest = 420.0f;  // its middle ahead of the eye
constexpr float kLowest = 90.0f, kHighest = 170.0f;     // over the ground under the eye
constexpr float kAcross = 35.0f;    // degrees its way may lean from square to the sight
constexpr float kFadeShare = 0.12f; // of a pass at each end it comes out of the air and goes
constexpr float kBob = 1.5f;        // world units it rises and falls in flight
constexpr int kNightFrom = 60;      // nightNow (0-100) from which it flies

inline double passSeconds() { return double(kPassLength) / double(kSpeed); }
// 3.0.25-beta.48 (the owner 12.12 «2 делай» - a key to call the sleigh for the video): Ctrl+Shift+S - the clock's new
// shift (seconds; both processes add it to GetTickCount64's) that begins the pass after the one now at once, this
// share into it (the sleigh still off the view's side, its bells soft); the passes after it every kEvery as ever
constexpr double kCalledAlong = 0.2;
double summon(double now, double shift);
// the pass in the sky at `seconds` and how far along it (0-1); -1: none in the sky now
int64_t passAt(double seconds, double& along);
// a pass's way to the eye's right (x east, z north) or its left: by its number alone
bool leftToRight(int64_t number);

struct Pass {
    float way[2] = {1, 0};     // x, z of the file's places, unit
    float middle[2] = {0, 0};  // its middle from the eye at the pass's start
    float height = 0;          // over the ground there
};
// pass `number` seen from an eye looking along (forwardX, forwardZ) (the file's places, not 0)
Pass passOf(int64_t number, float forwardX, float forwardZ);

struct Sleigh {
    float pos[3] = {0, 0, 0};  // the file's places: x, z off the map's middle; y up along -y
    float yaw = 0;             // rsw rot[1], degrees: the nose (-x unturned) along its way
    float fade = 0;            // 0 at the ends, 1 between kFadeShare and 1 - kFadeShare
};
// the sleigh `along` its pass begun over the place (placeX, placeZ) with the ground there at groundY; `seconds` the
// clock (its bob)
Sleigh placeOn(const Pass& p, float placeX, float placeZ, float groundY, double along, double seconds);

// Who rides: the reindeer two by two ahead of the nose, Santa in the seat between the front's board and the sack -
// each one's feet in the model's own places (unturned, unscaled; up along -y); `phase` its own gallop's (0-1)
enum class Who : uint8_t { Reindeer, Santa };
struct Rider {
    Who who = Who::Reindeer;
    float at[3] = {0, 0, 0};
    float phase = 0;
};
const std::vector<Rider>& riders();
constexpr float kGallop = 1.6f;   // bounds a second
constexpr float kGallopUp = 1.2f; // world units, unscaled

// Which of a sprite's eight actions (0 down, 1 down-left ... 7 down-right) shows one heading (headingX, headingZ) in
// the view's axes (x to the right, z away from the eye): its 3/4 views alone (1, 3, 5, 7), the face unless clearly away
int facing(float headingX, float headingZ);

// The bells: kBellsSeconds of mono 16-bit at `rate` - small bells shaken at a gallop, a loop with no click at its seam
constexpr double kBellsSeconds = 3.2;
std::vector<int16_t> bellsLoop(int rate);
// how loud along a pass (0 at its ends, 1 at its middle: the sleigh nearest); where from (degrees, - left, + right):
// from the side it comes from to the side it goes to
float bellsGain(double along);
constexpr float kBellsSide = 60.0f;
float bellsAzimuth(double along, bool leftToRight);

}  // namespace uagfx::sleigh
