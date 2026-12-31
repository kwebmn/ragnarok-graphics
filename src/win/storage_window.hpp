#pragma once
#include "core/game_packets.hpp"
#include "win/things_window.hpp"

namespace uagfx::win::storagewin {

// 3.0.11-beta.115 (the windows plan's stage 6; the concept «Концепция окон и инвентаря», stage 4: «сумка рядом,
// перетаскивание с количеством»): [interface] storage - the Kafra storage redrawn as «Склад» (win/things_window: the
// tabs, the search, the places used of the most) while the game's own window of it is open, that one held hidden;
// «Речі» opens beside it. Its things as the server tells them (win/item_net), moved by our own packets since
// 3.0.24-beta.4. Its place and tab kept in uaro-graphics\storage-state.txt.
ThingsWindow& window();
void packet(const packets::Event& e);  // 0x00f2: the places used of the most

}  // namespace uagfx::win::storagewin
