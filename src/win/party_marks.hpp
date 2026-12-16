#pragma once
#include <windows.h>

#include <string>
#include <vector>

#include "core/game_packets.hpp"
#include "core/party_marks.hpp"

namespace uagfx::win::partymarkswin {

// 3.0.27-beta.10 (#292, RO Classic+'s party pings; the owner 16.12 «можно», «приступай»): [interface] party_marks - the
// middle mouse button over the world sends the party a mark (core/party_marks) as an ordinary party chat line by our
// own packet 0x0108, the way the game's Enter sends one: on a monster «» Ціль: Poring · map x, y», else «» Сюди: map
// x, y» at the cell under the cursor; the party's lines so made (0x0109, ours back too) drawn on the ground
// (win/ground_marks) and the minimap (win/minimap_proto) for 10 s. On the game's thread.
void setOn(bool on, unsigned codePage);
bool on();
void packet(const packets::Event& e);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& answer);
// The marks on the character's map now
std::vector<partymarks::Shown> here();
// The party card's «Не показувати мітки цього гравця» (its name, UTF-8)
bool hidden(const std::string& name);
void hide(const std::string& name, bool hidden);
// A mark's colour (0xRRGGBB): a place's blue, a target's orange
uint32_t rgbOf(partymarks::Kind k);

}  // namespace uagfx::win::partymarkswin
