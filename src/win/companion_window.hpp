#pragma once
#include <windows.h>

#include <cstdint>

#include "core/companion_card.hpp"
#include "win/placed_window.hpp"

namespace uagfx::win {
namespace companionwin {

// 3.0.11-beta.160 and .161 (task 9 of the remaining windows): [interface] homun and merc - the game's windows of a
// homunculus (Alt+R) and of a mercenary (Ctrl+R) in our style (core/companion_card, uikit/companion_live), the game's
// own hidden behind: what it keeps of them (win/companion_facts) read each frame, its window's own buttons pressed -
// the meal, «Видалити» and «Звільнити» each with the game's question first. 3.0.16-beta.31: a skill used by a click, at
// the level chosen by ‹ and ›, or dragged on to the hotbar. On the game's thread. 3.0.29-beta.58 (the audit 31.12,
// task 16): a placed window (win/placed_part), one for the two
//
// The controller (pad runtime companionPad): up and down over the meal and the skills, left and right the level one is
// used at, A the meal or the skill, X a homunculus' «+», B closes
enum class PadCommand : uint8_t { Up, Down, Left, Right, Press, Raise, Close };

// What the windows' table, the interface's parts and the controller ask of each
template <companion::Who W>
struct Of {
    using PadCommand = companionwin::PadCommand;
    static PlacedWindow& window();
    static void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
    static bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
    static void beforeGameDraw();
    static void padCommand(PadCommand c);
};
extern template struct Of<companion::Who::Homun>;
extern template struct Of<companion::Who::Merc>;

// 3.0.29-beta.80: another map begins (0x0091, 0x0092, told in win/net_watch) - a window of theirs open then is opened
// again there
void mapChange();

}  // namespace companionwin

using homunwin = companionwin::Of<companion::Who::Homun>;
using mercwin = companionwin::Of<companion::Who::Merc>;

}  // namespace uagfx::win
