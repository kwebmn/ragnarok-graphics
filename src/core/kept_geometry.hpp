#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::geometry {

// 3.0.28-beta.22 (the owner's «да»; measured 28.12 in the 3D view: 9-10 % of the renderer's thread): a record's
// vertices and indices as they went up for the card. Each pass of ours (the ground, the houses, the trees, the water,
// the airships ...) puts its own up in their place, and the game's record went up whole again with its next draw - a
// dozen times a picture. They are in the list's memory till the list is done: found again there instead
struct Kept {
    uint64_t list = 0;             // the list they went up for; 0 none
    const void* record = nullptr;  // whose they are
    uint64_t vertices = 0, indices = 0;  // the card's addresses
    uint32_t indexBytes = 0;
    uint8_t* mapped = nullptr;  // the vertices where the processor wrote them
    size_t vertexBytes = 0;

    // the same record's, of the same size, in the list open now
    bool holds(uint64_t listNow, const void* recordNow, size_t vertexBytesNow, size_t indexBytesNow) const {
        return list && list == listNow && record == recordNow && vertices && vertexBytes == vertexBytesNow &&
               indexBytes == indexBytesNow;
    }
};

}  // namespace uagfx::geometry
