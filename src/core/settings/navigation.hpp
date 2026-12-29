#pragma once
#include <cstdint>
#include <optional>
#include <functional>
#include <string>
#include <vector>

#include "core/settings/auto_setup.hpp"
#include "core/settings/schema.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::settings {

// 2.6: the settings app's modes - each shows its own list of pages and the rows of its level and below; the rows it
// hides keep their values and their keys in the ini.
// 3.0.21-beta.6 (the concept «Настройки uaRO Graphics», variant 4, step 4; the owner: «делай»): one mode for every
// player - Detailed (every page's own parts shown); the rows by their levels in its place: a row of the Simple level
// (the catalogue's basic) is shown, one of the Detailed level (a detail, the technique) folds behind «Ще N
// налаштувань ›», the Developer's (a trial, a diagnostic) show in the developer's mode alone (Ctrl+Shift+D).
enum class Mode : uint8_t { Simple, Detailed, Developer };
constexpr int kModeCount = 3;

const char* modeToken(Mode m);  // [utility] mode: "simple", "detailed", "developer"
std::optional<Mode> parseMode(const std::string& token);  // any case
Text modeName(Mode m);
// The mode the app opens in: the developer's when it was chosen, else the one mode there is (3.0.21-beta.6: a
// file's «simple» of before too)
Mode startMode(std::optional<Mode> saved, bool usedBefore);

// 2.6: an entry of the list on the left - one or more of the old pages (Page), Main a page of its own made of rows of
// the others.
// 2.11: Play - the launcher «Гра», first in every mode's list.
// 3.0.2-beta.6: Help - «Довідка», every function described, last in every list (before Debug)
// 3.0.11-beta.3: Interface - the new interface's own item (the owner), after the others so saved numbers keep theirs
enum class View : uint8_t { Main, Graphics, Screen, Effects, Ai, Sound, Pad, GameChat, Service, Debug, Play, Help,
                            Interface };
constexpr int kViewCount = 13;

Text viewName(View v);
std::vector<View> viewsOf(Mode m);  // the list of a mode, in its order
bool developerView(View v);         // listed under "Developer only"
int tabCount(View v);               // the AI view's four, one elsewhere
Text tabName(View v, int tab);
std::vector<Page> partsOf(View v, int tab);  // the old pages a view's tab shows, in their order

struct Place {
    View view;
    int tab;
};
Place placeOf(Page p);  // where an old page is now (the AI page's "Make again" opens the pack's tab)
Place placeOf(const IniSetting& s);  // its page's, the AI models' on the tab of the models

// A row's level as the app's pages take it (3.0.21-beta.6: from the catalogue - see Mode).
Mode levelOf(const IniSetting& s);
// 3.0.21-beta.6: a row the app's pages list - it waits for the game's start (catalogue::Home::Start), or it is the
// developers' and waits for a start or is their own page's. A row that applies at once lives in the game's
// «Налаштування» (Alt+O), a trial or a diagnostic that applies at once in the console.
bool inApp(const IniSetting& s);
// Where a row that is not the app's lives: «Alt+O → Картинка → Вода», «Ctrl+~ → Проби», «Ctrl+~ → Діагностика»; "" for
// a row of the app's own or of the file alone
std::string gamePlace(const IniSetting& s, Lang l);
bool mainKey(const std::string& sectionKey);  // a row the Main page shows (the Simple ones but the effects')
        // the rows of the Simple level
     // the rows of the Developer level
// A view made of schema rows: "Reset the page to the recommended values" sets them.
bool resettable(View v, int tab);
// 2.15: a row this computer can use - DLSS, frame generation and Reflex on an NVIDIA card (the one the game draws
// on), HDR with an HDR screen; a hidden row keeps its value. A card not known (no probe): none hidden for it.
bool fitsMachine(const std::string& sectionKey, const Machine& m);
// 3.0.28-beta.35: a row «Нові можливості» and «Лише змінені» may show - the count on the button by the same rule
bool inLists(const IniSetting& s, const Machine& m);
// 3.0.28-beta.36: a row its page shows only with another setting so - DLSS's own size, the battery's frames. The
// setting and the word it waits for ("" - any but off); `key` "" when the page shows the row now. `token`: a
// setting's value as the page has it; `noD3d12`: this computer draws "auto" on Direct3D 11.
struct Under {
    std::string key, want;
};
Under hiddenUnder(const std::string& sectionKey, const std::function<std::string(const std::string&)>& token,
                  bool noD3d12);

// 3.0.11-beta.302 (the review «Ревизия конфигуратора», C: 109 rows in the order the betas added them): «Інтерфейс»
// in sections, each with its heading and its rows in order; `folded` - shown behind a button (the 35 windows). The
// controller's rows are the Controller page's (padInterfaceKeys), not here.
struct InterfaceSection {
    Text heading;
    std::vector<const char*> keys;
    bool folded = false;
};
const std::vector<InterfaceSection>& interfaceSections();
const std::vector<const char*>& padInterfaceKeys();

// 3.0.11-beta.303 (the review, E): the rows new to the player - the schema's keys not in the known list (a key a
// line); none when there is no list yet (a first start marks nothing). knownRowsText - the list of every key now.
std::vector<std::string> newRows(const std::string& knownText, const std::vector<std::string>& keysNow);
std::string knownRowsText(const std::vector<std::string>& keysNow);

}  // namespace uagfx::settings
