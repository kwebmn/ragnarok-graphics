#pragma once
#include <windows.h>

#include "core/actor_names.hpp"
#include "core/game_packets.hpp"

namespace uagfx::win::actornameswin {

// 3.0.27-beta.11 (RO Classic+ idea 9; the owner 16.12 «идеи хорошие, можно сделать все»): [interface] names_monsters,
// names_npcs, names_players, names_pets - under every actor on the screen of a kind switched on its name (a monster's
// with its level and HP %), as the game writes the one under the mouse: uaUI's world layer, under the game's windows;
// the nearest 60. The names asked of the server by the game's own request (0x0094), as the HP bars do. Game's thread.
void frame(HWND game, const actornames::Switches& on, unsigned codePage, double k, int targetWidth, int targetHeight);
void packet(const packets::Event& e);
void beforeGameDraw();  // the names not known yet asked, inside the game's frame

}  // namespace uagfx::win::actornameswin
