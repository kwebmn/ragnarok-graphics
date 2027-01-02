#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/config_choices.hpp"
#include "core/settings/lang.hpp"

namespace uagfx::settings::catalogue {

// 3.0.21-beta.1 (the concept «Настройки uaRO Graphics», Claude Doc JzcE4xZDus82grUxsQjgy7; the owner: «Вариант 4.
// Каждому месту своё дело»): the one catalogue of uaro-graphics.ini's rows. The settings app, the game's console and
// its «Налаштування» (Alt+O) each kept a list of their own, made by hand: a new switch was edits in 8 files, the three
// never agreed, and a trial looked like a setting for good. Here a row is said once - its area and group (one address
// in every place), its level, its status and what it needs to do anything; where it lives follows from its nature
// (homeOf). A new row of the schema with no line here fails the tests (test_catalogue).
enum class Area : uint8_t { Picture, View3d, Interface, Controls, Sound, Speed, Game, Textures, Diagnostics };
constexpr int kAreaCount = 9;
Text areaName(Area a);

// Basic - what many change (seven a group at most); Detail - an effect's parts, the sliders, each window's own
// switch; Expert - the technique
enum class Level : uint8_t { Basic, Detail, Expert };
// A trial lives in the console's laboratory until a release decides it: kept as a setting, built in or removed
enum class Status : uint8_t { Permanent, Trial, Diagnostic };
// Game - applies at once: the game's «Налаштування» (Alt+O); Start - waits for the game's start: the settings app;
// Lab - a trial or a diagnostic: the console; File - only in uaro-graphics.ini (the effects hidden behind a choice)
enum class Home : uint8_t { Game, Start, Lab, File };

// What a row needs to do anything: another row on (a check on, a list not at its first word), Direct3D 12, the 3D
// view; 3.0.21-beta.10: Direct3D 11 («Роздільність світу» is its alone)
// 3.0.24-beta.41 (the laptop's effects run): Remaster - the effects' mode not «Класика» (the torches' shadows, the
// world in the water are drawn in the remaster mode alone; auto is the card's to decide)
enum class NeedKind : uint8_t { Row, Direct3D12, View3d, Direct3D11, Remaster };
struct Need {
    NeedKind kind;
    const char* key = nullptr;    // Row: "effects.grass"
    const char* orKey = nullptr;  // Row: and this one does as well (3.0.29-beta.63)
};

struct Row {
    std::string key;                     // "interface.minimap"
    Level level = Level::Basic;
    Status status = Status::Permanent;
    const char* since = "";              // a trial: the version it came with ("3.0.20-beta.73"), "" not known
    std::string under;                   // the row it is a part of (shown under it), "" none
    std::vector<Need> needs;
    bool nextMap = false;                // a change shows from the next map
    bool atStart = false;                // read before the game starts though the driver takes it at once
};
struct Group {
    Area area;
    Text name;
    std::vector<Row> rows;
};
// The groups in the order every place shows them: an area's one after another
const std::vector<Group>& groups();
const Row* find(const std::string& sectionKey);      // none: not a row of the catalogue
const Group* groupOf(const std::string& sectionKey);
Home homeOf(const Row& r);
// A need met by the settings as they are shown (an effects' set decides its switches), the renderer and the view
bool met(const Need& n, const Config& shown, bool direct3d12, bool view3d);

// 3.0.21-beta.10 (the owner: «иногда когда чтото в настройках выбираю то ничего не меняется … надо делать
// подсказку»): where the game is now - what a row's reasons are judged by
struct Now {
    bool direct3d12 = true, view3d = false;
    std::string map;       // the map's name; "" not known - nothing is said of the map
    bool ownEntry = true;  // the row is listed in its own area's entry: a row of «3D-режим» there does not say the
                           // view it needs (the entry's note says it once); in the search and «Змінені» it does
    // 3.0.25-beta.13: the computer's calendar - the holiday's parts say their days by it (0: not known, none said)
    int month = 0, day = 0;
    bool otherAi = false;  // 3.0.29-beta.79: another AI stands where ours would be put (win/homun_ai_files)
};

// 3.0.21-beta.2 (step 2: the console's laboratory): the trials by area, in the catalogue's order; the diagnostics
// that apply at once (the rest wait for the game's start: the settings app's developer page)
struct LabSection {
    Area area;
    std::vector<const Row*> rows;
};
std::vector<LabSection> trials();
std::vector<const Row*> liveDiagnostics();

// What a row says about itself under its name: the version a trial came with, what it needs - each with whether it
// is met now -, when a change shows
struct NeedWord {
    std::string name;  // the needed row's name, «Direct3D 12», «3D-режим»
    bool met = true;
};
struct About {
    std::string since;
    std::vector<NeedWord> needs;
    bool afterRestart = false, nextMap = false;
    bool empty() const { return since.empty() && needs.empty() && !afterRestart && !nextMap; }
    bool allMet() const;
};
About about(const Row& r, const Config& shown, bool direct3d12, bool view3d, Lang l);
// «з 3.0.20-beta.73 · потрібні: ■ Моделі нашим рендером, □ Direct3D 12 · після перезапуску гри»; `yes` and `no` -
// the marks before a need that is met and one that is not
std::string aboutText(const About& a, Lang l, const char* yes, const char* no);
// 3.0.21-beta.4 (a row says itself why it does nothing): what is in a row's way now - «Працює лише на Direct3D
// 12», «Працює лише у 3D-режимі» (not said of «3D-режим»'s own rows: their area's name says it), «Щоб працювало,
// увімкніть: «Трава»» - and when a change shows («Зміна діє з наступної карти»), joined by « · »; empty when
// there is nothing to say
std::string whyNot(const Row& r, const Config& shown, bool direct3d12, bool view3d, Lang l);
// 3.0.21-beta.10: and by the map - «На цій карті цього не видно» for an effect (or a part of it, the weather's kind,
// the season) the map cannot show (core/effect_where); «Працює лише на Direct3D 11»
std::string whyNot(const Row& r, const Config& shown, const Now& now, Lang l);

}  // namespace uagfx::settings::catalogue
