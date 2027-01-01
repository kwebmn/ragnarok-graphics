#pragma once
#include <cstdint>

// 3.0.29-beta.65 (core/packet_lengths): the game's own table of packets' lengths, as the server sends them
namespace uagfx::win::packetlengthswin {

void right();          // once, on the game's thread: the table is there from the first packet read by it
int of(uint16_t id);   // the bytes the game takes for this packet now; 0 - its table has no such packet
void seen(uint16_t id);  // a packet's number as the game read it: one of no packet is told the log

}  // namespace uagfx::win::packetlengthswin
