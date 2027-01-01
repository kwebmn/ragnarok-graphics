#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "core/config_choices.hpp"
#include "core/head_bars.hpp"

namespace uagfx::win::headbarswin {

// 3.0.27-beta.12 (RO Classic+ idea 8; the owner 16.12 «идеи хорошие, можно сделать все»): [interface] head_bar_self,
// head_bars_party, head_bar_numbers, head_bar_ticks, head_bar_hide_full - HP bars over the heads (core/head_bars):
// yours from the game's own numbers (readOwnStatus), the party's from 0x0106 (win/party_panel), over each head as the
// monsters' bars stand (their feet's place by the game's camera, the sprite's tallest frame of late); uaUI's world
// layer, under the game's windows. Not in the 3D view (the bars under the feet there). `look`: [interface] hp_bars,
// theirs too (3.0.29-beta.62, core/hp_bar). The game's thread.
void frame(HpBars look, const headbars::Switches& on, double k, int targetWidth, int targetHeight);
// The character's own bar is ours now - the game's under the feet held out of its draw (win/windows_draw)
bool ownBarOurs();
// The party's members whose bars are ours now - their own bars under the feet (the actor's gauges at + 0x360 and
// + 0x364, + 0x394 or + 0x3A4, of their classes, shown) held at 0 through the game's draw, kept in `held` to put back
void holdPartyGauges(std::vector<std::pair<uint32_t, int32_t>>& held);

}  // namespace uagfx::win::headbarswin
