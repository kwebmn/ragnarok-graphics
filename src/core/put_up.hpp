#pragma once
#include <cstdint>

// 3.0.27-beta.69 (F169): how fast a new map's own world goes up onto the card - its ground's pictures and lightmaps,
// its ground's vertices, its models' and its water's pictures, some 200 MB for a field with its neighbours. Until now
// 2 MB of the pictures a frame, then 2.4 MB of the vertices: on the owner's PC (26.12) the world past the map's edges
// was all up 1.7-2.0 s after it had been read, drawn by the processor half of that time, its first frame 14-24 ms.
// Now by the renderer's time: a few ms a picture with the map in it, most of it at once under the loading picture
//
// The loading picture is drawn ten times a second at most (context.cpp), twice for a usual map: as long as that takes
// the renderer has nothing else to do, and the game does not wait for it. The map's first picture likewise: no one
// sees it come a tenth of a second later - its world whole in it
namespace uagfx::putup {

constexpr double kSeenMs = 4.0;         // of a picture with the map in it
constexpr double kLoadingMs = 100.0;    // of the loading picture, and of the map's first
constexpr uint64_t kKept = 6ull << 20;  // of a list's upload room: for the picture's own textures and vertices

enum class Go {
    Put,          // the next piece, into this list
    AnotherList,  // none into this one, its room is taken - a list begun anew takes it (under the loading picture)
    Stop,         // no more in this picture
};

struct Now {
    bool seen = true;   // the map was in a picture before this one
    double ms = 0.0;    // the renderer's time on this picture's pieces so far
    int inList = 0;     // the pieces put into the list as it is
    uint64_t room = 0;  // left in the list's upload buffer
};
Go next(const Now& now, uint64_t bytes);  // `bytes`: the next piece's

}  // namespace uagfx::putup
