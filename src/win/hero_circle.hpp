#pragma once
#include <string>

#include "core/char_block.hpp"
#include "core/config_choices.hpp"
#include "core/game_packets.hpp"

namespace uagfx::win::herocirclewin {

// 3.0.29-beta.90 (the owner 2.01.2027: «надо както визуально кружечек с персонажем влевом верхнем углу всетаки
// улучшить»; of the page's looks: «В. «Шар»», «Персонаж», the hat over the ring, the figures a choice of their own):
// the character block folded to its circle - [interface] circle_look orb | arcs | glass (core/circle_sheet, _draw,
// _life) - in a document of its own under the block's: it lives every frame, the block's words stand still. Who looks
// out of it, the character as it is dressed now (core/hero_bust) or its class' portrait, is put together on a thread of
// its own. On the game's thread
struct Look {
    CircleLook look = CircleLook::Orb;
    CircleInside inside = CircleInside::Hero;
    bool hat = true;       // its headgear over the rim
    bool numbers = false;  // HP and SP in figures beside it
};
struct Place {
    int x = 0, y = 0;  // its box's corner, the target's pixels
    float across = 0;  // its box's side
    float one = 1;     // a unit of the block's
};
// Shown there this frame (or in a moment: its pictures are being made); false: the block draws its plain rings - the
// look itself, or the pictures could not be had
bool frame(const Look& look, const Place& at, const charblock::Data& d);
void hide();
// How far the figures go past it, in the block's units (0 without them)
float figuresWide(const Look& look, const charblock::Data& d, float one);

void level();  // a new level
void packet(const packets::Event& e);

}  // namespace uagfx::win::herocirclewin
