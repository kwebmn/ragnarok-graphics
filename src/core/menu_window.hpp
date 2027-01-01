#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/settings/strings.hpp"

namespace uagfx::menuwin {

// 3.0.11-beta.140 (the owner «давай» to the first of the game's windows not redrawn yet): the game's menu and its death
// screen in style A - a card under the middle of the screen (the character seen above it), a row a button. Three
// windows of the game: Esc while alive (UI window 0x30: character select, exit, back), the death (0x13: the save point
// first) and the death with a Token of Siegfried in the bag (0x88: reviving here first). Its buttons press the game's
// window's own (message 6 with their ids) - the game does what its own did. Its document: uikit/menu_live.
enum class Kind : uint8_t { Alive, Dead, DeadToken };
// 3.0.18-beta.121 (the concept «Ігровий інтерфейс», stage 4): ours over the game's in the menu - «Налаштування»,
// «Розмістити інтерфейс», «Тест графіки», «Надіслати звіт» (not the game's buttons: the driver does them)
enum class Action : uint8_t {
    Revive, SavePoint, CharSelect, Exit, Back, Settings, Layout, Test, Report, Keys, Account
};
bool ours(Action a);
// 3.0.18-beta.225 (the keyboard concept's cheat sheet): «Клавіші» - the card itself shows the keys, the game's menu
// stays open
bool local(Action a);
// As shown, top down. 3.0.18-beta.226: «Змінити акаунт» is the game's character select button (0x9A), the driver
// presses its «Назад» on to the login (win/char_select)
std::vector<Action> actions(Kind k);
// 3.0.24-beta.46 (the audit 28.11): the alive menu's groups - the ways out and «Повернутися» each start one (apart)
bool groupStart(Kind k, Action a);
int buttonId(Kind k, Action a);       // the game's window's own button; 0 not in it
int firstFocus(Kind k);               // «Повернутися до гри» - Enter by chance changes nothing

settings::Text textOf(Action a);  // its words

// 3.0.18-beta.225: the keys list (the settings app's «Головне» one, settings::Text::MainKeysList) a line a key:
// «keys — what» (« - » too); a line without either: its words whole
struct KeyLine {
    std::string keys, what;
};
std::vector<KeyLine> keyLines(const std::string& text);

}  // namespace uagfx::menuwin
