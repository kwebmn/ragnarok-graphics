#pragma once

#include "core/config_choices.hpp"
#include "core/exp_digits.hpp"
#include "core/exp_gain.hpp"
#include "core/game_packets.hpp"

namespace uagfx::win::expgainwin {

// 3.0.11-beta.237 (the owner: «когда убиваешь моба … над мобом было типа + столько то опыта»): [interface] exp_gain -
// the experience a kill gave rising over the monster that died (core/exp_gain), and its label by the experience's
// bars at the bottom (win/exp_bars). 3.0.29-beta.62: `look` [interface] exp_gain_look - in the game's own damage
// digits, as a heal's or a hit's (core/exp_digits); 3.0.29-beta.74: or off into the experience's bars, as a heal's
// while there are none. 3.0.29-beta.76: `back` [interface] exp_gain_back - a star, a light with rays or a ribbon behind
// them (core/exp_back); `size` [interface] exp_gain_size, per cent - they grow with the picture's height. On the game's
// thread (the packets as the game takes them).
void packet(const packets::Event& e);
struct Look {
    ExpGainLook look = ExpGainLook::Words;
    ExpGainBack back = ExpGainBack::None;
    int size = 100;
};
void frame(bool on, const Look& look, double k, int targetWidth, int targetHeight);
// The label by the bars: the last gain and when (its ms 0: none, or the switch off)
expgain::Label label();
// 3.0.29-beta.74: what flies to the bars still, and their flashes; all 0 with the other looks
expdigits::Bars bars();

}  // namespace uagfx::win::expgainwin
