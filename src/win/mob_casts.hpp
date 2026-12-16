#pragma once
#include <windows.h>

#include "core/frame.hpp"
#include "core/game_packets.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::mobcastwin {

// 3.0.27-beta.9 (#293, RO Classic+'s cast bars for all; the owner 16.12 «можно», «приступай»): [interface]
// monster_casts - a monster's or a boss's cast over it as the hero's own (win/cast_bar): the skill's icon, its words
// and the seconds left, the game's small gauge hidden while it shows. The skill from the server's 0x013e (any caster
// near the character); the place and the time from the gauge the game makes for any actor (CGameActor::SendMsg
// 0x54CFC0's message 0x52: the actor's +0x220, its end +0x22C, its start +0x230 - as the hero's). All the labels on
// one sheet over the world, under the game's windows. On the game's thread.
void packet(const packets::Event& e);
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);

}  // namespace uagfx::win::mobcastwin
