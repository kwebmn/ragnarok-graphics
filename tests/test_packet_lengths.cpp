// 3.0.29-beta.65: the game's own table of packets' lengths put right where the server sends another number of bytes
#include <cstdint>
#include <map>

#include "core/packet_lengths.hpp"
#include "pad/core/proto/packet_tables.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// The game's memory with its std::map of three packets in it, as uaRO.exe lays it out
struct Memory {
    std::map<uint32_t, uint32_t> words;
    uint32_t operator()(uint32_t at) const {
        const auto it = words.find(at);
        return it == words.end() ? 0 : it->second;
    }
    void node(uint32_t at, uint32_t left, uint32_t right, int32_t id, int32_t bytes) {
        words[at] = left, words[at + 8] = right, words[at + 0xC] = uint32_t(id), words[at + 0x10] = uint32_t(bytes);
    }
};

constexpr uint32_t kMap = 0x70E730, kNil = 0x9000, kHead = 0x1000;

Memory game() {
    Memory m;
    m.words[kMap + 4] = kHead;
    m.words[kHead + 4] = 0x2000;  // the root
    m.node(0x2000, 0x2100, 0x2200, 0x0091, 22);
    m.node(0x2100, kNil, kNil, 0x0078, 54);
    m.node(0x2200, kNil, kNil, 0x029B, 72);
    return m;
}

}  // namespace

TEST(packet_lengths_places_in_the_games_table) {
    const Memory m = game();
    CHECK_EQ(packetlengths::placeOf(kMap, kNil, 0x0091, m), 0x2010u);
    CHECK_EQ(packetlengths::placeOf(kMap, kNil, 0x0078, m), 0x2110u);
    CHECK_EQ(packetlengths::placeOf(kMap, kNil, 0x029B, m), 0x2210u);
    CHECK_EQ(packetlengths::placeOf(kMap, kNil, 0x0302, m), 0u);
    CHECK_EQ(packetlengths::placeOf(kMap, kNil, 0x0050, m), 0u);
    CHECK_EQ(packetlengths::placeOf(kMap, kNil, 0x0091, Memory{}), 0u);  // the game has not made it yet
}

TEST(packet_lengths_righted_are_the_servers) {
    for (const auto& r : packetlengths::kRighted) {
        CHECK_EQ(uapad::s2cLength(r.id), r.server);
        CHECK(r.game != r.server);
    }
}
