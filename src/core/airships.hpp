#pragma once
// 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они двигались в
// небе», after the mock-ups at uaro.kiev.ua/docs/sky-flyers/): the 3D view's airships - the game's own model, moored
// at Izlude, Juno, Einbroch and Lighthalzen, crossing the sky of every map outdoors. kShips of them fly passes one
// after another: each a straight line kPassLength long at kSpeed, its middle kNearest-kFarthest off the place the pass
// began over (the renderer keeps it: the eye then), kLowest-kHighest over the ground there; each pass its own way, off
// and height by the seed (the map's name) and its number
#include <cstdint>
#include <vector>

namespace uagfx::airships {

// 아인브로크\비공정.rsm as the .rsw names it (CP949) - Izlude's, Juno's, Einbroch's moored airship
constexpr char kModel[] = "\xBE\xC6\xC0\xCE\xBA\xEA\xB7\xCE\xC5\xA9\\\xBA\xF1\xB0\xF8\xC1\xA4.rsm";
constexpr int kShips = 3;
constexpr float kPassLength = 3200.0f;  // world units (a cell 10): from the haze to the haze
constexpr float kSpeed = 16.0f;         // a second - a pass some three and a third minutes
// the line's middle off the pass's place and how high over the ground there: at its nearest 900-1800 off (the model
// 356 long, 242 high: some 11-22 degrees of the sky - as the mock-up's over Izlude), never overhead
constexpr float kNearest = 800.0f, kFarthest = 1700.0f;
constexpr float kLowest = 320.0f, kHighest = 620.0f;
constexpr float kFadeShare = 0.12f;                     // of a pass at each end it comes out of the air and goes

struct Pass {
    float way[2] = {1, 0};  // x, z of the file's places, unit
    float off = 0;          // its middle off the place, to the way's left (+) or right (-)
    float height = 0;
};
// 3.0.24-beta.75: `variant` another pass for the same number (clearFlight's choice)
Pass passOf(uint32_t seed, int ship, int64_t number, int variant = 0);
inline double passSeconds() { return double(kPassLength) / double(kSpeed); }
// the pass a ship flies at `seconds` (any clock) and how far along it, 0-1; the ships 1 / kShips of a pass apart
int64_t passAt(double seconds, int ship, double& along);
// the turn (rsw rot[1], degrees) that puts the model's nose (-z at none) along the way
float yawFor(float wayX, float wayZ);

struct Ship {
    float pos[3] = {0, 0, 0};  // the file's places: x, z off the map's middle; y up along -y
    float yaw = 0;
    float fade = 0;  // 0 at the ends, 1 between kFadeShare and 1 - kFadeShare
};
// a ship `along` its pass begun over the place (placeX, placeZ) with the ground there at groundY
Ship placeOn(const Pass& p, float placeX, float placeZ, float groundY, double along);

// 3.0.24-beta.75 (the owner 29.11: «давай так чтобы дерижабли друг об друга не врезались»): a pass flown - begun over
// a place at a moment of the clock; two ships nearer than kGapAcross side by side and kGapHeight in height (the model
// 356 long, 242 high) meet, looked at every kGapStep seconds while both fly; a new pass takes the first of kVariants
// kept clear of every ship in the sky (none clear: the one that meets them least)
constexpr float kGapAcross = 600.0f, kGapHeight = 330.0f;
constexpr double kGapStep = 1.0;
constexpr int kVariants = 12;
struct Flight {
    Pass pass;
    float place[2] = {0, 0};  // x, z of the file's places
    float ground = 0;
    double begun = 0;  // the clock's seconds at its start
};
bool shipAt(const Flight& f, double seconds, Ship& out);  // false before its start and after its end
bool clear(const Flight& a, const Flight& b);
Flight clearFlight(uint32_t seed, int ship, int64_t number, float placeX, float placeZ, float ground, double begun,
                   const std::vector<Flight>& others);

}  // namespace uagfx::airships
