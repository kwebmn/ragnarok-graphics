#pragma once
#include <cstdint>

namespace uagfx::packetlengths {

// 3.0.29-beta.65 (a mercenary hired): uaRO.exe cuts the server's stream by a table of its own - a std::map of a
// packet's number to its bytes, filled by FUN_0041b5b0 - and passes over a number it does not have two bytes at a time
// (FUN_00419200). The server sends the mercenary's ZC_MER_INIT (0x029b) 8 bytes longer than that table says, and the
// eight left over were read as packets: its kills stand among them, and from 100 kills on they are a real packet's
// number (129 - «you are disconnected», 145 - another map) with what comes next taken for its body. Put right in the
// game's table before the first packet of the map server.
struct Righted {
    uint16_t id;
    int32_t game, server;  // the bytes by the game's table, and as the server sends them
};
constexpr Righted kRighted[] = {{0x029B, 72, 80}};

// The std::map's node: left, parent, right, the number (+0xC), its bytes (+0x10)
constexpr uint32_t kHeadIn = 4, kRootIn = 4, kRightIn = 8, kKeyIn = 0xC, kValueIn = 0x10;

// Where the map at `map` keeps the bytes of packet `id`; 0 - it has no such packet. `nil` is the node of no child;
// `read` gives the word at an address (0 where nothing can be read)
template <class Read>
uint32_t placeOf(uint32_t map, uint32_t nil, uint16_t id, Read&& read) {
    const uint32_t head = read(map + kHeadIn);
    uint32_t node = head ? read(head + kRootIn) : 0;
    for (int step = 0; node && node != nil && step < 64; ++step) {
        const int32_t key = int32_t(read(node + kKeyIn));
        if (key == int32_t(id)) return node + kValueIn;
        node = read(int32_t(id) < key ? node : node + kRightIn);
    }
    return 0;
}

}  // namespace uagfx::packetlengths
