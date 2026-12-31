#pragma once
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "win/placed_window.hpp"

namespace uagfx::win::skillswin {

// 3.0.11-beta.96 (the owner: «доделаем окна интерфейсов и сделаем поддержку в них геймпада»; the concept's «Навыки»):
// [interface] skills - «Навички» (core/skill_window, uikit/skills_live) in place of the game's skill tree while that is
// open: hidden, closed by its own button. Its skills are win/skill_tabs'; a point is put into one, one is used or
// dragged onto the hotbar as the game's own window does it, by the game mode's messages. «План» (core/skill_plan) is
// ours alone, kept by the character's name in uaro-graphics\skills-plan-*.txt. On the game's thread.
// 3.0.29-beta.56: a placed window (win/placed_part)
PlacedWindow& window();
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
void beforeGameDraw();

// The controller's (pad runtime skillsPad): the D-pad or the left stick goes up and down the list and changes the level
// a skill is used at, in the tree it goes the way it points; LB / RB the tabs, A uses, Y raises, X takes the skill up
// (win/pad_carry), LT «План» - in it Y and X plan a level and take one off, Start is «Застосувати» -, RT «Список» or
// «Дерево», B closes, Start too
enum class PadCommand : uint8_t { Up, Down, Less, More, TabBack, TabOn, Use, Raise, Assign, Close, Plan, Start, View };
void padCommand(PadCommand c);

// 3.0.24-beta.27: a skill's facts for its card (win/info_card), by its AEGIS name - its level, what it needs, what it
// opens, SP by level; none when it is not on the tabs. 3.0.29-beta.56: read anew while the window is closed
std::vector<std::string> cardFactsOf(const std::string& aegis);

}  // namespace uagfx::win::skillswin
