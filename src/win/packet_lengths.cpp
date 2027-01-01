#include "win/packet_lengths.hpp"

#include <windows.h>

#include "core/packet_lengths.hpp"
#include "pad/core/proto/packet_tables.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"

namespace uagfx::win::packetlengthswin {
namespace {

constexpr uint32_t kTable = 0x70E730, kNilAt = 0x6EE6E8;
constexpr int kMostTold = 12;

uint32_t placeOf(uint16_t id) {
    return packetlengths::placeOf(kTable, read32(kNilAt), id, [](uint32_t at) { return read32(at); });
}

}  // namespace

void right() {
    static bool done = false;
    if (done) return;
    done = true;
    for (const packetlengths::Righted& r : packetlengths::kRighted) {
        const uint32_t at = placeOf(r.id);
        const int32_t has = at ? int32_t(read32(at)) : 0;
        const bool put = has == r.game && write32(at, uint32_t(r.server));
        LOG_INFO("net: the game's table has %d bytes for the packet 0x%04x, the server sends %d - %s", int(has), r.id,
                 int(r.server), put ? "put right" : has == r.server ? "the same" : "left as it is");
    }
}

int of(uint16_t id) {
    const uint32_t at = placeOf(id);
    return at ? int(read32(at)) : 0;
}

// An id no table has: the game has lost its place in the server's stream and passes over two bytes at a time. The
// packet before it is the one whose length is wrong - one put right here means that the server sends it otherwise by
// now: the game's own length back
void seen(uint16_t id) {
    static uint16_t before = 0;
    static int told = 0;
    if (id != 0 && uapad::s2cLength(id) != 0) {  // 0: in the server's table too, but nobody sends it
        before = id;
        return;
    }
    if (told < kMostTold) {
        ++told;
        LOG_INFO("net: the game read 0x%04x - no packet of the server's, two bytes passed over (before it 0x%04x)", id,
                 before);
    }
    for (const packetlengths::Righted& r : packetlengths::kRighted)
        if (r.id == before && of(r.id) == r.server && write32(placeOf(r.id), uint32_t(r.game)))
            LOG_INFO("net: 0x%04x is not %d bytes long any more - the game's own %d back", r.id, int(r.server),
                     int(r.game));
}

}  // namespace uagfx::win::packetlengthswin
