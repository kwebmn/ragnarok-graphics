#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/window_panel.hpp"

namespace uagfx::npctalk {

// 3.0.11-beta.98 (the owner: «доделаем окна интерфейсов и сделаем поддержку в них геймпада»; the concept's «Разговор
// с NPC»): the NPC talk in style A in place of the game's text and menu windows - the NPC's name (a script's «[Name]»
// first line) and where, the server's words with their ^RRGGBB colours, the button the game's window waits for
// («Далі», «Закрити») and the keys under them, the menu's options in a list of their own; the text untranslated, as the
// server sends it. The parts that need no Windows (win/npc_talk).

struct Run {
    std::string text;  // UTF-8
    uint32_t rgb = 0;
};
// A line's runs by its ^RRGGBB colours; black and the near black (the game's window was white) take `base`, the dark
// ones are lit so they read on the dark glass
std::vector<Run> colours(const std::string& utf8, uint32_t base);
// 3.0.18-beta.179 (R-P7RFV2: «^FF3355Reset Skills» shown as it came): the menu's options by their colours as the
// game's list draws them (FUN_0044ae50 keeps one colour for all its rows, black at the first) - a colour begun in an
// option goes on in the next ones until another
// 3.0.24-beta.51 (the audit 28.11, N2: «-Save»): each option without the server's leading dash or bullet (an option of
// dashes only as it came)
std::vector<std::vector<Run>> optionRuns(const std::vector<std::string>& options, uint32_t base);

// 3.0.24-beta.51 (the audit 28.11, N3: the talk window's top moved between the steps): a talk's top kept - a taller
// step lifts it, a shorter one leaves it where it was; a new talk a new Steady
struct Steady {
    int tallest = 0;
};
int topOf(Steady& st, int bottom, int h);

enum class Button : uint8_t { None, Next, Close };
struct Talk {
    std::string name, place;  // «Kafra Employee», «prontera»
    std::vector<std::string> lines, options;
    int selected = -1;  // the menu's option the game's list has
    Button button = Button::None;
};
Talk named(Talk t);  // the name from a «[Name]» first line, that line out of the words

using Measure = std::function<float(const std::string& utf8, float px, bool bold)>;

struct Placed {  // a run of words placed in a window (core/info_card)
    panel::Box box;
    std::string text;
    uint32_t rgb = 0;
};

// 3.0.11-beta.255 (the concept «Разговор с NPC с геймпада», stage 1): the controller's D-pad moves the menu's choice,
// LB / RB by kPage. 3.0.27-beta.86 (F209): by one answer - they stand in one column since 3.0.24-beta.27
enum class Move : uint8_t { Up, Down, PageUp, PageDown };
constexpr int kPage = 8;
int moved(int selected, int count, Move m);

// 3.0.27-beta.86 (F209): how high the page's words may be, in dp, before they scroll - the window with its head, its
// button and its line of keys then reaches from its foot (`foot` px under the picture's top) to a little under the top
int mostTalk(int foot, float dp);

// 3.0.11-beta.255: a new page or menu takes A only after kGuardMs (an attack's A pressed on as the window came) -
// how much of the wait is left, 1 to 0
constexpr uint64_t kGuardMs = 400;
float waiting(uint64_t changedMs, uint64_t nowMs);

// 3.0.11-beta.255 (question 6 «ок»): the option chosen last time at the same NPC's same menu - each character's own
// (uaro-graphics\npc-choices-<name>.txt, «index<TAB>key» a line); the key its NPC, place and options
std::string menuKey(const Talk& t);
std::map<std::string, int> readChoices(const std::string& text);
std::string writeChoices(const std::map<std::string, int>& choices);
constexpr size_t kChoicesMost = 400;

}  // namespace uagfx::npctalk
