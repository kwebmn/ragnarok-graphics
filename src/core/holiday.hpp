#pragma once
#include <vector>

namespace uagfx::holiday {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21-23 and its question 7: the holiday
// by itself from 15.12 to 15.01, a choice of its own): [effects] holiday - auto (those days by the computer's
// calendar), always (to see it on any day), never. Its parts: the garlands on the roofs, the tree in Prontera's
// square, the fireworks
constexpr int kAuto = 0, kAlways = 1, kNever = 2;
bool on(int choice, int month, int day);

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 5; [effects] holiday_star): the first star
// of the Holy Supper in the 3D sky (view3d::firstStarPart) - on the computer's calendar from 24.12 noon to 25.12 noon,
// the sky's own night showing it from dusk; «always»: every night; «never»: none
bool firstStarOn(int choice, int month, int day, int hour);

// The fireworks (item 23): the new year's first ten minutes by the computer's clock - every player's at the same
// minute; «always»: each hour's first minute too. 0-1, eased in and out over a few seconds
float fireworksAt(int choice, int month, int day, int hour, int minute, double second);

// A burst of the show: launched at `launch` (the wall clock's seconds - the same moment for every player), its rocket
// rising kRise seconds, the burst kLife. Its place round the character in the 3D view (world units along the map: x,
// z; `up` above the ground) and on the game's own view (screenX, screenY: of the screen's width and height; that view
// looks down and shows no sky), its size (world units), its colour (kPalette of them)
constexpr float kRise = 0.8f, kLife = 2.0f;
constexpr int kMost = 4, kPalette = 6;
struct Burst {
    double launch = 0.0;
    float x = 0.0f, z = 0.0f, up = 0.0f, radius = 0.0f;
    float screenX = 0.5f, screenY = 0.3f;
    int palette = 0;
};
// the bursts alive at `unixSeconds` with `strength` of the show (fewer as it eases), kMost at most, the oldest first;
// 370-670 units off and 120-240 up (the 3D view's eye-level camera sees them over the roofs)
std::vector<Burst> burstsAt(double unixSeconds, float strength);

// What of a burst shines at `now`: while it rises its rocket alone (from the ground up to the burst's place, slowing),
// then kSparks out from that place - flying out to its radius, falling, fading and twinkling as they go out - and in
// its first quarter second its flash. Each its place from the burst's (world units, y down), its way and speed (for
// its streak), its size (kSparkSize; the flash bigger), how bright (0-1) and its colour (of kPalette: 0 gold, 1 red,
// 2 green, 3 blue, 4 violet, 5 white)
constexpr int kSparks = 28;
constexpr float kSparkSize = 1.2f;
struct Spark {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f;
    float size = kSparkSize, bright = 1.0f;
    int colour = 0;
};
std::vector<Spark> sparksAt(const Burst& burst, double now);

}  // namespace uagfx::holiday
