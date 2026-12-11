#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::win::holidayhatswin {

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 6; core/holiday_hats): the Santa hats on the
// characters with nothing on top of the head - wanted ([effects] seasons and holiday_hats, as the effects are made)
// and the holiday's choice (core/holiday on: its days by the computer's calendar)
void set(bool wanted, int holiday);
// A packet as uaRO.exe is about to read it (win/packet_tap: the game's loop and the login's - the whole packet in
// its buffer, `readable` bytes of it at most): the hats put on in it in the holiday's days
void packet(uint16_t id, uint8_t* p, size_t readable);

}  // namespace uagfx::win::holidayhatswin
