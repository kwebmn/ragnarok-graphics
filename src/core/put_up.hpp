#pragma once
#include <cstdint>

// 3.0.27-beta.69 (F169): how fast a new map's own world goes up onto the card - its ground's pictures and lightmaps,
// its ground's vertices, its models' and its water's pictures, some 200 MB for a field with its neighbours. Until now
// 2 MB of the pictures a frame, then 2.4 MB of the vertices: on the owner's PC (26.12) the world past the map's edges
// was all up 1.7-2.0 s after it had been read, drawn by the processor half of that time, its first frame 14-24 ms.
// Now by the renderer's time: a few ms of a picture, much of the map's first one - no one sees it come a tenth of a
// second later, its world whole in it
//
// 3.0.27-beta.70 (F173; .69 on TestHD 26.12: 4 ms a picture and a tenth of a second of the loading one - the models of
// the neighbours 2 s after the map was seen): by what the picture before left over; and while the map loads whenever
// the renderer has nothing of the game's to do (the bridge's loop, host/main.cpp) - a little at a time, the load as
// long as without it
namespace uagfx::putup {

constexpr double kSeenMs = 4.0;         // of a picture with the map in it, at least
constexpr double kMostSeenMs = 10.0;    // and at most, whatever it leaves over
constexpr double kOfSpare = 0.7;        // the share of what it leaves over
constexpr double kFirstMs = 100.0;      // of the map's first picture
constexpr double kIdleMs = 2.0;         // at a time while the map loads: the game's next message waits no longer
constexpr uint64_t kKept = 6ull << 20;  // of a list's upload room: for the picture's own textures and vertices

enum class Go {
    Put,          // the next piece, into this list
    AnotherList,  // none into this one, its room is taken - a list begun anew takes it (in the map's first picture)
    Stop,         // no more in this picture
};

// The renderer's time a picture has for the pieces. `pictures`: of the map so far, this one too (0: none with its
// ground yet - a loading picture, or the camera where the game draws none); `lastMs`, `workMs`: how long the picture
// before this one took, and the renderer's own work in it but for the pieces (0: not known)
double mostMs(int pictures, double lastMs, double workMs);

struct Now {
    bool first = false;     // the map's first picture
    double most = kSeenMs;  // the time there is for the pieces
    double ms = 0.0;        // the renderer's time on them so far
    int inList = 0;         // the pieces put into the list as it is
    uint64_t room = 0;      // left in the list's upload buffer
    bool behind = false;    // the looks' thread has all it takes (core/upload_later): this piece looked at here
};
Go next(const Now& now, uint64_t bytes);  // `bytes`: the next piece's

// 3.0.28-beta.47 (every entering of Prontera 29.12: a picture of 25-27 ms of the renderer's, half of it standing, the
// moment the world is read): what takes long in one piece - the new world taken from its reader, a buffer of 70 MB
// made on the card - not in a picture that has had other such work, but for the map's first one: in the next
bool apart(const Now& now);

// 3.0.27-beta.71 (F176; .70 on TestHD 26.12: not one of 16 loads had a pause used - a loading picture has no camera of
// the game's, the new world was not wanted in it and stood read till the map's first picture): what the renderer finds
// between the game's messages
struct Pause {
    bool loading = false;  // a map named, no picture with its ground yet
    bool wanted = false;   // its world is drawn - by the settings and the view, the camera known or not
    bool coming = false;   // read, or its read under way
    bool taken = false;    // from the reader: what goes up is this map's
    bool up = false;       // what went up last is whole on the card, or the card has refused it
};
bool uses(const Pause& p);  // there is some of the new world to take or to put up, now or in a moment

// 3.0.29-beta.43 (the code audit 31.12; the owner's log: Morroc entered with no read ahead, 21 pictures of 31-136 ms in
// its first 2.3 s and none after them): the strips over the seams of the game's ground are worked out anew each picture
// the camera moves - 35 ms over the 3D view's 20 000 triangles. In the 3D view they wait while our own ground is on its
// way: it comes with its own seams in a second or two. From above (2 500 triangles, 5 ms) as ever
struct Coming {
    bool wide = false;     // the 3D view
    bool wanted = false;   // «Своя земля», by the settings and the view
    bool reading = false;  // a read under way: this map's, or this one's with other settings
    bool read = false;     // this map's, its ground whole (not its walls or its ring alone)
    bool up = false;       // all of it on the card
    bool refused = false;  // the card has had no room for it
};
bool comesSoon(const Coming& c);

}  // namespace uagfx::putup
