#pragma once
#include <cstdint>

// 3.0.29-beta.70 (core/npc_turns, R-9F5ZP6): two NPCs at once - the talk that waits keeps the game's window, the
// other's words come into it and its end is answered; one left with no window to answer it in is closed. On the game's
// thread.
namespace uagfx::win::npcturnswin {

// A packet of the server's before the game reads it, the game's own copy; false: the game is not to see it
bool packet(uint16_t id, uint8_t* packet);
void answered(uint32_t npc);  // the game's answer to a talk has gone to the server
void frame();

}  // namespace uagfx::win::npcturnswin
