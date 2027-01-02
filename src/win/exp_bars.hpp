#pragma once
#include "core/config_choices.hpp"

namespace uagfx::win::expbars {

// 3.0.11-beta.236 (the concept «Блок персонажа»: «внизу экрана показывать опыт бейз/джоб полосками» - «включить»):
// [interface] exp_bars - the base's and the job's experience along the screen's bottom edge, over the world;
// 3.0.29-beta.78 `look` [interface] exp_bars_look (core/exp_strip): with words in the bars, in one row or in two, or
// the two thin lines they were; `size` exp_bars_size, per cent. Pointed at, a tip over it with the numbers, the pace
// and the time to the level. Gone at the last levels, outside the game's world and while the character block is off
// (its numbers). The interface's parts stand over the looks with words (win/hud_edit setFoot). On the game's thread.
struct Look {
    ExpBarsLook look = ExpBarsLook::Row;
    int size = 100;
};
void frame(bool on, const Look& look, double k, int targetWidth, int targetHeight);
// 3.0.29-beta.74: where a bar's lit part ends on the screen, the target's pixels - a kill's experience flies there
// (win/exp_gain); false: no bars now
bool end(bool job, float& x, float& y);

}  // namespace uagfx::win::expbars
